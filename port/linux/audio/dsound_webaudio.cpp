// DirectSound 8 software mixer backend for WebAssembly / Emscripten over SDL2 WebAudio.
// Lets GTA:SA's real PC audio engine (AEAudioHardwarePC, AEStaticChannel_PC, AEStreamingChannel,
// AESmoothFadeThread) run in the browser with full SFX, voices, and Ogg Vorbis radio streams.

#include <dsound.h>
#include <SDL.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <vector>

extern "C" {
extern const GUID GUID_NULL = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
extern const GUID IID_IDirectSound3DListener = {0x279AFA84, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
extern const GUID IID_IDirectSound3DBuffer = {0x279AFA86, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
extern const GUID IID_IKsPropertySet = {0x31efac30, 0x515c, 0x11d0, {0xa9, 0xaa, 0x00, 0xaa, 0x00, 0x61, 0xbe, 0x93}};
extern const GUID IID_IDirectSoundFXParamEq = {0xc03ca9fe, 0xfe90, 0x4204, {0x80, 0x78, 0x82, 0x33, 0x4c, 0xd1, 0x77, 0xda}};
extern const GUID GUID_DSFX_STANDARD_PARAMEQ = {0x120ced89, 0x3bf4, 0x4173, {0xa1, 0x32, 0x3c, 0xb4, 0x06, 0xcf, 0x32, 0x31}};
extern const GUID GUID_All_Objects = {0xaa114de5, 0xc262, 0x4169, {0xa1, 0xc8, 0x23, 0xd6, 0x98, 0xcc, 0x73, 0xb5}};
extern const GUID EAXPROPERTYID_EAX40_Context = {0x1d4870ad, 0x0def, 0x43c0, {0xa4, 0x0c, 0x52, 0x36, 0x32, 0x29, 0x63, 0x42}};
extern const GUID EAXPROPERTYID_EAX40_FXSlot0 = {0xc4d79f1e, 0xf1ac, 0x436b, {0xa8, 0x1d, 0xa7, 0x38, 0xe7, 0x04, 0x54, 0x69}};
extern const GUID EAXPROPERTYID_EAX40_Source = {0x1b86b823, 0x22df, 0x4eae, {0x8b, 0x3c, 0x12, 0x78, 0xce, 0x54, 0x42, 0x27}};
}

namespace {

constexpr int kOutputRate = 48000;

float GainFromVolume(LONG mB)
{
    if (mB <= -10000)
        return 0.0f;
    if (mB >= 0)
        return 1.0f;
    return powf(10.0f, (float)mB / 2000.0f);
}

struct ListenerState {
    float pos[3] = {0.0f, 0.0f, 0.0f};
    float front[3] = {0.0f, 0.0f, 1.0f};
    float top[3] = {0.0f, 1.0f, 0.0f};
};

class WebBuffer;

pthread_mutex_t g_mixerMutex = PTHREAD_MUTEX_INITIALIZER;
std::vector<WebBuffer *> g_buffers;
ListenerState g_listener;
SDL_AudioDeviceID g_audioDev = 0;
int g_actualRate = kOutputRate;
#ifdef __EMSCRIPTEN__
bool g_webAudioStarted = false;
constexpr int kWebFrames = 4096;
float g_webMixBuf[kWebFrames * 2];
#endif

class WebListener : public IDirectSound3DListener {
    volatile LONG refs = 1;

public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object) override
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return __atomic_add_fetch(&refs, 1, __ATOMIC_ACQ_REL); }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = __atomic_sub_fetch(&refs, 1, __ATOMIC_ACQ_REL);
        if (left == 0)
            delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD) override
    {
        pthread_mutex_lock(&g_mixerMutex);
        g_listener.pos[0] = x;
        g_listener.pos[1] = y;
        g_listener.pos[2] = z;
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE SetOrientation(D3DVALUE fx, D3DVALUE fy, D3DVALUE fz,
                                             D3DVALUE tx, D3DVALUE ty, D3DVALUE tz, DWORD) override
    {
        pthread_mutex_lock(&g_mixerMutex);
        g_listener.front[0] = fx; g_listener.front[1] = fy; g_listener.front[2] = fz;
        g_listener.top[0] = tx;   g_listener.top[1] = ty;   g_listener.top[2] = tz;
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE SetRolloffFactor(D3DVALUE, DWORD) override { return DS_OK; }
    HRESULT STDMETHODCALLTYPE SetDopplerFactor(D3DVALUE, DWORD) override { return DS_OK; }
    HRESULT STDMETHODCALLTYPE CommitDeferredSettings() override { return DS_OK; }
};

class WebParamEq : public IDirectSoundFXParamEq {
    volatile LONG refs = 1;

public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object) override
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return __atomic_add_fetch(&refs, 1, __ATOMIC_ACQ_REL); }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = __atomic_sub_fetch(&refs, 1, __ATOMIC_ACQ_REL);
        if (left == 0)
            delete this;
        return left;
    }
    HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDSFXParamEq) override { return DS_OK; }
};

class WebBuffer : public IDirectSoundBuffer8 {
    class Buffer3D : public IDirectSound3DBuffer {
    public:
        WebBuffer *owner = NULL;
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **obj) override { return owner->QueryInterface(iid, obj); }
        ULONG STDMETHODCALLTYPE AddRef() override { return owner->AddRef(); }
        ULONG STDMETHODCALLTYPE Release() override { return owner->Release(); }
        HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD) override
        {
            pthread_mutex_lock(&g_mixerMutex);
            owner->pos3d[0] = x;
            owner->pos3d[1] = y;
            owner->pos3d[2] = z;
            pthread_mutex_unlock(&g_mixerMutex);
            return DS_OK;
        }
    };

    class Props : public IKsPropertySet {
    public:
        WebBuffer *owner = NULL;
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **obj) override { return owner->QueryInterface(iid, obj); }
        ULONG STDMETHODCALLTYPE AddRef() override { return owner->AddRef(); }
        ULONG STDMETHODCALLTYPE Release() override { return owner->Release(); }
        HRESULT STDMETHODCALLTYPE Set(REFGUID, ULONG, LPVOID, ULONG, LPVOID, ULONG) override { return DS_OK; }
    };

    volatile LONG refs = 1;
    Buffer3D facet3d;
    Props props;

public:
    bool primary = false;
    DWORD caps = 0;
    uint8_t *data = NULL;
    DWORD sizeBytes = 0;
    int channels = 1;
    int bitsPerSample = 16;
    DWORD sampleRate = 44100;
    LONG volumeMb = 0;
    bool playing = false;
    bool looping = false;
    double playSamplePos = 0.0;
    float pos3d[3] = {0.0f, 0.0f, 0.0f};
    bool is3d = false;

    WebBuffer()
    {
        facet3d.owner = this;
        props.owner = this;
    }

    ~WebBuffer()
    {
        pthread_mutex_lock(&g_mixerMutex);
        auto it = std::find(g_buffers.begin(), g_buffers.end(), this);
        if (it != g_buffers.end())
            g_buffers.erase(it);
        pthread_mutex_unlock(&g_mixerMutex);
        free(data);
    }

    HRESULT Create(LPCDSBUFFERDESC desc)
    {
        if (!desc)
            return DSERR_INVALIDPARAM;
        caps = desc->dwFlags;
        primary = (caps & DSBCAPS_PRIMARYBUFFER) != 0;
        is3d = (caps & DSBCAPS_CTRL3D) != 0;

        if (!primary) {
            if (!desc->lpwfxFormat || desc->dwBufferBytes == 0)
                return DSERR_INVALIDPARAM;
            channels = desc->lpwfxFormat->nChannels > 0 ? desc->lpwfxFormat->nChannels : 1;
            bitsPerSample = desc->lpwfxFormat->wBitsPerSample > 0 ? desc->lpwfxFormat->wBitsPerSample : 16;
            sampleRate = desc->lpwfxFormat->nSamplesPerSec > 0 ? desc->lpwfxFormat->nSamplesPerSec : 44100;
            sizeBytes = desc->dwBufferBytes;
            data = (uint8_t *)calloc(1, sizeBytes);
            if (!data)
                return DSERR_GENERIC;

            pthread_mutex_lock(&g_mixerMutex);
            g_buffers.push_back(this);
            pthread_mutex_unlock(&g_mixerMutex);
        }
        return DS_OK;
    }

    void MixInto(float *outStereo, int numFrames, int outRate)
    {
        if (!playing || !data || sizeBytes == 0 || bitsPerSample != 16 || (channels != 1 && channels != 2) || outRate <= 0)
            return;

        int frameBytes = channels * 2;
        DWORD totalFrames = sizeBytes / (DWORD)frameBytes;
        if (totalFrames == 0)
            return;
        if (!std::isfinite(playSamplePos) || playSamplePos < 0.0)
            playSamplePos = 0.0;

        float gain = GainFromVolume(volumeMb);
        if (gain <= 0.0001f) {
            double advance = (double)numFrames * ((double)sampleRate / (double)outRate);
            playSamplePos += advance;
            if (looping) {
                playSamplePos = fmod(playSamplePos, (double)totalFrames);
            } else if (playSamplePos >= (double)totalFrames) {
                playSamplePos = 0.0;
                playing = false;
            }
            return;
        }

        // Compute stereo pan for 3D buffers relative to listener
        float gainL = gain;
        float gainR = gain;
        if (is3d && channels == 1) {
            float dx = pos3d[0] - g_listener.pos[0];
            float dy = pos3d[1] - g_listener.pos[1];
            float dz = pos3d[2] - g_listener.pos[2];
            float dist = sqrtf(dx * dx + dy * dy + dz * dz);
            if (dist > 0.001f) {
                // Right vector = top x front (DirectSound left-handed coordinates)
                float rx = g_listener.top[1] * g_listener.front[2] - g_listener.top[2] * g_listener.front[1];
                float ry = g_listener.top[2] * g_listener.front[0] - g_listener.top[0] * g_listener.front[2];
                float rz = g_listener.top[0] * g_listener.front[1] - g_listener.top[1] * g_listener.front[0];
                float rlen = sqrtf(rx * rx + ry * ry + rz * rz);
                float pan = 0.0f;
                if (rlen > 0.001f) {
                    pan = (dx * rx + dy * ry + dz * rz) / (dist * rlen);
                    if (pan < -1.0f) pan = -1.0f;
                    if (pan > 1.0f) pan = 1.0f;
                }
                gainL = gain * sqrtf(0.5f * (1.0f - pan));
                gainR = gain * sqrtf(0.5f * (1.0f + pan));
            }
        }

        const int16_t *pcm = (const int16_t *)data;
        double step = (double)sampleRate / (double)outRate;
        constexpr float kInv32768 = 1.0f / 32768.0f;

        for (int i = 0; i < numFrames; ++i) {
            DWORD idx0 = (DWORD)playSamplePos;
            if (idx0 >= totalFrames) {
                if (looping) {
                    playSamplePos = fmod(playSamplePos, (double)totalFrames);
                    idx0 = (DWORD)playSamplePos;
                } else {
                    playSamplePos = 0.0;
                    playing = false;
                    break;
                }
            }
            DWORD idx1 = idx0 + 1;
            if (idx1 >= totalFrames)
                idx1 = looping ? 0 : idx0;
            float frac = (float)(playSamplePos - (double)idx0);

            if (channels == 1) {
                float s0 = (float)pcm[idx0] * kInv32768;
                float s1 = (float)pcm[idx1] * kInv32768;
                float s = s0 + (s1 - s0) * frac;
                outStereo[i * 2 + 0] += s * gainL;
                outStereo[i * 2 + 1] += s * gainR;
            } else {
                float l0 = (float)pcm[idx0 * 2 + 0] * kInv32768;
                float r0 = (float)pcm[idx0 * 2 + 1] * kInv32768;
                float l1 = (float)pcm[idx1 * 2 + 0] * kInv32768;
                float r1 = (float)pcm[idx1 * 2 + 1] * kInv32768;
                outStereo[i * 2 + 0] += (l0 + (l1 - l0) * frac) * gainL;
                outStereo[i * 2 + 1] += (r0 + (r1 - r0) * frac) * gainR;
            }

            playSamplePos += step;
        }
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **object) override
    {
        *object = NULL;
        if (primary && iid == IID_IDirectSound3DListener) {
            *object = static_cast<IDirectSound3DListener *>(new WebListener);
            return DS_OK;
        }
        if (!primary && is3d && iid == IID_IDirectSound3DBuffer) {
            AddRef();
            *object = static_cast<IDirectSound3DBuffer *>(&facet3d);
            return DS_OK;
        }
        if (!primary && iid == IID_IKsPropertySet) {
            AddRef();
            *object = static_cast<IKsPropertySet *>(&props);
            return DS_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return __atomic_add_fetch(&refs, 1, __ATOMIC_ACQ_REL); }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = __atomic_sub_fetch(&refs, 1, __ATOMIC_ACQ_REL);
        if (left == 0)
            delete this;
        return left;
    }

    HRESULT STDMETHODCALLTYPE GetCurrentPosition(LPDWORD play, LPDWORD write) override
    {
        pthread_mutex_lock(&g_mixerMutex);
        DWORD frameBytes = (DWORD)(channels * (bitsPerSample / 8));
        DWORD posBytes = 0;
        if (frameBytes > 0 && sizeBytes > 0) {
            posBytes = ((DWORD)playSamplePos * frameBytes) % sizeBytes;
        }
        if (play)
            *play = posBytes;
        if (write)
            *write = (sizeBytes > 0) ? ((posBytes + frameBytes * 256u) % sizeBytes) : 0;
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetVolume(LPLONG volume) override
    {
        if (volume)
            *volume = volumeMb;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetStatus(LPDWORD status) override
    {
        if (status) {
            pthread_mutex_lock(&g_mixerMutex);
            DWORD st = 0;
            if (playing) {
                st |= DSBSTATUS_PLAYING;
                if (looping)
                    st |= DSBSTATUS_LOOPING;
            }
            pthread_mutex_unlock(&g_mixerMutex);
            *status = st;
        }
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Lock(DWORD offset, DWORD bytes, LPVOID *audio1, LPDWORD bytes1,
                                   LPVOID *audio2, LPDWORD bytes2, DWORD flags) override
    {
        if (!data || sizeBytes == 0)
            return DSERR_INVALIDPARAM;
        if (flags & DSBLOCK_ENTIREBUFFER) {
            offset = 0;
            bytes = sizeBytes;
        }
        if (offset >= sizeBytes)
            offset %= sizeBytes;
        if (bytes > sizeBytes)
            bytes = sizeBytes;

        DWORD first = std::min(bytes, sizeBytes - offset);
        DWORD second = bytes - first;
        if (audio1) *audio1 = data + offset;
        if (bytes1) *bytes1 = first;
        if (audio2) *audio2 = (second > 0) ? data : NULL;
        if (bytes2) *bytes2 = second;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Play(DWORD, DWORD, DWORD flags) override
    {
        pthread_mutex_lock(&g_mixerMutex);
        playing = true;
        looping = (flags & DSBPLAY_LOOPING) != 0;
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD position) override
    {
        pthread_mutex_lock(&g_mixerMutex);
        DWORD frameBytes = (DWORD)(channels * (bitsPerSample / 8));
        if (frameBytes > 0 && sizeBytes > 0) {
            playSamplePos = (double)((position % sizeBytes) / frameBytes);
        } else {
            playSamplePos = 0.0;
        }
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX) override { return DS_OK; }

    HRESULT STDMETHODCALLTYPE SetVolume(LONG volume) override
    {
        pthread_mutex_lock(&g_mixerMutex);
        volumeMb = volume;
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetFrequency(DWORD frequency) override
    {
        pthread_mutex_lock(&g_mixerMutex);
        if (frequency >= 100 && frequency <= 200000)
            sampleRate = frequency;
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Stop() override
    {
        pthread_mutex_lock(&g_mixerMutex);
        playing = false;
        pthread_mutex_unlock(&g_mixerMutex);
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE Unlock(LPVOID, DWORD, LPVOID, DWORD) override { return DS_OK; }
    HRESULT STDMETHODCALLTYPE Restore() override { return DS_OK; }

    HRESULT STDMETHODCALLTYPE SetFX(DWORD count, LPDSEFFECTDESC, LPDWORD results) override
    {
        if (results) {
            for (DWORD i = 0; i < count; ++i)
                results[i] = 2;  // DSFXR_LOCSOFTWARE
        }
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetObjectInPath(REFGUID, DWORD, REFGUID iid, LPVOID *out) override
    {
        *out = NULL;
        if (iid == IID_IDirectSoundFXParamEq) {
            *out = static_cast<IDirectSoundFXParamEq *>(new WebParamEq);
            return DS_OK;
        }
        return E_NOINTERFACE;
    }
};

void WebAudioMixCallback(void *, Uint8 *stream, int lenBytes)
{
    float *out = (float *)stream;
    int numFrames = lenBytes / (int)(sizeof(float) * 2);
    std::memset(out, 0, (size_t)lenBytes);

    if (pthread_mutex_trylock(&g_mixerMutex) == 0) {
        for (WebBuffer *buf : g_buffers) {
            buf->MixInto(out, numFrames, g_actualRate);
        }
        pthread_mutex_unlock(&g_mixerMutex);
    }

    // Soft-clip mixed stereo output to [-1, 1]
    int totalSamples = numFrames * 2;
    for (int i = 0; i < totalSamples; ++i) {
        float x = out[i];
        if (x > 1.0f || x < -1.0f) {
            out[i] = tanhf(x);
        }
    }
}

class WebDevice : public IDirectSound8 {
    volatile LONG refs = 1;

public:
    bool Open()
    {
#ifdef __EMSCRIPTEN__
        if (!g_webAudioStarted) {
            g_webAudioStarted = true;
            MAIN_THREAD_ASYNC_EM_ASM({
                try {
                    if (window.__gtasaWebAudioNode) return;
                    var Ctor = window.AudioContext || window.webkitAudioContext;
                    if (!Ctor) return;
                    var ctx = new Ctor();
                    if (!Module.SDL2) Module.SDL2 = {};
                    Module.SDL2.audioContext = ctx;
                    var bufPtr = $0;
                    var frames = $1;
                    if (Module._WebAudio_SetSampleRate) {
                        Module._WebAudio_SetSampleRate(ctx.sampleRate | 0);
                    }
                    var isMob = !!(window.matchMedia && window.matchMedia('(pointer: coarse)').matches);
                    var procFrames = isMob ? frames : Math.min(2048, frames);
                    var node = ctx.createScriptProcessor(procFrames, 0, 2);
                    node.onaudioprocess = function(ev) {
                        if (!Module._WebAudio_PullSamples) return;
                        var out = ev.outputBuffer;
                        var ch0 = out.getChannelData(0);
                        var ch1 = out.getChannelData(1);
                        var n = ch0.length;
                        if (n > frames) n = frames;
                        Module._WebAudio_PullSamples(bufPtr, n);
                        var base = bufPtr >> 2;
                        for (var i = 0; i < n; i++) {
                            ch0[i] = HEAPF32[base + (i << 1)];
                            ch1[i] = HEAPF32[base + (i << 1) + 1];
                        }
                    };
                    node.connect(ctx.destination);
                    window.__gtasaWebAudioNode = node;
                    // While AudioContext is suspended (browser autoplay policy), onaudioprocess does not fire.
                    // Drive _WebAudio_PullSamples via a silent real-time timer so DirectSound play cursors
                    // and AEStreamingChannel / AESmoothFadeThread never stall waiting for playback progress.
                    var lastTick = performance.now();
                    setInterval(function() {
                        if (!Module._WebAudio_PullSamples) return;
                        if (ctx.state === 'running') {
                            lastTick = performance.now();
                            return;
                        }
                        var now = performance.now();
                        var dt = Math.min(0.1, Math.max(0.01, (now - lastTick) / 1000));
                        lastTick = now;
                        var n = Math.min(frames, Math.max(256, Math.round(dt * (ctx.sampleRate || 48000))));
                        Module._WebAudio_PullSamples(bufPtr, n);
                    }, 40);
                    var unlock = function() {
                        if (ctx.state === 'suspended') {
                            ctx.resume().catch(function(){});
                        }
                        if (ctx.state === 'running') {
                            window.removeEventListener('pointerdown', unlock, true);
                            window.removeEventListener('keydown', unlock, true);
                        }
                    };
                    window.addEventListener('pointerdown', unlock, true);
                    window.addEventListener('keydown', unlock, true);
                } catch (e) {
                    console.warn('[webaudio] init skipped:', e);
                }
            }, g_webMixBuf, kWebFrames);
            fprintf(stderr, "webaudio: main-thread WebAudio mixer initialized (%d frames)\n", kWebFrames);
        }
        return true;
#else
        if (g_audioDev == 0) {
            if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
                if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
                    fprintf(stderr, "webaudio: SDL_InitSubSystem(AUDIO) failed: %s\n", SDL_GetError());
                    return true;  // Still allow silent playback so game audio engine doesn't crash
                }
            }
            SDL_AudioSpec want{}, have{};
            want.freq = kOutputRate;
            want.format = AUDIO_F32SYS;
            want.channels = 2;
            want.samples = 1024;
            want.callback = WebAudioMixCallback;
            g_audioDev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
            if (g_audioDev != 0) {
                g_actualRate = have.freq > 0 ? have.freq : kOutputRate;
                SDL_PauseAudioDevice(g_audioDev, 0);
                fprintf(stderr, "webaudio: SDL2 WebAudio mixer active (%d Hz, %d ch, %d samples)\n",
                        g_actualRate, (int)have.channels, (int)have.samples);
            } else {
                fprintf(stderr, "webaudio: SDL_OpenAudioDevice failed: %s\n", SDL_GetError());
            }
        }
        return true;
#endif
    }

    ~WebDevice()
    {
#ifndef __EMSCRIPTEN__
        if (g_audioDev != 0) {
            SDL_CloseAudioDevice(g_audioDev);
            g_audioDev = 0;
        }
#endif
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **object) override
    {
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return __atomic_add_fetch(&refs, 1, __ATOMIC_ACQ_REL); }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG left = __atomic_sub_fetch(&refs, 1, __ATOMIC_ACQ_REL);
        if (left == 0)
            delete this;
        return left;
    }

    HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC desc, IDirectSoundBuffer **out, LPUNKNOWN) override
    {
        *out = NULL;
        WebBuffer *buf = new WebBuffer;
        HRESULT hr = buf->Create(desc);
        if (FAILED(hr)) {
            buf->Release();
            return hr;
        }
        *out = buf;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS caps) override
    {
        DWORD size = caps->dwSize;
        memset(caps, 0, sizeof(*caps));
        caps->dwSize = size;
        caps->dwMinSecondarySampleRate = 100;
        caps->dwMaxSecondarySampleRate = 200000;
        caps->dwPrimaryBuffers = 1;
        return DS_OK;
    }

    HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) override { return DS_OK; }
    HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD config) override
    {
        if (config)
            *config = 0x00000004u;  // DSSPEAKER_STEREO
        return DS_OK;
    }
};

}  // namespace

extern "C" HRESULT WINAPI EAXDirectSoundCreate8(GUID *, LPDIRECTSOUND8 *out, IUnknown *)
{
    WebDevice *dev = new WebDevice;
    dev->Open();
    *out = dev;
    return DS_OK;
}

extern "C" HRESULT WINAPI DirectSoundCreate8(const GUID *, LPDIRECTSOUND8 *out, LPUNKNOWN)
{
    WebDevice *dev = new WebDevice;
    dev->Open();
    *out = dev;
    return DS_OK;
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void WebAudio_SetSampleRate(int rate)
{
    if (rate >= 8000 && rate <= 192000) {
        g_actualRate = rate;
    }
}

extern "C" EMSCRIPTEN_KEEPALIVE void WebAudio_PullSamples(float *outStereo, int numFrames)
{
    if (!outStereo || numFrames <= 0) return;
    if (numFrames > kWebFrames) numFrames = kWebFrames;
    WebAudioMixCallback(nullptr, (Uint8 *)outStereo, numFrames * 2 * (int)sizeof(float));
}
#endif
