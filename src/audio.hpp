#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <thread>
#include <unistd.h>
#include <vector>

#ifndef F_SETPIPE_SZ
#define F_SETPIPE_SZ 1031
#endif

enum Sfx : int { SFX_SHOT, SFX_HIT, SFX_HURT, SFX_BUY, SFX_SWING, SFX_COUNT };

constexpr int AUDIO_RATE = 22050;
constexpr int AUDIO_VOICES = 8;
constexpr int AUDIO_MUSIC_VOICE = AUDIO_VOICES - 1;
constexpr int AUDIO_CHUNK = 128;
constexpr float AUDIO_MUSIC_GAIN = 1.45f;

struct AudioClip {
    std::vector<int16_t> samples;
};

struct AudioVoice {
    const int16_t* samples = nullptr;
    int length = 0;
    int cursor = 0;
    bool loop = false;
    float gain = 1.0f;
};

struct Audio {
    AudioClip clips[SFX_COUNT];
    AudioClip music;
    AudioVoice voices[AUDIO_VOICES];
    std::mutex mutex;
    std::thread thread;
    FILE* out = nullptr;
    bool running = false;
};

inline bool loadWavPcm16(const char* path, AudioClip& clip) {
    FILE* file = std::fopen(path, "rb");
    if (!file) return false;
    char header[12];
    if (std::fread(header, 1, 12, file) != 12 || std::memcmp(header, "RIFF", 4) != 0 ||
        std::memcmp(header + 8, "WAVE", 4) != 0) {
        std::fclose(file);
        return false;
    }
    int16_t channels = 0, bits = 0;
    while (true) {
        char id[4];
        uint32_t size = 0;
        if (std::fread(id, 1, 4, file) != 4 || std::fread(&size, 4, 1, file) != 1) break;
        if (std::memcmp(id, "fmt ", 4) == 0) {
            uint16_t format = 0;
            int32_t rate = 0;
            std::fread(&format, 2, 1, file);
            std::fread(&channels, 2, 1, file);
            std::fread(&rate, 4, 1, file);
            std::fseek(file, 6, SEEK_CUR);
            std::fread(&bits, 2, 1, file);
            long skip = (long)size - 16;
            if (skip > 0) std::fseek(file, skip, SEEK_CUR);
            (void)format;
            (void)rate;
        } else if (std::memcmp(id, "data", 4) == 0) {
            if (bits != 16 || channels != 1) {
                std::fclose(file);
                return false;
            }
            int count = (int)(size / 2);
            clip.samples.resize((size_t)count);
            size_t got = std::fread(clip.samples.data(), 2, (size_t)count, file);
            clip.samples.resize(got);
            std::fclose(file);
            return got > 0;
        } else {
            std::fseek(file, (long)size, SEEK_CUR);
            if (size & 1) std::fseek(file, 1, SEEK_CUR);
        }
    }
    std::fclose(file);
    return false;
}

inline AudioClip makeTone(float freq, float ms, float volume, bool noise) {
    int n = std::max(1, (int)(AUDIO_RATE * ms / 1000.0f));
    AudioClip clip;
    clip.samples.resize((size_t)n);
    uint32_t rng = 1234567u + (uint32_t)(freq * 17);
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n;
        float env = (1.0f - t) * (1.0f - t);
        float wave = std::sin(6.2831853f * freq * (float)i / AUDIO_RATE);
        if (noise) {
            rng = rng * 1664525u + 1013904223u;
            wave = wave * 0.35f + ((rng & 0xFFFF) / 32767.5f - 1.0f) * 0.65f;
        }
        clip.samples[(size_t)i] = (int16_t)std::clamp(wave * env * volume * 32000.0f, -32000.0f, 32000.0f);
    }
    return clip;
}

inline void audioMixerLoop(Audio* audio) {
    int16_t chunk[AUDIO_CHUNK];
    using Clock = std::chrono::steady_clock;
    const auto chunkDur = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>((double)AUDIO_CHUNK / (double)AUDIO_RATE));
    auto next = Clock::now();
    while (audio->running) {
        std::memset(chunk, 0, sizeof chunk);
        {
            std::lock_guard<std::mutex> lock(audio->mutex);
            for (int s = 0; s < AUDIO_CHUNK; s++) {
                int mix = 0;
                for (AudioVoice& voice : audio->voices) {
                    if (!voice.samples || voice.length <= 0) continue;
                    if (voice.cursor >= voice.length) {
                        if (!voice.loop) continue;
                        voice.cursor = 0;
                    }
                    mix += (int)(voice.samples[voice.cursor++] * voice.gain);
                }
                chunk[s] = (int16_t)std::clamp(mix, -32000, 32000);
            }
        }
        FILE* out = audio->out;
        if (!out || !audio->running) break;
        if (std::fwrite(chunk, sizeof(int16_t), AUDIO_CHUNK, out) != AUDIO_CHUNK) {
            audio->running = false;
            break;
        }
        std::fflush(out);
        next += chunkDur;
        auto now = Clock::now();
        if (now < next) std::this_thread::sleep_until(next);
        else next = now;
    }
}

inline bool initAudio(Audio& audio) {
    std::signal(SIGPIPE, SIG_IGN);
    const char* sfxPath[SFX_COUNT] = {
        "assets/audio/shot.wav", "assets/audio/hit.wav", "assets/audio/hurt.wav",
        "assets/audio/buy.wav", "assets/audio/swing.wav",
    };
    if (!loadWavPcm16(sfxPath[SFX_SHOT], audio.clips[SFX_SHOT]))
        audio.clips[SFX_SHOT] = makeTone(190.0f, 70.0f, 0.55f, true);
    if (!loadWavPcm16(sfxPath[SFX_HIT], audio.clips[SFX_HIT]))
        audio.clips[SFX_HIT] = makeTone(520.0f, 45.0f, 0.45f, false);
    if (!loadWavPcm16(sfxPath[SFX_HURT], audio.clips[SFX_HURT]))
        audio.clips[SFX_HURT] = makeTone(110.0f, 160.0f, 0.7f, true);
    if (!loadWavPcm16(sfxPath[SFX_BUY], audio.clips[SFX_BUY]))
        audio.clips[SFX_BUY] = makeTone(660.0f, 90.0f, 0.4f, false);
    if (!loadWavPcm16(sfxPath[SFX_SWING], audio.clips[SFX_SWING]))
        audio.clips[SFX_SWING] = makeTone(280.0f, 90.0f, 0.4f, true);
    loadWavPcm16("assets/audio/vila.wav", audio.music);
    audio.out = popen(
        "pw-play --raw --rate 22050 --channels 1 --format s16 --latency=16ms "
        "--media-role Game --media-category Playback - 2>/dev/null || "
        "paplay --raw --rate=22050 --format=s16le --channels=1 "
        "--latency-msec=16 --process-time-msec=8 2>/dev/null || "
        "aplay -q -t raw -f S16_LE -r 22050 -c 1 --buffer-time=20000 --period-time=5000",
        "w");
    if (!audio.out) return false;
    setvbuf(audio.out, nullptr, _IONBF, 0);
    fcntl(fileno(audio.out), F_SETPIPE_SZ, 4096);
    audio.running = true;
    audio.thread = std::thread(audioMixerLoop, &audio);
    if (!audio.music.samples.empty()) {
        std::lock_guard<std::mutex> lock(audio.mutex);
        AudioVoice& music = audio.voices[AUDIO_MUSIC_VOICE];
        music.samples = audio.music.samples.data();
        music.length = (int)audio.music.samples.size();
        music.cursor = 0;
        music.loop = true;
        music.gain = AUDIO_MUSIC_GAIN;
    }
    return true;
}

inline void playSfx(Audio& audio, Sfx sfx) {
    if (!audio.running || sfx < 0 || sfx >= SFX_COUNT) return;
    std::lock_guard<std::mutex> lock(audio.mutex);
    for (int i = 0; i < AUDIO_MUSIC_VOICE; i++) {
        AudioVoice& voice = audio.voices[i];
        if (voice.samples && voice.cursor < voice.length) continue;
        voice.samples = audio.clips[sfx].samples.data();
        voice.length = (int)audio.clips[sfx].samples.size();
        voice.cursor = 0;
        voice.loop = false;
        voice.gain = 1.0f;
        return;
    }
    audio.voices[0].samples = audio.clips[sfx].samples.data();
    audio.voices[0].length = (int)audio.clips[sfx].samples.size();
    audio.voices[0].cursor = 0;
    audio.voices[0].loop = false;
    audio.voices[0].gain = 1.0f;
}

inline void shutdownAudio(Audio& audio) {
    audio.running = false;
    FILE* out = audio.out;
    audio.out = nullptr;
    if (out) pclose(out);
    if (audio.thread.joinable()) audio.thread.join();
}
