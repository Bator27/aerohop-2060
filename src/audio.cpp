#include "audio.hpp"

#include <algorithm>

namespace aerohop {
namespace {

bool is_music_id(SfxId id) {
    return id == SfxId::MusicLoop || id == SfxId::DesertMusicLoop;
}

} // namespace

bool AudioSystem::load_sound(SfxId id) {
    const auto idx = static_cast<std::size_t>(id);
    if (idx >= SFX_COUNT) {
        return false;
    }
    if (loaded_[idx]) {
        return true;
    }

    PcmBuffer pcm = synth_sfx(id);
    if (pcm.samples.empty()) {
        return false;
    }

    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(pcm.samples.size());
    wave.sampleRate = static_cast<unsigned int>(pcm.sample_rate);
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = pcm.samples.data();

    // Do NOT call UnloadWave: pcm.samples owns the sample buffer, and LoadSoundFromWave copies it.
    base_[idx] = LoadSoundFromWave(wave);
    loaded_[idx] = true;

    if (!is_looping_sfx(id)) {
        for (std::size_t a = 0; a < ALIAS_COUNT; ++a) {
            aliases_[idx][a] = LoadSoundAlias(base_[idx]);
        }
    }
    next_voice_[idx] = 0;
    return true;
}

bool AudioSystem::init(bool music_muted, bool sfx_muted) {
    music_muted_ = music_muted;
    sfx_muted_ = sfx_muted;
    last_music_vol_ = -1.0f;
    last_engine_vol_ = -1.0f;
    last_engine_pitch_ = -1.0f;
    last_thruster_pitch_ = -1.0f;
    thruster_vol_set_ = false;
    loaded_.fill(false);
    InitAudioDevice();
    ready_ = IsAudioDeviceReady();
    if (!ready_) {
        return false;
    }

    for (std::size_t i = 0; i < SFX_COUNT; ++i) {
        const auto id = static_cast<SfxId>(i);
        // DesertMusicLoop is unused in City v1.0; lazy-load it on demand if ever played.
        if (id == SfxId::DesertMusicLoop) {
            continue;
        }
        load_sound(id);
    }

    SetMasterVolume(0.72f);
    return true;
}

void AudioSystem::shutdown() {
    if (!ready_) {
        return;
    }

    for (std::size_t i = 0; i < SFX_COUNT; ++i) {
        if (!loaded_[i]) {
            continue;
        }
        const auto id = static_cast<SfxId>(i);
        if (!is_looping_sfx(id)) {
            for (std::size_t a = 0; a < ALIAS_COUNT; ++a) {
                if (IsSoundPlaying(aliases_[i][a])) {
                    StopSound(aliases_[i][a]);
                }
                UnloadSoundAlias(aliases_[i][a]);
            }
        }
        if (IsSoundPlaying(base_[i])) {
            StopSound(base_[i]);
        }
        UnloadSound(base_[i]);
        loaded_[i] = false;
    }

    last_music_vol_ = -1.0f;
    last_engine_vol_ = -1.0f;
    last_engine_pitch_ = -1.0f;
    last_thruster_pitch_ = -1.0f;
    thruster_vol_set_ = false;
    CloseAudioDevice();
    ready_ = false;
}

void AudioSystem::set_audio_settings(bool music_muted, bool sfx_muted) {
    music_muted_ = music_muted;
    sfx_muted_ = sfx_muted;
    if (!ready_) {
        return;
    }

    SetMasterVolume(0.72f);
    if (music_muted_) {
        last_music_vol_ = -1.0f;
        const auto mus_idx = static_cast<std::size_t>(SfxId::MusicLoop);
        if (loaded_[mus_idx] && IsSoundPlaying(base_[mus_idx])) {
            StopSound(base_[mus_idx]);
        }
    }
    if (sfx_muted_) {
        last_engine_vol_ = -1.0f;
        last_engine_pitch_ = -1.0f;
        last_thruster_pitch_ = -1.0f;
        thruster_vol_set_ = false;
        const auto eng_idx = static_cast<std::size_t>(SfxId::EngineLoop);
        const auto thr_idx = static_cast<std::size_t>(SfxId::ThrusterHoldLoop);
        if (loaded_[eng_idx] && IsSoundPlaying(base_[eng_idx])) {
            StopSound(base_[eng_idx]);
        }
        if (loaded_[thr_idx] && IsSoundPlaying(base_[thr_idx])) {
            StopSound(base_[thr_idx]);
        }
    }
}

void AudioSystem::play(SfxId id, float volume, float pitch) {
    if (!ready_) {
        return;
    }
    if (is_music_id(id) ? music_muted_ : sfx_muted_) {
        return;
    }
    const auto idx = static_cast<std::size_t>(id);
    if (idx >= SFX_COUNT) {
        return;
    }
    if (!loaded_[idx] && !load_sound(id)) {
        return;
    }

    Sound* target = &base_[idx];
    if (!is_looping_sfx(id)) {
        const std::size_t total_voices = 1 + ALIAS_COUNT;
        const std::size_t slot = next_voice_[idx] % total_voices;
        next_voice_[idx] = (slot + 1) % total_voices;
        target = (slot == 0) ? &base_[idx] : &aliases_[idx][slot - 1];
    }

    SetSoundVolume(*target, std::clamp(volume, 0.0f, 1.0f));
    SetSoundPitch(*target, std::clamp(pitch, 0.25f, 3.0f));
    PlaySound(*target);
}

void AudioSystem::update_loops(const GameState& g) {
    if (!ready_) {
        return;
    }

    const auto eng_idx = static_cast<std::size_t>(SfxId::EngineLoop);
    const auto thr_idx = static_cast<std::size_t>(SfxId::ThrusterHoldLoop);

    if (loaded_[eng_idx]) {
        const bool want_engine = !sfx_muted_ && g.phase == GamePhase::Running;
        if (want_engine) {
            const float speed_t = std::clamp(
                (current_move_speed(g) - START_SPEED) / std::max(1.0f, MAX_SPEED - START_SPEED),
                0.0f, 1.0f
            );
            const float pitch = 0.82f + 0.70f * speed_t + (g.on_ground ? 0.0f : 0.06f);
            const float rollout_scale = g.rollout_timer > 0.0f ? 0.78f : 1.0f;
            const float volume = 0.22f * rollout_scale;
            if (std::abs(pitch - last_engine_pitch_) > 0.002f) {
                SetSoundPitch(base_[eng_idx], pitch);
                last_engine_pitch_ = pitch;
            }
            if (volume != last_engine_vol_) {
                SetSoundVolume(base_[eng_idx], volume);
                last_engine_vol_ = volume;
            }
            if (!IsSoundPlaying(base_[eng_idx])) {
                PlaySound(base_[eng_idx]);
            }
        } else if (IsSoundPlaying(base_[eng_idx])) {
            StopSound(base_[eng_idx]);
        }
    }

    if (loaded_[thr_idx]) {
        const bool want_thruster = !sfx_muted_ && g.phase == GamePhase::Running &&
                                   !g.on_ground && g.holding_jump && !g.double_jump_used;
        if (want_thruster) {
            const float pitch = 0.95f + 0.33f * std::clamp(g.jump_bar_ratio, 0.0f, 1.0f);
            if (std::abs(pitch - last_thruster_pitch_) > 0.002f) {
                SetSoundPitch(base_[thr_idx], pitch);
                last_thruster_pitch_ = pitch;
            }
            if (!thruster_vol_set_) {
                SetSoundVolume(base_[thr_idx], 0.14f);
                thruster_vol_set_ = true;
            }
            if (!IsSoundPlaying(base_[thr_idx])) {
                PlaySound(base_[thr_idx]);
            }
        } else if (IsSoundPlaying(base_[thr_idx])) {
            StopSound(base_[thr_idx]);
        }
    }

    const auto mus_idx = static_cast<std::size_t>(SfxId::MusicLoop);
    if (loaded_[mus_idx]) {
        if (!music_muted_) {
            float mus_vol = 0.20f;
            if (g.phase == GamePhase::Running) {
                mus_vol = 0.24f;
            } else if (g.phase == GamePhase::Broken) {
                mus_vol = 0.14f;
            }
            if (mus_vol != last_music_vol_) {
                SetSoundVolume(base_[mus_idx], mus_vol);
                last_music_vol_ = mus_vol;
            }
            if (!IsSoundPlaying(base_[mus_idx])) {
                PlaySound(base_[mus_idx]);
            }
        } else if (IsSoundPlaying(base_[mus_idx])) {
            StopSound(base_[mus_idx]);
        }
    }
}

} // namespace aerohop
