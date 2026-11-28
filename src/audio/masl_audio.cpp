#include "masl_audio.hpp"
#include "masl_vorbis_backend.hpp"
#include "miniaudio.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace masl {

bool analyze_audio_file(const std::string& file_path,
                        float offset_sec,
                        float fps,
                        float timeline_duration_sec,
                        AudioTrackDef& out_track,
                        std::string& out_error) {
    constexpr ma_uint32 SAMPLE_RATE = 44100;
    constexpr float PI = 3.14159265358979323846f;

    ma_decoding_backend_vtable* custom_backends[] = { get_vorbis_backend_vtable() };
    ma_decoder_config dec_cfg = ma_decoder_config_init(ma_format_f32, 1, SAMPLE_RATE);
    dec_cfg.ppCustomBackendVTables = custom_backends;
    dec_cfg.customBackendCount     = 1;

    ma_decoder decoder{};
    ma_result res = ma_decoder_init_file(file_path.c_str(), &dec_cfg, &decoder);
    if (res != MA_SUCCESS) {
        out_error = "Failed to decode audio file '" + file_path +
                    "' (supported formats: MP3, WAV, FLAC, OGG; miniaudio error " +
                    std::to_string(int(res)) + ")";
        return false;
    }

    out_track.file_path  = file_path;
    out_track.offset_sec = offset_sec;
    out_track.fps        = (fps > 0.0f) ? fps : 60.0f;

    const float total_dur = std::max(timeline_duration_sec, 1.0f);
    const uint32_t frame_count = std::max<uint32_t>(
        1u, static_cast<uint32_t>(std::ceil(total_dur * out_track.fps)) + 1u);

    out_track.level_env.assign(frame_count, 0.0f);
    out_track.bass_env.assign(frame_count, 0.0f);

    std::vector<double>   sum_sq_lvl(frame_count, 0.0);
    std::vector<double>   sum_sq_bass(frame_count, 0.0);
    std::vector<uint32_t> bucket_counts(frame_count, 0u);

    // Streaming 2-pole low-pass filter (~150 Hz) + per-frame RMS accumulation
    const float dt    = 1.0f / float(SAMPLE_RATE);
    const float rc    = 1.0f / (2.0f * PI * 150.0f);
    const float alpha = dt / (rc + dt);
    const float win_half_sec = std::max(0.5f / out_track.fps, 0.02f);

    float lp1 = 0.0f;
    float lp2 = 0.0f;
    uint64_t total_samples = 0;

    constexpr ma_uint64 CHUNK_FRAMES = 16384;
    std::vector<float> chunk(CHUNK_FRAMES);

    for (;;) {
        ma_uint64 frames_read = 0;
        res = ma_decoder_read_pcm_frames(&decoder, chunk.data(), CHUNK_FRAMES, &frames_read);
        if (frames_read > 0) {
            for (ma_uint64 i = 0; i < frames_read; ++i) {
                const float s = chunk[size_t(i)];
                lp1 += alpha * (s - lp1);
                lp2 += alpha * (lp1 - lp2);
                const float b = lp2;

                const float t = float(total_samples + i) / float(SAMPLE_RATE);
                const float raw_f0 = (t - win_half_sec - offset_sec) * out_track.fps - 0.5f;
                const float raw_f1 = (t + win_half_sec - offset_sec) * out_track.fps - 0.5f;
                const int64_t f0 = std::max<int64_t>(0, static_cast<int64_t>(std::ceil(raw_f0)));
                const int64_t f1 = std::min<int64_t>(int64_t(frame_count) - 1,
                                                     static_cast<int64_t>(std::floor(raw_f1)));
                if (f0 <= f1) {
                    const double s2 = double(s) * double(s);
                    const double b2 = double(b) * double(b);
                    for (int64_t f = f0; f <= f1; ++f) {
                        const size_t idx = static_cast<size_t>(f);
                        sum_sq_lvl[idx]  += s2;
                        sum_sq_bass[idx] += b2;
                        ++bucket_counts[idx];
                    }
                }
            }
            total_samples += frames_read;
        }
        if (res != MA_SUCCESS || frames_read == 0) {
            break;
        }
    }
    ma_decoder_uninit(&decoder);

    out_track.duration_sec = float(total_samples) / float(SAMPLE_RATE);
    if (total_samples == 0) {
        return true;
    }

    float peak_level = 0.02f;
    float peak_bass  = 0.01f;
    for (uint32_t f = 0; f < frame_count; ++f) {
        if (bucket_counts[f] == 0) continue;
        const double inv_n   = 1.0 / double(bucket_counts[f]);
        const float rms_lvl  = static_cast<float>(std::sqrt(sum_sq_lvl[f]  * inv_n));
        const float rms_bass = static_cast<float>(std::sqrt(sum_sq_bass[f] * inv_n));
        out_track.level_env[f] = rms_lvl;
        out_track.bass_env[f]  = rms_bass;
        peak_level = std::max(peak_level, rms_lvl);
        peak_bass  = std::max(peak_bass, rms_bass);
    }

    float env_lvl  = 0.0f;
    float env_bass = 0.0f;
    for (uint32_t f = 0; f < frame_count; ++f) {
        const float norm_lvl  = std::clamp(out_track.level_env[f] / peak_level, 0.0f, 1.0f);
        const float norm_bass = std::clamp(out_track.bass_env[f]  / peak_bass,  0.0f, 1.0f);

        env_lvl  = (norm_lvl  > env_lvl)  ? (0.85f * norm_lvl  + 0.15f * env_lvl)
                                          : (0.35f * norm_lvl  + 0.65f * env_lvl);
        env_bass = (norm_bass > env_bass) ? (0.90f * norm_bass + 0.10f * env_bass)
                                          : (0.30f * norm_bass + 0.70f * env_bass);

        out_track.level_env[f] = std::clamp(env_lvl,  0.0f, 1.0f);
        out_track.bass_env[f]  = std::clamp(env_bass, 0.0f, 1.0f);
    }

    return true;
}

} // namespace masl
