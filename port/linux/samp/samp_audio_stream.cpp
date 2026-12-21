// Background FFmpeg + OpenAL HTTP/MP3/OGG audio stream player for SA-MP PlayAudioStreamForPlayer.

#include "samp_audio_stream.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif defined(__APPLE__) || defined(__linux__)
#include <AL/al.h>
#include <AL/alc.h>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}
#define SAMP_AUDIO_STREAM_ENABLED 1
#endif

namespace {

struct AudioStreamState {
    std::mutex mu;
    std::thread worker;
    std::atomic<bool> stopReq{false};
    std::atomic<bool> running{false};
    std::string url;
    bool usePos = false;
    float pos[3] = {0, 0, 0};
    float distance = 50.0f;
    std::atomic<float> gain{0.65f};
};

AudioStreamState g_as;

#ifdef SAMP_AUDIO_STREAM_ENABLED
void StreamWorker(std::string url)
{
    AVFormatContext *fmt = nullptr;
    AVDictionary *opts = nullptr;
    av_dict_set(&opts, "reconnect", "1", 0);
    av_dict_set(&opts, "reconnect_streamed", "1", 0);
    av_dict_set(&opts, "reconnect_delay_max", "3", 0);
    av_dict_set(&opts, "rw_timeout", "5000000", 0);

    if (avformat_open_input(&fmt, url.c_str(), nullptr, &opts) != 0) {
        av_dict_free(&opts);
        g_as.running = false;
        return;
    }
    av_dict_free(&opts);

    if (avformat_find_stream_info(fmt, nullptr) < 0) {
        avformat_close_input(&fmt);
        g_as.running = false;
        return;
    }

    int streamIdx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (streamIdx < 0) {
        avformat_close_input(&fmt);
        g_as.running = false;
        return;
    }

    AVCodecParameters *par = fmt->streams[streamIdx]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(par->codec_id);
    if (!codec) {
        avformat_close_input(&fmt);
        g_as.running = false;
        return;
    }

    AVCodecContext *cc = avcodec_alloc_context3(codec);
    if (!cc || avcodec_parameters_to_context(cc, par) < 0 || avcodec_open2(cc, codec, nullptr) < 0) {
        if (cc) avcodec_free_context(&cc);
        avformat_close_input(&fmt);
        g_as.running = false;
        return;
    }

    SwrContext *swr = nullptr;
    AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;
    if (swr_alloc_set_opts2(&swr, &outLayout, AV_SAMPLE_FMT_S16, 44100,
                            &cc->ch_layout, cc->sample_fmt, cc->sample_rate, 0, nullptr) != 0 ||
        swr_init(swr) < 0) {
        if (swr) swr_free(&swr);
        avcodec_free_context(&cc);
        avformat_close_input(&fmt);
        g_as.running = false;
        return;
    }

    // Use the current OpenAL context if available
    ALCcontext *curCtx = alcGetCurrentContext();
    ALCdevice *ownDev = nullptr;
    ALCcontext *ownCtx = nullptr;
    if (!curCtx) {
        ownDev = alcOpenDevice(nullptr);
        if (ownDev) {
            ownCtx = alcCreateContext(ownDev, nullptr);
            if (ownCtx) alcMakeContextCurrent(ownCtx);
        }
    }

    ALuint source = 0;
    ALuint bufs[8] = {};
    alGenSources(1, &source);
    alGenBuffers(8, bufs);
    int freeBufIdx = 0;
    int queuedCount = 0;

    AVPacket *pkt = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    std::vector<int16_t> pcmOut;

    while (!g_as.stopReq.load()) {
        if (av_read_frame(fmt, pkt) < 0) break;
        if (pkt->stream_index != streamIdx) {
            av_packet_unref(pkt);
            continue;
        }
        if (avcodec_send_packet(cc, pkt) == 0) {
            while (!g_as.stopReq.load() && avcodec_receive_frame(cc, frame) == 0) {
                int outSamples = (int)av_rescale_rnd(
                    swr_get_delay(swr, cc->sample_rate) + frame->nb_samples, 44100, cc->sample_rate, AV_ROUND_UP);
                pcmOut.resize((size_t)outSamples * 2);
                uint8_t *outPtr[1] = {(uint8_t *)pcmOut.data()};
                int conv = swr_convert(swr, outPtr, outSamples, (const uint8_t **)frame->extended_data, frame->nb_samples);
                if (conv <= 0) continue;

                ALuint targetBuf = 0;
                if (queuedCount < 8) {
                    targetBuf = bufs[freeBufIdx++];
                    queuedCount++;
                } else {
                    for (;;) {
                        if (g_as.stopReq.load()) break;
                        ALint proc = 0;
                        alGetSourcei(source, AL_BUFFERS_PROCESSED, &proc);
                        if (proc > 0) {
                            alSourceUnqueueBuffers(source, 1, &targetBuf);
                            break;
                        }
                        alSourcef(source, AL_GAIN, g_as.gain.load());
                        std::this_thread::sleep_for(std::chrono::milliseconds(15));
                    }
                }
                if (g_as.stopReq.load() || targetBuf == 0) break;

                alBufferData(targetBuf, AL_FORMAT_STEREO16, pcmOut.data(), conv * 4, 44100);
                alSourceQueueBuffers(source, 1, &targetBuf);
                alSourcef(source, AL_GAIN, g_as.gain.load());

                ALint st = 0;
                alGetSourcei(source, AL_SOURCE_STATE, &st);
                if (st != AL_PLAYING) alSourcePlay(source);
            }
        }
        av_packet_unref(pkt);
    }

    alSourceStop(source);
    alDeleteSources(1, &source);
    alDeleteBuffers(8, bufs);
    if (ownCtx) {
        alcMakeContextCurrent(nullptr);
        alcDestroyContext(ownCtx);
    }
    if (ownDev) alcCloseDevice(ownDev);

    av_frame_free(&frame);
    av_packet_free(&pkt);
    swr_free(&swr);
    avcodec_free_context(&cc);
    avformat_close_input(&fmt);
    g_as.running = false;
}
#endif

}  // namespace

void SampAudioStream_Play(const char *url, float x, float y, float z, float distance, bool usePos)
{
    SampAudioStream_Stop();
    if (!url || !url[0]) return;
#if defined(__EMSCRIPTEN__)
    g_as.usePos = usePos;
    g_as.pos[0] = x; g_as.pos[1] = y; g_as.pos[2] = z;
    g_as.distance = distance > 1.0f ? distance : 50.0f;
    g_as.running = true;
    MAIN_THREAD_ASYNC_EM_ASM(
        {
            var u = UTF8ToString($0);
            try {
                if (window.__sampAudio) { window.__sampAudio.pause(); window.__sampAudio = null; }
                var a = new Audio(u);
                var mv = (typeof window.__sampAudioMasterVol === 'number') ? window.__sampAudioMasterVol : 0.65;
                a.volume = Math.max(0, Math.min(1, mv));
                a.play().catch(function(){});
                window.__sampAudio = a;
            } catch (e) {}
        },
        url);
#elif defined(SAMP_AUDIO_STREAM_ENABLED)
    std::lock_guard<std::mutex> lk(g_as.mu);
    g_as.url = url;
    g_as.usePos = usePos;
    g_as.pos[0] = x; g_as.pos[1] = y; g_as.pos[2] = z;
    g_as.distance = distance > 1.0f ? distance : 50.0f;
    g_as.gain = 0.65f;
    g_as.stopReq = false;
    g_as.running = true;
    g_as.worker = std::thread(StreamWorker, g_as.url);
#else
    (void)x; (void)y; (void)z; (void)distance; (void)usePos;
#endif
}

void SampAudioStream_Stop(void)
{
    g_as.stopReq = true;
#if defined(__EMSCRIPTEN__)
    MAIN_THREAD_ASYNC_EM_ASM({
        try {
            if (window.__sampAudio) { window.__sampAudio.pause(); window.__sampAudio = null; }
        } catch (e) {}
    });
#endif
    std::lock_guard<std::mutex> lk(g_as.mu);
    if (g_as.worker.joinable()) {
        g_as.worker.join();
    }
    g_as.running = false;
}

void SampAudioStream_UpdateListener(float px, float py, float pz)
{
    if (!g_as.running.load() || !g_as.usePos) return;
    float dx = px - g_as.pos[0];
    float dy = py - g_as.pos[1];
    float dz = pz - g_as.pos[2];
    float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    float norm = 1.0f - (dist / g_as.distance);
    if (norm < 0.0f) norm = 0.0f;
    if (norm > 1.0f) norm = 1.0f;
    g_as.gain = norm * 0.65f;
}

void SampAudioStream_Shutdown(void)
{
    SampAudioStream_Stop();
}
