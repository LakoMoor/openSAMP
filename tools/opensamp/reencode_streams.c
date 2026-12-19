// Fast multi-threaded native Ogg Vorbis re-encoder for GTA:SA audio/streams/*
// Uses libvorbisfile + libvorbisenc + libogg directly (zero subprocess overhead).
// Compile: clang -O3 -pthread -I/opt/homebrew/include -L/opt/homebrew/lib -lvorbisfile -lvorbisenc -lvorbis -logg reencode_streams.c -o reencode_streams

#include <ogg/ogg.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <vorbis/codec.h>
#include <vorbis/vorbisenc.h>
#include <vorbis/vorbisfile.h>

static unsigned char g_key[16];
static void init_key(void) {
    const unsigned char tmp[16] = {
        0xea, 0x3b, 0xc6, 0xa2, 0x9e, 0xad, 0x12, 0xf4,
        0x40, 0xb9, 0xdd, 0x28, 0x91, 0xe5, 0xf1, 0xfe
    };
    for (int i = 0; i < 16; i++) g_key[i] = tmp[i] ^ (unsigned char)i;
}
static void xform(unsigned char *buf, size_t n, uint64_t voff) {
    for (size_t i = 0; i < n; i++) buf[i] ^= g_key[(voff + i) & 15];
}

typedef struct {
    const unsigned char *data;
    size_t size;
    size_t pos;
} MemReader;

static size_t mem_read(void *ptr, size_t size, size_t nmemb, void *ds) {
    MemReader *m = (MemReader *)ds;
    size_t req = size * nmemb;
    size_t avail = m->size - m->pos;
    if (req > avail) req = avail;
    if (req > 0) {
        memcpy(ptr, m->data + m->pos, req);
        m->pos += req;
    }
    return req / size;
}
static int mem_seek(void *ds, ogg_int64_t off, int whence) {
    MemReader *m = (MemReader *)ds;
    int64_t np = 0;
    if (whence == SEEK_SET) np = off;
    else if (whence == SEEK_CUR) np = (int64_t)m->pos + off;
    else if (whence == SEEK_END) np = (int64_t)m->size + off;
    if (np < 0 || (size_t)np > m->size) return -1;
    m->pos = (size_t)np;
    return 0;
}
static long mem_tell(void *ds) {
    return (long)((MemReader *)ds)->pos;
}

typedef struct {
    unsigned char *data;
    size_t size;
    size_t cap;
} ByteBuf;

static void bb_append(ByteBuf *b, const void *src, size_t n) {
    if (b->size + n > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 65536;
        while (nc < b->size + n) nc *= 2;
        b->data = (unsigned char *)realloc(b->data, nc);
        b->cap = nc;
    }
    memcpy(b->data + b->size, src, n);
    b->size += n;
}

static int reencode_ogg_mem(const unsigned char *in_data, size_t in_size,
                            int force_mono, float quality, ByteBuf *out) {
    MemReader mr = {in_data, in_size, 0};
    ov_callbacks cb = {mem_read, mem_seek, NULL, mem_tell};
    OggVorbis_File vf;
    if (ov_open_callbacks(&mr, &vf, NULL, 0, cb) != 0) return -1;

    vorbis_info *vi_in = ov_info(&vf, -1);
    if (!vi_in || vi_in->channels < 1 || vi_in->channels > 2 || vi_in->rate < 8000) {
        ov_clear(&vf);
        return -1;
    }
    int in_ch = vi_in->channels;
    int out_ch = (force_mono || in_ch == 1) ? 1 : 2;
    long rate = vi_in->rate;

    vorbis_info vi;
    vorbis_comment vc;
    vorbis_dsp_state vd;
    vorbis_block vb;
    ogg_stream_state os;

    vorbis_info_init(&vi);
    if (vorbis_encode_init_vbr(&vi, out_ch, rate, quality) != 0) {
        vorbis_info_clear(&vi);
        ov_clear(&vf);
        return -1;
    }
    vorbis_comment_init(&vc);
    vorbis_analysis_init(&vd, &vi);
    vorbis_block_init(&vd, &vb);
    ogg_stream_init(&os, 0x53413031);

    ogg_packet hdr, hdr_comm, hdr_code;
    vorbis_analysis_headerout(&vd, &vc, &hdr, &hdr_comm, &hdr_code);
    ogg_stream_packetin(&os, &hdr);
    ogg_stream_packetin(&os, &hdr_comm);
    ogg_stream_packetin(&os, &hdr_code);

    ogg_page og;
    ogg_packet op;
    while (ogg_stream_flush(&os, &og)) {
        bb_append(out, og.header, (size_t)og.header_len);
        bb_append(out, og.body, (size_t)og.body_len);
    }

    int bitstream = 0;
    float **pcm_in = NULL;
    for (;;) {
        long samples = ov_read_float(&vf, &pcm_in, 4096, &bitstream);
        if (samples <= 0) break;
        float **buf = vorbis_analysis_buffer(&vd, (int)samples);
        if (out_ch == 1 && in_ch == 2) {
            for (long i = 0; i < samples; i++)
                buf[0][i] = 0.5f * (pcm_in[0][i] + pcm_in[1][i]);
        } else {
            for (int c = 0; c < out_ch; c++)
                memcpy(buf[c], pcm_in[c], (size_t)samples * sizeof(float));
        }
        vorbis_analysis_wrote(&vd, (int)samples);
        while (vorbis_analysis_blockout(&vd, &vb) == 1) {
            vorbis_analysis(&vb, NULL);
            vorbis_bitrate_addblock(&vb);
            while (vorbis_bitrate_flushpacket(&vd, &op)) {
                ogg_stream_packetin(&os, &op);
                while (ogg_stream_pageout(&os, &og)) {
                    bb_append(out, og.header, (size_t)og.header_len);
                    bb_append(out, og.body, (size_t)og.body_len);
                }
            }
        }
    }
    vorbis_analysis_wrote(&vd, 0);
    while (vorbis_analysis_blockout(&vd, &vb) == 1) {
        vorbis_analysis(&vb, NULL);
        vorbis_bitrate_addblock(&vb);
        while (vorbis_bitrate_flushpacket(&vd, &op)) {
            ogg_stream_packetin(&os, &op);
            while (ogg_stream_pageout(&os, &og)) {
                bb_append(out, og.header, (size_t)og.header_len);
                bb_append(out, og.body, (size_t)og.body_len);
            }
        }
    }
    while (ogg_stream_flush(&os, &og)) {
        bb_append(out, og.header, (size_t)og.header_len);
        bb_append(out, og.body, (size_t)og.body_len);
    }

    ogg_stream_clear(&os);
    vorbis_block_clear(&vb);
    vorbis_dsp_clear(&vd);
    vorbis_comment_clear(&vc);
    vorbis_info_clear(&vi);
    ov_clear(&vf);
    return 0;
}

typedef struct {
    uint32_t track_id;
    uint32_t orig_off;
    uint32_t orig_bytes;
    unsigned char hdr[8068];
    unsigned char *new_body;
    size_t new_bytes;
} TrackJob;

typedef struct {
    const unsigned char *pack_data;
    size_t pack_size;
    TrackJob *jobs;
    size_t num_jobs;
    int force_mono;
    float quality;
    size_t next_idx;
    pthread_mutex_t mu;
} PackCtx;

static void *worker_fn(void *arg) {
    PackCtx *ctx = (PackCtx *)arg;
    for (;;) {
        pthread_mutex_lock(&ctx->mu);
        size_t idx = ctx->next_idx++;
        pthread_mutex_unlock(&ctx->mu);
        if (idx >= ctx->num_jobs) break;

        TrackJob *j = &ctx->jobs[idx];
        if ((size_t)j->orig_off + 8068 + j->orig_bytes > ctx->pack_size) continue;

        memcpy(j->hdr, ctx->pack_data + j->orig_off, 8068);
        xform(j->hdr, 8068, j->orig_off);

        unsigned char *body = (unsigned char *)malloc(j->orig_bytes);
        memcpy(body, ctx->pack_data + j->orig_off + 8068, j->orig_bytes);
        xform(body, j->orig_bytes, (uint64_t)j->orig_off + 8068);

        int16_t num_streams = 0;
        memcpy(&num_streams, j->hdr + 8064, 2);
        if (num_streams < 1 || num_streams > 8) num_streams = 1;

        ByteBuf combined = {NULL, 0, 0};
        size_t cur = 0;
        for (int s = 0; s < num_streams; s++) {
            uint32_t s_bytes = 0;
            memcpy(&s_bytes, j->hdr + 8000 + s * 8, 4);
            if (cur + s_bytes > j->orig_bytes) s_bytes = (uint32_t)(j->orig_bytes - cur);
            ByteBuf enc = {NULL, 0, 0};
            if (s_bytes > 64 && reencode_ogg_mem(body + cur, s_bytes, ctx->force_mono, ctx->quality, &enc) == 0 &&
                enc.size > 32 && enc.size < s_bytes) {
                uint32_t nb = (uint32_t)enc.size;
                memcpy(j->hdr + 8000 + s * 8, &nb, 4);
                bb_append(&combined, enc.data, enc.size);
            } else {
                bb_append(&combined, body + cur, s_bytes);
            }
            free(enc.data);
            cur += s_bytes;
        }
        free(body);
        j->new_body = combined.data;
        j->new_bytes = combined.size;
    }
    return NULL;
}

static int cmp_job_off(const void *a, const void *b) {
    uint32_t oa = ((const TrackJob *)a)->orig_off;
    uint32_t ob = ((const TrackJob *)b)->orig_off;
    return (oa > ob) - (oa < ob);
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <src_root> <dst_root> [quality=-0.1]\n", argv[0]);
        return 1;
    }
    const char *src_root = argv[1];
    const char *dst_root = argv[2];
    float quality = (argc >= 4) ? (float)atof(argv[3]) : -0.1f;
    init_key();

    char path[1024];
    snprintf(path, sizeof(path), "%s/audio/CONFIG/StrmPaks.dat", src_root);
    FILE *fp = fopen(path, "rb");
    if (!fp) { perror(path); return 1; }
    fseek(fp, 0, SEEK_END);
    size_t sp_sz = (size_t)ftell(fp);
    fseek(fp, 0, SEEK_SET);
    unsigned char *sp = (unsigned char *)malloc(sp_sz);
    fread(sp, 1, sp_sz, fp);
    fclose(fp);
    size_t num_packs = sp_sz / 16;

    snprintf(path, sizeof(path), "%s/audio/CONFIG/TrakLkup.dat", src_root);
    fp = fopen(path, "rb");
    if (!fp) { perror(path); return 1; }
    fseek(fp, 0, SEEK_END);
    size_t tl_sz = (size_t)ftell(fp);
    fseek(fp, 0, SEEK_SET);
    unsigned char *tl = (unsigned char *)malloc(tl_sz);
    fread(tl, 1, tl_sz, fp);
    fclose(fp);
    size_t num_tracks = tl_sz / 12;

    for (size_t p = 0; p < num_packs; p++) {
        char pname[16];
        memset(pname, 0, sizeof(pname));
        memcpy(pname, sp + p * 16, 9);
        if (!pname[0]) continue;

        snprintf(path, sizeof(path), "%s/audio/streams/%s", src_root, pname);
        fp = fopen(path, "rb");
        if (!fp) continue;
        fseek(fp, 0, SEEK_END);
        size_t pack_sz = (size_t)ftell(fp);
        fseek(fp, 0, SEEK_SET);
        unsigned char *pack_data = (unsigned char *)malloc(pack_sz);
        fread(pack_data, 1, pack_sz, fp);
        fclose(fp);

        size_t cnt = 0;
        for (size_t t = 0; t < num_tracks; t++)
            if (tl[t * 12] == (unsigned char)p) cnt++;

        TrackJob *jobs = (TrackJob *)calloc(cnt, sizeof(TrackJob));
        size_t k = 0;
        for (size_t t = 0; t < num_tracks; t++) {
            if (tl[t * 12] == (unsigned char)p) {
                jobs[k].track_id = (uint32_t)t;
                memcpy(&jobs[k].orig_off, tl + t * 12 + 4, 4);
                memcpy(&jobs[k].orig_bytes, tl + t * 12 + 8, 4);
                k++;
            }
        }
        qsort(jobs, cnt, sizeof(TrackJob), cmp_job_off);

        int force_mono = (!strcmp(pname, "CUTSCENE") || !strcmp(pname, "ADVERTS") ||
                          !strcmp(pname, "TK") || !strcmp(pname, "AA") || !strcmp(pname, "AMBIENCE"));
        PackCtx ctx;
        ctx.pack_data = pack_data;
        ctx.pack_size = pack_sz;
        ctx.jobs = jobs;
        ctx.num_jobs = cnt;
        ctx.force_mono = force_mono;
        ctx.quality = quality;
        ctx.next_idx = 0;
        pthread_mutex_init(&ctx.mu, NULL);

        pthread_t th[8];
        for (int i = 0; i < 8; i++) pthread_create(&th[i], NULL, worker_fn, &ctx);
        for (int i = 0; i < 8; i++) pthread_join(th[i], NULL);
        pthread_mutex_destroy(&ctx.mu);

        snprintf(path, sizeof(path), "%s/audio/streams/%s", dst_root, pname);
        FILE *out = fopen(path, "wb");
        uint32_t cur_off = 0;
        for (size_t i = 0; i < cnt; i++) {
            xform(jobs[i].hdr, 8068, cur_off);
            fwrite(jobs[i].hdr, 1, 8068, out);
            if (jobs[i].new_body && jobs[i].new_bytes > 0) {
                xform(jobs[i].new_body, jobs[i].new_bytes, (uint64_t)cur_off + 8068);
                fwrite(jobs[i].new_body, 1, jobs[i].new_bytes, out);
            }
            uint32_t nb = (uint32_t)jobs[i].new_bytes;
            memcpy(tl + jobs[i].track_id * 12 + 4, &cur_off, 4);
            memcpy(tl + jobs[i].track_id * 12 + 8, &nb, 4);
            cur_off += 8068 + nb;
            free(jobs[i].new_body);
        }
        fclose(out);
        printf("  [OGG ] %-16s: %6.1f MB -> %6.1f MB (%4.1f%%)\n",
               pname, (double)pack_sz / 1e6, (double)cur_off / 1e6,
               pack_sz ? (double)cur_off / (double)pack_sz * 100.0 : 0.0);
        fflush(stdout);
        free(jobs);
        free(pack_data);
    }

    snprintf(path, sizeof(path), "%s/audio/CONFIG/TrakLkup.dat", dst_root);
    fp = fopen(path, "wb");
    fwrite(tl, 1, tl_sz, fp);
    fclose(fp);
    free(tl);
    free(sp);
    return 0;
}
