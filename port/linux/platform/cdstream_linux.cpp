// The CD stream (IOP/cdstream/CdStream.h) on a pthread reader, in place of eecdstream_osw.cpp's Win32 one.
//
// The same model as PC's: up to MAX_CDIMAGES image files (an image's index in a position's top 8 bits, sectors of 2048
// bytes below), one request per channel queued for one reader thread, CdStreamGetStatus polling a channel and
// CdStreamSync waiting for it. PC reads with overlapped I/O (or seeks and reads on its thread); this reads with
// pread on the thread. One difference on purpose: PC's CdStreamSync tests the request's size and then waits on the
// channel's semaphore, and a read that ends between the two leaves it waiting for good (the loading-screen stalls under
// wine). Here the channel's state is under a mutex and the wait is on a condition, so it can't miss the end.
#include "platform.h"

#include "IOP/cdstream/CdStream.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>
#ifdef GTASA_HAS_ZSTD
#include <zstd.h>
#endif
#ifdef GTASA_HAS_OPUS
#include <opus.h>
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/threading.h>
#include <ctype.h>
#include <map>
#include <string>
#endif

#define CDSTREAM_SECTOR_SIZE 2048
#define CDSTREAM_IMAGE_SHIFT 24
#define CDSTREAM_SECTOR_MASK 0xffffff

char gCdImageNames[MAX_CDIMAGES][64];

namespace {

struct Channel
{
    unsigned int posn;
    unsigned int size;  // sectors still to read: nonzero while queued or reading
    void *buffer;
    int file;
    int imgIdx;
    bool loading;
    int error;
};

int imageFiles[MAX_CDIMAGES];
int numChannels;
Channel *channels;
int lastPosnRead;

#ifdef GTASA_HAS_ZSTD
// ---- Seekable Zstd (.img -> ZIMG) and Opus-SFX (audio/SFX/* -> ZSFX) ----
struct ZimgFile
{
    bool active;
    uint64_t dirEnd;        // uncompressed VER2 directory prefix (0 if whole file compressed)
    uint32_t blockSize;
    uint32_t numBlocks;
    uint64_t origFileSize;
    std::vector<uint64_t> blockOffsets;  // numBlocks + 1 entries
};

struct ZimgCacheSlot
{
    int imgIdx;
    uint32_t blockIdx;
    uint64_t lastUsed;
    uint32_t validBytes;
    unsigned char *data;
    uint32_t cap;
};

const int kZimgCacheSlots = 64;  // 64 x 256 KB = 16 MB LRU cache
ZimgFile zimgFiles[MAX_CDIMAGES];
ZimgCacheSlot zimgCache[kZimgCacheSlots];
uint64_t zimgCacheClock = 0;
ZSTD_DCtx *zstdDctx = NULL;

bool PreadExact(int fd, void *dst, size_t n, off_t off)
{
    size_t done = 0;
    while (done < n) {
        ssize_t got = pread(fd, (char *)dst + done, n - done, off + (off_t)done);
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0)
            return false;
        done += (size_t)got;
    }
    return true;
}

bool TryOpenZimg(int idx, int fd)
{
    zimgFiles[idx].active = false;
    zimgFiles[idx].blockOffsets.clear();

    unsigned char head[8];
    if (!PreadExact(fd, head, 8, 0))
        return false;

    uint64_t zimgOff = 0;
    if (memcmp(head, "VER2", 4) == 0) {
        uint32_t numEntries = 0;
        memcpy(&numEntries, head + 4, 4);
        zimgOff = ((8ull + (uint64_t)numEntries * 32ull) + 2047ull) & ~2047ull;
    }

    unsigned char zhdr[24];
    if (!PreadExact(fd, zhdr, 24, (off_t)zimgOff))
        return false;
    if (memcmp(zhdr, "ZIMG", 4) != 0)
        return false;

    uint32_t version = 0, blockSize = 0, numBlocks = 0;
    uint64_t origSize = 0;
    memcpy(&version, zhdr + 4, 4);
    memcpy(&blockSize, zhdr + 8, 4);
    memcpy(&numBlocks, zhdr + 12, 4);
    memcpy(&origSize, zhdr + 16, 8);
    if (version != 1 || blockSize == 0 || blockSize > 4 * 1024 * 1024 || numBlocks == 0)
        return false;

    std::vector<uint64_t> offsets(numBlocks + 1);
    if (!PreadExact(fd, &offsets[0], (size_t)(numBlocks + 1) * sizeof(uint64_t), (off_t)(zimgOff + 24)))
        return false;

    zimgFiles[idx].active = true;
    zimgFiles[idx].dirEnd = zimgOff;
    zimgFiles[idx].blockSize = blockSize;
    zimgFiles[idx].numBlocks = numBlocks;
    zimgFiles[idx].origFileSize = origSize;
    zimgFiles[idx].blockOffsets.swap(offsets);
    fprintf(stderr, "cdstream: ZIMG stream active (idx=%d, orig=%.1f MB, blocks=%u x %u KB)\n",
            idx, (double)origSize / 1048576.0, numBlocks, blockSize / 1024);
    return true;
}

int ZimgReadRange(int idx, int fd, void *buffer, size_t bytes, uint64_t offset)
{
    ZimgFile &zf = zimgFiles[idx];
    if (offset >= zf.origFileSize)
        return 0;
    if (offset + bytes > zf.origFileSize)
        bytes = (size_t)(zf.origFileSize - offset);

    size_t done = 0;
    if (offset < zf.dirEnd) {
        size_t prefix = (size_t)(zf.dirEnd - offset);
        if (prefix > bytes)
            prefix = bytes;
        if (!PreadExact(fd, buffer, prefix, (off_t)offset))
            return CDSTREAM_STATUS_READ_ERROR;
        done += prefix;
    }

    if (!zstdDctx)
        zstdDctx = ZSTD_createDCtx();

    std::vector<unsigned char> compBuf;
    while (done < bytes) {
        uint64_t cur = offset + done;
        uint64_t rel = cur - zf.dirEnd;
        uint32_t blkIdx = (uint32_t)(rel / zf.blockSize);
        if (blkIdx >= zf.numBlocks)
            break;
        size_t inBlk = (size_t)(rel % zf.blockSize);
        size_t take = zf.blockSize - inBlk;
        if (take > bytes - done)
            take = bytes - done;

        int found = -1;
        int victim = 0;
        uint64_t oldest = ~0ull;
        for (int s = 0; s < kZimgCacheSlots; s++) {
            if (zimgCache[s].data && zimgCache[s].imgIdx == idx && zimgCache[s].blockIdx == blkIdx) {
                found = s;
                break;
            }
            if (!zimgCache[s].data) {
                victim = s;
                oldest = 0;
            } else if (zimgCache[s].lastUsed < oldest) {
                oldest = zimgCache[s].lastUsed;
                victim = s;
            }
        }

        if (found < 0) {
            ZimgCacheSlot &slot = zimgCache[victim];
            if (slot.cap < zf.blockSize) {
                delete[] slot.data;
                slot.data = new unsigned char[zf.blockSize];
                slot.cap = zf.blockSize;
            }
            uint64_t cStart = zf.blockOffsets[blkIdx];
            uint64_t cEnd = zf.blockOffsets[blkIdx + 1];
            if (cEnd <= cStart)
                return CDSTREAM_STATUS_READ_ERROR;
            size_t cSize = (size_t)(cEnd - cStart);
            compBuf.resize(cSize);
            if (!PreadExact(fd, &compBuf[0], cSize, (off_t)cStart))
                return CDSTREAM_STATUS_READ_ERROR;
            size_t dRes = ZSTD_decompressDCtx(zstdDctx, slot.data, zf.blockSize, &compBuf[0], cSize);
            if (ZSTD_isError(dRes))
                return CDSTREAM_STATUS_READ_ERROR;
            slot.imgIdx = idx;
            slot.blockIdx = blkIdx;
            slot.validBytes = (uint32_t)dRes;
            slot.lastUsed = ++zimgCacheClock;
            found = victim;
        } else {
            zimgCache[found].lastUsed = ++zimgCacheClock;
        }

        size_t avail = inBlk < zimgCache[found].validBytes ? zimgCache[found].validBytes - inBlk : 0;
        if (take > avail)
            take = avail;
        if (take > 0)
            memcpy((unsigned char *)buffer + done, zimgCache[found].data + inBlk, take);
        done += take;
        if (take == 0)
            break;
    }
    return 0;
}

#ifdef GTASA_HAS_OPUS
struct ZsfxBankEntry
{
    uint64_t origOffset;
    uint32_t origSize;
    uint64_t compOffset;
    uint32_t compSize;
};

struct ZsfxFile
{
    bool active;
    uint64_t origFileSize;
    std::vector<ZsfxBankEntry> banks;
};

struct ZsfxCacheSlot
{
    int imgIdx;
    uint32_t bankIdx;
    bool fullDecoded;
    uint64_t lastUsed;
    std::vector<unsigned char> data;
};

const int kZsfxCacheSlots = 8;
const uint32_t kSfxBankHeaderSize = 4804;  // sizeof(tBankHeader): 2 + 2 pad + 400 * 12
ZsfxFile zsfxFiles[MAX_CDIMAGES];
ZsfxCacheSlot zsfxCache[kZsfxCacheSlots];
uint64_t zsfxCacheClock = 0;

bool TryOpenZsfx(int idx, int fd)
{
    zsfxFiles[idx].active = false;
    zsfxFiles[idx].banks.clear();

    unsigned char hdr[24];
    if (!PreadExact(fd, hdr, 24, 0))
        return false;
    if (memcmp(hdr, "ZSFX", 4) != 0)
        return false;

    uint32_t version = 0, numBanks = 0;
    uint64_t origSize = 0;
    memcpy(&version, hdr + 4, 4);
    memcpy(&origSize, hdr + 8, 8);
    memcpy(&numBanks, hdr + 16, 4);
    if (version != 1 || numBanks == 0 || numBanks > 4096)
        return false;

    std::vector<ZsfxBankEntry> banks(numBanks);
    std::vector<unsigned char> rawDir((size_t)numBanks * 24);
    if (!PreadExact(fd, &rawDir[0], rawDir.size(), 24))
        return false;
    for (uint32_t i = 0; i < numBanks; i++) {
        const unsigned char *p = &rawDir[i * 24];
        memcpy(&banks[i].origOffset, p + 0, 8);
        memcpy(&banks[i].origSize, p + 8, 4);
        memcpy(&banks[i].compOffset, p + 12, 8);
        memcpy(&banks[i].compSize, p + 20, 4);
    }

    zsfxFiles[idx].active = true;
    zsfxFiles[idx].origFileSize = origSize;
    zsfxFiles[idx].banks.swap(banks);
    fprintf(stderr, "cdstream: ZSFX Opus-SFX active (idx=%d, orig=%.1f MB, banks=%u)\n",
            idx, (double)origSize / 1048576.0, numBanks);
    return true;
}

bool DecodeZsfxBank(int fd, const ZsfxBankEntry &be, bool headerOnly, std::vector<unsigned char> &out)
{
    if (!zstdDctx)
        zstdDctx = ZSTD_createDCtx();

    std::vector<unsigned char> blob(be.compSize);
    if (!PreadExact(fd, &blob[0], be.compSize, (off_t)be.compOffset))
        return false;
    if (blob.size() < 8)
        return false;

    uint32_t zHdrSize = 0;
    memcpy(&zHdrSize, &blob[0], 4);
    if (4 + zHdrSize + 4 > blob.size())
        return false;

    out.assign(headerOnly ? kSfxBankHeaderSize : be.origSize, 0);
    size_t hdrRes = ZSTD_decompressDCtx(zstdDctx, &out[0], kSfxBankHeaderSize, &blob[4], zHdrSize);
    if (ZSTD_isError(hdrRes) || hdrRes != kSfxBankHeaderSize)
        return false;
    if (headerOnly)
        return true;

    size_t pos = 4 + zHdrSize;
    uint16_t numSounds = 0;
    memcpy(&numSounds, &blob[pos], 2);
    pos += 4;  // uint16 numSounds + uint16 pad

    int opusErr = 0;
    OpusDecoder *dec = opus_decoder_create(48000, 1, &opusErr);
    if (!dec || opusErr != OPUS_OK)
        return false;

    std::vector<opus_int16> pcm48k;
    opus_int16 frameBuf[5760];

    for (uint16_t s = 0; s < numSounds; s++) {
        if (pos + 12 > blob.size()) {
            opus_decoder_destroy(dec);
            return false;
        }
        uint32_t origPcmBytes = 0, payloadBytes = 0;
        uint16_t origRate = 0;
        uint8_t codec = 0;
        memcpy(&origPcmBytes, &blob[pos + 0], 4);
        memcpy(&origRate, &blob[pos + 4], 2);
        codec = blob[pos + 6];
        memcpy(&payloadBytes, &blob[pos + 8], 4);
        pos += 12;
        if (pos + payloadBytes > blob.size()) {
            opus_decoder_destroy(dec);
            return false;
        }

        // Read this sound's exact BankOffset from the decompressed tBankHeader
        int32_t sndBankOff = 0;
        memcpy(&sndBankOff, &out[4 + (size_t)s * 12], 4);
        size_t dstOff = kSfxBankHeaderSize + (size_t)sndBankOff;
        if (dstOff + origPcmBytes > out.size()) {
            pos += payloadBytes;
            continue;
        }

        if (codec == 0) {
            if (payloadBytes > 0 && origPcmBytes > 0) {
                size_t dRes = ZSTD_decompressDCtx(zstdDctx, &out[dstOff], origPcmBytes, &blob[pos], payloadBytes);
                if (ZSTD_isError(dRes)) {
                    opus_decoder_destroy(dec);
                    return false;
                }
            }
        } else if (codec == 1 && payloadBytes >= 4 && origPcmBytes >= 2) {
            opus_decoder_ctl(dec, OPUS_RESET_STATE);
            uint32_t totalSamples48k = 0;
            memcpy(&totalSamples48k, &blob[pos], 4);
            size_t pCur = pos + 4;
            size_t pEnd = pos + payloadBytes;
            pcm48k.clear();
            pcm48k.reserve(totalSamples48k + 1920);
            while (pCur + 2 <= pEnd) {
                uint16_t pktLen = 0;
                memcpy(&pktLen, &blob[pCur], 2);
                pCur += 2;
                if (pCur + pktLen > pEnd)
                    break;
                int nDecoded = opus_decode(dec, &blob[pCur], pktLen, frameBuf, 5760, 0);
                pCur += pktLen;
                if (nDecoded > 0)
                    pcm48k.insert(pcm48k.end(), frameBuf, frameBuf + nDecoded);
            }
            // Strip Opus encoder pre-skip (312 samples at 48kHz) and resample to exact origSamples
            size_t preSkip = pcm48k.size() > 312 ? 312 : 0;
            size_t avail48k = pcm48k.size() > preSkip ? pcm48k.size() - preSkip : 0;
            if (avail48k > totalSamples48k && totalSamples48k > 0)
                avail48k = totalSamples48k;
            size_t origSamples = origPcmBytes / 2;
            int16_t *dstPcm = (int16_t *)&out[dstOff];
            if (avail48k >= 2 && origSamples > 0) {
                double ratio = (double)(avail48k - 1) / (double)(origSamples > 1 ? origSamples - 1 : 1);
                for (size_t k = 0; k < origSamples; k++) {
                    double srcPos = (double)k * ratio;
                    size_t i0 = (size_t)srcPos;
                    if (i0 + 1 >= avail48k) {
                        dstPcm[k] = pcm48k[preSkip + avail48k - 1];
                    } else {
                        double frac = srcPos - (double)i0;
                        double v = (double)pcm48k[preSkip + i0] * (1.0 - frac) + (double)pcm48k[preSkip + i0 + 1] * frac;
                        if (v > 32767.0) v = 32767.0;
                        if (v < -32768.0) v = -32768.0;
                        dstPcm[k] = (int16_t)v;
                    }
                }
            }
        }
        pos += payloadBytes;
    }

    opus_decoder_destroy(dec);
    return true;
}

int ZsfxReadRange(int idx, int fd, void *buffer, size_t bytes, uint64_t offset)
{
    ZsfxFile &sf = zsfxFiles[idx];
    if (offset >= sf.origFileSize)
        return 0;
    if (offset + bytes > sf.origFileSize)
        bytes = (size_t)(sf.origFileSize - offset);
    memset(buffer, 0, bytes);

    uint64_t reqEnd = offset + bytes;
    for (uint32_t b = 0; b < sf.banks.size(); b++) {
        const ZsfxBankEntry &be = sf.banks[b];
        uint64_t bStart = be.origOffset;
        uint64_t bEnd = be.origOffset + be.origSize;
        if (bEnd <= offset)
            continue;
        if (bStart >= reqEnd)
            break;

        uint64_t ovStart = offset > bStart ? offset : bStart;
        uint64_t ovEnd = reqEnd < bEnd ? reqEnd : bEnd;
        bool needHeaderOnly = (ovEnd - bStart) <= kSfxBankHeaderSize;

        int found = -1;
        int victim = 0;
        uint64_t oldest = ~0ull;
        for (int s = 0; s < kZsfxCacheSlots; s++) {
            if (!zsfxCache[s].data.empty() && zsfxCache[s].imgIdx == idx && zsfxCache[s].bankIdx == b) {
                found = s;
                break;
            }
            if (zsfxCache[s].data.empty()) {
                victim = s;
                oldest = 0;
            } else if (zsfxCache[s].lastUsed < oldest) {
                oldest = zsfxCache[s].lastUsed;
                victim = s;
            }
        }

        if (found < 0 || (!needHeaderOnly && !zsfxCache[found].fullDecoded)) {
            int target = (found >= 0) ? found : victim;
            if (!DecodeZsfxBank(fd, be, needHeaderOnly, zsfxCache[target].data))
                return CDSTREAM_STATUS_READ_ERROR;
            zsfxCache[target].imgIdx = idx;
            zsfxCache[target].bankIdx = b;
            zsfxCache[target].fullDecoded = !needHeaderOnly;
            zsfxCache[target].lastUsed = ++zsfxCacheClock;
            found = target;
        } else {
            zsfxCache[found].lastUsed = ++zsfxCacheClock;
        }

        size_t copyLen = (size_t)(ovEnd - ovStart);
        memcpy((unsigned char *)buffer + (ovStart - offset),
               &zsfxCache[found].data[(size_t)(ovStart - bStart)], copyLen);
    }
    return 0;
}
#endif  // GTASA_HAS_OPUS
#endif  // GTASA_HAS_ZSTD

#ifdef __EMSCRIPTEN__
const int kWebFdBase = 10000;
const size_t kWebChunkSize = 256 * 1024;  // 256 KB aligned HTTP Range chunks
const int kWebCacheSlots = 64;            // 16 MB in-memory LRU chunk cache

std::map<std::string, unsigned long long> webTier2Sizes;
std::string webUrls[MAX_CDIMAGES];
unsigned long long webSizes[MAX_CDIMAGES];

struct WebChunkSlot
{
    int imgIdx;
    unsigned int chunkIdx;
    unsigned long long lastUsed;
    size_t validBytes;
    unsigned char *data;
};

WebChunkSlot webCache[kWebCacheSlots];
unsigned long long webCacheClock = 0;

std::string NormalizeWebRelPath(const char *pFilename)
{
    std::string s = pFilename ? pFilename : "";
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\')
            s[i] = '/';
        else
            s[i] = (char)tolower((unsigned char)s[i]);
    }
    while (!s.empty() && isspace((unsigned char)s[0]))
        s.erase(0, 1);
    while (!s.empty() && isspace((unsigned char)s[s.size() - 1]))
        s.erase(s.size() - 1, 1);
    while (s.size() >= 2 && s[0] == '.' && s[1] == '/')
        s.erase(0, 2);
    while (!s.empty() && s[0] == '/')
        s.erase(0, 1);
    return s;
}

void LoadWebTier2Manifest()
{
    webTier2Sizes.clear();
    FILE *f = fopen("/data/.web_tier2.txt", "r");
    if (!f)
        return;
    char pathBuf[256];
    unsigned long long sz = 0;
    while (fscanf(f, "%255s %llu", pathBuf, &sz) == 2) {
        webTier2Sizes[NormalizeWebRelPath(pathBuf)] = sz;
    }
    fclose(f);
}

int WebFetchRangeSync(const char *url, unsigned long long start, unsigned long long end, unsigned char *dst, size_t maxLen)
{
    // Dispatch async fetch() on the browser main thread (which yields every frame so V8/Oilpan
    // immediately frees each 256 KB ArrayBuffer) instead of calling sync XMLHttpRequest inside the
    // non-yielding ReaderMain pthread worker (which caused 250+ MB PartitionAlloc bloat).
    struct FetchState {
        int32_t done;
        int32_t result;
    };
    FetchState state = { 0, -1 };
    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var u = UTF8ToString($0);
            var s = $1;
            var e = $2;
            var dstPtr = $3;
            var maxBytes = $4;
            var donePtr = $5;
            var resPtr = $6;
            var finish = function(n) {
                Atomics.store(HEAP32, resPtr >> 2, n);
                Atomics.store(HEAP32, donePtr >> 2, 1);
                Atomics.notify(HEAP32, donePtr >> 2, 1);
            };
            var cacheKey = u + '?r=' + s + '-' + e;
            var stats = window.__gtasaTier2Stats || (window.__gtasaTier2Stats = { diskHits: 0, netMisses: 0, stored: 0 });
            if (window.__gtasaTier2CachePromise === undefined) {
                if (typeof caches !== 'undefined' && caches && caches.open) {
                    window.__gtasaTier2CachePromise = caches.open('gtasa-tier2-v1').then(function(c) {
                        c.keys().then(function(ks) { stats.stored = ks ? ks.length : 0; }).catch(function() {});
                        return c;
                    }).catch(function() { return null; });
                } else {
                    window.__gtasaTier2CachePromise = Promise.resolve(null);
                }
            }
            var deliver = function(buf, fromDisk) {
                if (!buf) { finish(-1); return; }
                var n = buf.byteLength < maxBytes ? buf.byteLength : maxBytes;
                HEAPU8.set(new Uint8Array(buf, 0, n), dstPtr);
                if (fromDisk) stats.diskHits++;
                else stats.netMisses++;
                finish(n);
            };
            var attempt = 0;
            var runNetFetch = function(diskCache) {
                var ac = (typeof AbortController !== 'undefined') ? new AbortController() : null;
                var tid = ac ? setTimeout(function() { try { ac.abort(); } catch (ex) {} }, 12000) : 0;
                fetch(u, {
                    headers: { 'Range': 'bytes=' + s + '-' + e },
                    signal: ac ? ac.signal : undefined
                }).then(function(resp) {
                    if (tid) clearTimeout(tid);
                    if (resp.status !== 206 && resp.status !== 200) {
                        throw new Error('HTTP ' + resp.status);
                    }
                    return resp.arrayBuffer();
                }).then(function(buf) {
                    deliver(buf, false);
                    if (buf && diskCache && stats.stored < 1400) {
                        stats.stored++;
                        diskCache.put(cacheKey, new Response(buf, {
                            status: 200,
                            headers: { 'Content-Type': 'application/octet-stream' }
                        })).catch(function() {});
                    }
                }).catch(function(err) {
                    if (tid) clearTimeout(tid);
                    if (++attempt < 3) {
                        setTimeout(function() { runNetFetch(diskCache); }, 250 * attempt);
                    } else {
                        console.error('[cdstream] WebFetchRangeSync failed:', u, s, e, err);
                        finish(-1);
                    }
                });
            };
            window.__gtasaTier2CachePromise.then(function(diskCache) {
                if (!diskCache) {
                    runNetFetch(null);
                    return;
                }
                diskCache.match(cacheKey).then(function(hit) {
                    if (hit) {
                        return hit.arrayBuffer().then(function(buf) { deliver(buf, true); });
                    }
                    runNetFetch(diskCache);
                }).catch(function() {
                    runNetFetch(diskCache);
                });
            });
        },
        url, (double)start, (double)end, dst, (int)maxLen, &state.done, &state.result);
    while (__atomic_load_n(&state.done, __ATOMIC_ACQUIRE) == 0) {
        emscripten_futex_wait(&state.done, 0, 5000.0);
    }
    return state.result;
}

int WebReadRange(int imgIdx, void *buffer, size_t bytes, unsigned long long offset)
{
    if (imgIdx < 0 || imgIdx >= MAX_CDIMAGES || webUrls[imgIdx].empty())
        return CDSTREAM_STATUS_READ_ERROR;
    unsigned long long fileSize = webSizes[imgIdx];
    if (offset >= fileSize)
        return 0;
    if (offset + bytes > fileSize)
        bytes = (size_t)(fileSize - offset);

    size_t done = 0;
    int hits = 0, misses = 0, reqs = 0;
    unsigned long long fetched = 0;

    while (done < bytes) {
        unsigned long long cur = offset + done;
        unsigned int chunkIdx = (unsigned int)(cur / kWebChunkSize);
        size_t inChunk = (size_t)(cur % kWebChunkSize);
        size_t take = kWebChunkSize - inChunk;
        if (take > bytes - done)
            take = bytes - done;

        // Find chunk in LRU cache
        int found = -1;
        int victim = 0;
        unsigned long long oldest = ~0ull;
        for (int i = 0; i < kWebCacheSlots; i++) {
            if (webCache[i].data && webCache[i].imgIdx == imgIdx && webCache[i].chunkIdx == chunkIdx) {
                found = i;
                break;
            }
            if (!webCache[i].data) {
                victim = i;
                oldest = 0;
            } else if (webCache[i].lastUsed < oldest) {
                oldest = webCache[i].lastUsed;
                victim = i;
            }
        }

        if (found >= 0) {
            hits++;
            webCache[found].lastUsed = ++webCacheClock;
            size_t avail = inChunk < webCache[found].validBytes ? webCache[found].validBytes - inChunk : 0;
            if (take > avail)
                take = avail;
            if (take > 0)
                memcpy((unsigned char *)buffer + done, webCache[found].data + inChunk, take);
            done += take;
            if (take == 0)
                break;
        } else {
            misses++;
            WebChunkSlot &slot = webCache[victim];
            if (!slot.data)
                slot.data = new unsigned char[kWebChunkSize];
            unsigned long long chunkStart = (unsigned long long)chunkIdx * kWebChunkSize;
            unsigned long long chunkEnd = chunkStart + kWebChunkSize - 1;
            if (chunkEnd >= fileSize)
                chunkEnd = fileSize - 1;
            int got = WebFetchRangeSync(webUrls[imgIdx].c_str(), chunkStart, chunkEnd, slot.data, kWebChunkSize);
            if (got <= 0)
                return CDSTREAM_STATUS_READ_ERROR;
            reqs++;
            fetched += (unsigned long long)got;
            slot.imgIdx = imgIdx;
            slot.chunkIdx = chunkIdx;
            slot.validBytes = (size_t)got;
            slot.lastUsed = ++webCacheClock;
            size_t avail = inChunk < slot.validBytes ? slot.validBytes - inChunk : 0;
            if (take > avail)
                take = avail;
            if (take > 0)
                memcpy((unsigned char *)buffer + done, slot.data + inChunk, take);
            done += take;
            if (take == 0)
                break;
        }
    }

    MAIN_THREAD_ASYNC_EM_ASM(
        {
            if (typeof window !== 'undefined' && window.__gtasaStreamStats) {
                window.__gtasaStreamStats.bytesFetched += $0;
                window.__gtasaStreamStats.requests += $1;
                window.__gtasaStreamStats.cacheHits += $2;
                window.__gtasaStreamStats.cacheMisses += $3;
            }
        },
        (double)fetched, reqs, hits, misses);
    return 0;
}
#endif

pthread_t reader;
bool readerRunning;
bool readerStopping;
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t queued = PTHREAD_COND_INITIALIZER;  // a request was added (or the reader should stop)
pthread_cond_t done = PTHREAD_COND_INITIALIZER;    // a request ended (on the monotonic clock: CdStreamInit)
int *queue;  // channels in request order, a ring of numChannels + 1
int queueFirst, queueLast;

void *ReaderMain(void *)
{
    pthread_mutex_lock(&lock);
    for (;;) {
        PortWaitNote("a CD stream request");
        while (queueFirst == queueLast && !readerStopping)
            pthread_cond_wait(&queued, &lock);
        PortWaitNote(NULL);
        if (readerStopping)
            break;
        Channel &channel = channels[queue[queueFirst]];
        channel.loading = true;
        int file = channel.file;
        int imgIdx = channel.imgIdx;
        void *buffer = channel.buffer;
        size_t bytes = (size_t)channel.size * CDSTREAM_SECTOR_SIZE;
        off_t offset = (off_t)channel.posn * CDSTREAM_SECTOR_SIZE;
        pthread_mutex_unlock(&lock);

        int error = 0;
#ifdef __EMSCRIPTEN__
        if (file >= kWebFdBase) {
            error = WebReadRange(file - kWebFdBase, buffer, bytes, (unsigned long long)offset);
        } else
#endif
#ifdef GTASA_HAS_ZSTD
        if (imgIdx >= 0 && imgIdx < MAX_CDIMAGES && zimgFiles[imgIdx].active) {
            error = ZimgReadRange(imgIdx, file, buffer, bytes, (uint64_t)offset);
        } else
#ifdef GTASA_HAS_OPUS
        if (imgIdx >= 0 && imgIdx < MAX_CDIMAGES && zsfxFiles[imgIdx].active) {
            error = ZsfxReadRange(imgIdx, file, buffer, bytes, (uint64_t)offset);
        } else
#endif
#endif
        {
            (void)imgIdx;
            size_t total = 0;
            while (total < bytes) {
                ssize_t got = pread(file, (char *)buffer + total, bytes - total, offset + total);
                if (got < 0 && errno == EINTR)
                    continue;
                if (got <= 0) {
                    // Fix (#5711): the end of the file inside the request (a truncated image) is an error too.
                    if (got < 0 || bytes - total >= CDSTREAM_SECTOR_SIZE)
                        error = CDSTREAM_STATUS_READ_ERROR;
                    else
                        memset((char *)buffer + total, 0, bytes - total);
                    break;
                }
                total += (size_t)got;
            }
        }

        pthread_mutex_lock(&lock);
        channel.error = error;
        channel.size = 0;
        channel.loading = false;
        queueFirst = (queueFirst + 1) % (numChannels + 1);
        pthread_cond_broadcast(&done);
    }
    pthread_mutex_unlock(&lock);
    return NULL;
}

}  // namespace

int32 GetGTA3ImgSize()
{
#ifdef __EMSCRIPTEN__
    if (webSizes[0] > 0)
        return (int32)webSizes[0];
#endif
#ifdef GTASA_HAS_ZSTD
    if (zimgFiles[0].active)
        return (int32)zimgFiles[0].origFileSize;
#endif
    struct stat info;
    if (imageFiles[0] < 0 || fstat(imageFiles[0], &info) != 0)
        return 0;
    return (int32)info.st_size;
}

void CdStreamInit(int count)
{
    for (int i = 0; i < MAX_CDIMAGES; i++) {
        imageFiles[i] = -1;
        gCdImageNames[i][0] = '\0';
#ifdef __EMSCRIPTEN__
        webUrls[i].clear();
        webSizes[i] = 0;
#endif
#ifdef GTASA_HAS_ZSTD
        zimgFiles[i].active = false;
        zimgFiles[i].blockOffsets.clear();
#ifdef GTASA_HAS_OPUS
        zsfxFiles[i].active = false;
        zsfxFiles[i].banks.clear();
#endif
#endif
    }
#ifdef GTASA_HAS_ZSTD
    for (int i = 0; i < kZimgCacheSlots; i++) {
        zimgCache[i].imgIdx = -1;
        zimgCache[i].blockIdx = 0;
        zimgCache[i].lastUsed = 0;
        zimgCache[i].validBytes = 0;
        zimgCache[i].data = NULL;
        zimgCache[i].cap = 0;
    }
#ifdef GTASA_HAS_OPUS
    for (int i = 0; i < kZsfxCacheSlots; i++) {
        zsfxCache[i].imgIdx = -1;
        zsfxCache[i].bankIdx = 0;
        zsfxCache[i].fullDecoded = false;
        zsfxCache[i].lastUsed = 0;
        zsfxCache[i].data.clear();
    }
#endif
#endif
#ifdef __EMSCRIPTEN__
    LoadWebTier2Manifest();
    for (int i = 0; i < kWebCacheSlots; i++) {
        webCache[i].imgIdx = -1;
        webCache[i].chunkIdx = 0;
        webCache[i].lastUsed = 0;
        webCache[i].validBytes = 0;
        webCache[i].data = NULL;
    }
#endif
    numChannels = count;
    channels = new Channel[count];
    memset(channels, 0, sizeof(Channel) * count);
    queue = new int[count + 1];
    queueFirst = queueLast = 0;
#if !defined(__APPLE__)
    // CdStreamWait's timed wait counts on the monotonic clock, so a change of the wall clock can't stretch it. macOS
    // has no pthread_condattr_setclock: its wait is relative (pthread_cond_timedwait_relative_np)
    pthread_condattr_t attributes;
    pthread_condattr_init(&attributes);
    pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC);
    pthread_cond_destroy(&done);
    pthread_cond_init(&done, &attributes);
    pthread_condattr_destroy(&attributes);
#endif
    readerStopping = false;
    readerRunning = pthread_create(&reader, NULL, ReaderMain, NULL) == 0;
    if (!readerRunning)
        printf("%s: failed to create streaming thread\n", "cdvd_stream");
}

void CdStreamShutdown()
{
    if (readerRunning) {
        pthread_mutex_lock(&lock);
        readerStopping = true;
        pthread_cond_broadcast(&queued);
        pthread_mutex_unlock(&lock);
        pthread_join(reader, NULL);
        readerRunning = false;
    }
    delete[] queue;
    delete[] channels;
    queue = NULL;
    channels = NULL;
}

int CdStreamOpen(const char *pFilename, bool)
{
    int i;
    for (i = 0; i < MAX_CDIMAGES; i++)
        if (imageFiles[i] < 0)
            break;
    // Fix (#5713): a failure returns -1 (CdStream.h), where this returned 0 as PC did: the image in slot 0 (the first
    // one opened, an SFX pak or gta3.img), so the failed image's reads went to another one. -D_FILE_OFFSET_BITS=64
    // (CMakeLists.txt) lets the i386 build open an image of 2 GB or more, which failed with EOVERFLOW
    if (i == MAX_CDIMAGES)
        return -1;
#ifdef __EMSCRIPTEN__
    {
        std::string norm = NormalizeWebRelPath(pFilename);
        std::map<std::string, unsigned long long>::const_iterator it = webTier2Sizes.find(norm);
        if (it != webTier2Sizes.end()) {
            imageFiles[i] = kWebFdBase + i;
            webUrls[i] = std::string("/assets/") + norm;
            webSizes[i] = it->second;
            strncpy(gCdImageNames[i], pFilename, sizeof(gCdImageNames[i]) - 1);
            gCdImageNames[i][sizeof(gCdImageNames[i]) - 1] = '\0';
            fprintf(stderr, "cdstream(web): opened %s via HTTP Range (%.1f MB)\n", norm.c_str(),
                    (double)it->second / 1048576.0);
            return i << CDSTREAM_IMAGE_SHIFT;
        }
    }
#endif
    imageFiles[i] = open(ResolvePath(pFilename).c_str(), O_RDONLY);
    if (imageFiles[i] < 0)
        return -1;
#ifdef GTASA_HAS_ZSTD
    if (!TryOpenZimg(i, imageFiles[i])) {
#ifdef GTASA_HAS_OPUS
        TryOpenZsfx(i, imageFiles[i]);
#endif
    }
#endif
    strncpy(gCdImageNames[i], pFilename, sizeof(gCdImageNames[i]) - 1);
    gCdImageNames[i][sizeof(gCdImageNames[i]) - 1] = '\0';
    return i << CDSTREAM_IMAGE_SHIFT;
}

int CdStreamRead(int cid, void *pBuffer, unsigned int posn, unsigned int size)
{
    lastPosnRead = posn + size;
    unsigned image = posn >> CDSTREAM_IMAGE_SHIFT;
    pthread_mutex_lock(&lock);
    Channel &channel = channels[cid];
    if (channel.size || channel.loading) {
        pthread_mutex_unlock(&lock);
        return 0;
    }
    // ours (#5713): an image that isn't a slot (CdStreamOpen's -1 kept as a handle) has no file, so the read fails
    channel.file = image < MAX_CDIMAGES ? imageFiles[image] : -1;
    channel.imgIdx = image < MAX_CDIMAGES ? (int)image : -1;
    channel.error = 0;
    channel.posn = posn & CDSTREAM_SECTOR_MASK;
    channel.size = size;
    channel.buffer = pBuffer;
    if (portRateTrace) {
        portRateCdReads++;
        portRateCdBytes += (unsigned long long)size * CDSTREAM_SECTOR_SIZE;
    }
    queue[queueLast] = cid;
    queueLast = (queueLast + 1) % (numChannels + 1);
    pthread_cond_signal(&queued);
    pthread_mutex_unlock(&lock);
    return 1;
}

int CdStreamGetStatus(int cid)
{
    int status = 0;
    pthread_mutex_lock(&lock);
    Channel &channel = channels[cid];
    if (channel.loading)
        status = CDSTREAM_STATUS_READING;
    else if (channel.size)
        status = CDSTREAM_STATUS_QUEUED;
    else if (channel.error) {
        status = channel.error;
        channel.error = 0;
    }
    pthread_mutex_unlock(&lock);
    return status;
}

int CdStreamGetLastPosn() { return lastPosnRead; }

int CdStreamSync(int cid)
{
    unsigned long long start = portRateTrace ? PortNanoseconds() : 0;
    pthread_mutex_lock(&lock);
    Channel &channel = channels[cid];
    if (channel.size)
        PortWaitNote("the CD stream's read of a channel (CdStreamSync)", &channel);
    while (channel.size)
        pthread_cond_wait(&done, &lock);
    PortWaitNote(NULL);
    channel.loading = false;
    int error = channel.error;
    pthread_mutex_unlock(&lock);
    if (portRateTrace)
        portRateCdWait += PortNanoseconds() - start;
    return error;
}

// The streaming loop's bounded wait (#5706, CdStream.h). The same lock and condition as CdStreamSync, so the read's end
// can't be missed; the reader never waits for the main thread, so this can't deadlock with it, and the time limit
// holds however slow the disk is (the read goes on, and a later CdStreamGetStatus or CdStreamSync takes it)
int CdStreamWait(int cid, unsigned int microseconds)
{
    unsigned long long start = portRateTrace ? PortNanoseconds() : 0;
    pthread_mutex_lock(&lock);
    Channel &channel = channels[cid];
    if (channel.size) {
        PortWaitNote("the CD stream's read of a channel (CdStreamWait)", &channel);
#if defined(__APPLE__)
        unsigned long long until = PortNanoseconds() + microseconds * 1000ull;
        while (channel.size) {
            unsigned long long now = PortNanoseconds();
            if (now >= until)
                break;
            struct timespec left;
            left.tv_sec = (time_t)((until - now) / 1000000000ull);
            left.tv_nsec = (long)((until - now) % 1000000000ull);
            pthread_cond_timedwait_relative_np(&done, &lock, &left);
        }
#else
        struct timespec until;
        clock_gettime(CLOCK_MONOTONIC, &until);
        until.tv_sec += microseconds / 1000000;
        until.tv_nsec += (long)(microseconds % 1000000) * 1000L;
        if (until.tv_nsec >= 1000000000L) {
            until.tv_sec++;
            until.tv_nsec -= 1000000000L;
        }
        while (channel.size)
            if (pthread_cond_timedwait(&done, &lock, &until) == ETIMEDOUT)
                break;
#endif
        PortWaitNote(NULL);
    }
    int ended = channel.size == 0;
    pthread_mutex_unlock(&lock);
    if (portRateTrace)
        portRateCdWait += PortNanoseconds() - start;
    return ended;
}

void CdStreamRemoveImages()
{
    for (int i = 0; i < numChannels; i++)
        CdStreamSync(i);
    for (int i = 0; i < MAX_CDIMAGES; i++) {
#ifdef __EMSCRIPTEN__
        if (imageFiles[i] >= kWebFdBase) {
            webUrls[i].clear();
            webSizes[i] = 0;
        } else
#endif
        if (imageFiles[i] >= 0)
            close(imageFiles[i]);
        imageFiles[i] = -1;
        gCdImageNames[i][0] = '\0';
#ifdef GTASA_HAS_ZSTD
        zimgFiles[i].active = false;
        zimgFiles[i].blockOffsets.clear();
#ifdef GTASA_HAS_OPUS
        zsfxFiles[i].active = false;
        zsfxFiles[i].banks.clear();
#endif
#endif
    }
#ifdef GTASA_HAS_ZSTD
    for (int i = 0; i < kZimgCacheSlots; i++)
        zimgCache[i].imgIdx = -1;
#ifdef GTASA_HAS_OPUS
    for (int i = 0; i < kZsfxCacheSlots; i++) {
        zsfxCache[i].imgIdx = -1;
        zsfxCache[i].data.clear();
    }
#endif
#endif
}
