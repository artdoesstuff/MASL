#include "masl_audio.hpp"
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

    ma_decoder_config dec_cfg = ma_decoder_config_init(ma_format_f32, 1, SAMPLE_RATE);
    ma_decoder decoder{};
    ma_result res = ma_decoder_init_file(file_path.c_str(), &dec_cfg, &decoder);
    if (res != MA_SUCCESS) {
        out_error = "Failed to decode audio file '" + file_path + "' (miniaudio error " +
                    std::to_string(int(res)) + ")";
        return false;
    }

    std::vector<float> mono_pcm;
    constexpr ma_uint64 CHUNK_FRAMES = 16384;
    std::vector<float> chunk(CHUNK_FRAMES);

    for (;;) {
        ma_uint64 frames_read = 0;
        res = ma_decoder_read_pcm_frames(&decoder, chunk.data(), CHUNK_FRAMES, &frames_read);
        if (frames_read > 0) {
            mono_pcm.insert(mono_pcm.end(),
                            chunk.data(),
                            chunk.data() + static_cast<size_t>(frames_read));
        }
        if (res != MA_SUCCESS || frames_read == 0) {
            break;
        }
    }
    ma_decoder_uninit(&decoder);

    out_track.file_path    = file_path;
    out_track.offset_sec   = offset_sec;
    out_track.fps          = (fps > 0.0f) ? fps : 60.0f;
    out_track.duration_sec = float(mono_pcm.size()) / float(SAMPLE_RATE);

    const float total_dur = std::max(timeline_duration_sec, 1.0f);
    const uint32_t frame_count = std::max<uint32_t>(
        1u, static_cast<uint32_t>(std::ceil(total_dur * out_track.fps)) + 1u);

    out_track.level_env.assign(frame_count, 0.0f);
    out_track.bass_env.assign(frame_count, 0.0f);

    if (mono_pcm.empty()) {
        return true;
    }

    // Cascaded 2-pole low-pass filter (~150 Hz) to isolate kick/sub-bass energy
    std::vector<float> bass_pcm(mono_pcm.size());
    const float dt    = 1.0f / float(SAMPLE_RATE);
    const float rc    = 1.0f / (2.0f * PI * 150.0f);
    const float alpha = dt / (rc + dt);
    float lp1 = 0.0f;
    float lp2 = 0.0f;
    for (size_t i = 0; i < mono_pcm.size(); ++i) {
        lp1 += alpha * (mono_pcm[i] - lp1);
        lp2 += alpha * (lp1 - lp2);
        bass_pcm[i] = lp2;
    }

    const float win_half_sec = std::max(0.5f / out_track.fps, 0.02f);
    float peak_level = 0.02f;
    float peak_bass  = 0.01f;

    for (uint32_t f = 0; f < frame_count; ++f) {
        const float center_t = (float(f) + 0.5f) / out_track.fps + offset_sec;
        const float t0 = center_t - win_half_sec;
        const float t1 = center_t + win_half_sec;

        if (t1 <= 0.0f || t0 >= out_track.duration_sec) {
            continue;
        }

        const int64_t raw_i0 = static_cast<int64_t>(std::floor(t0 * float(SAMPLE_RATE)));
        const int64_t raw_i1 = static_cast<int64_t>(std::ceil(t1 * float(SAMPLE_RATE)));
        const size_t  i0 = static_cast<size_t>(std::clamp<int64_t>(raw_i0, 0, int64_t(mono_pcm.size())));
        const size_t  i1 = static_cast<size_t>(std::clamp<int64_t>(raw_i1, 0, int64_t(mono_pcm.size())));
        if (i1 <= i0) {
            continue;
        }

        double sum_sq_lvl  = 0.0;
        double sum_sq_bass = 0.0;
        for (size_t i = i0; i < i1; ++i) {
            const double s = double(mono_pcm[i]);
            const double b = double(bass_pcm[i]);
            sum_sq_lvl  += s * s;
            sum_sq_bass += b * b;
        }
        const double inv_n = 1.0 / double(i1 - i0);
        const float rms_lvl  = static_cast<float>(std::sqrt(sum_sq_lvl * inv_n));
        const float rms_bass = static_cast<float>(std::sqrt(sum_sq_bass * inv_n));

        out_track.level_env[f] = rms_lvl;
        out_track.bass_env[f]  = rms_bass;
        peak_level = std::max(peak_level, rms_lvl);
        peak_bass  = std::max(peak_bass, rms_bass);
    }

    // Normalize to [0..1] and apply a gentle envelope follower for smooth motion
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
