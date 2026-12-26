#pragma once

#include "audio_synth.hpp"
#include "game.hpp"
#include "raylib.h"

#include <array>
#include <cstddef>

namespace aerohop {

class AudioSystem {
public:
    bool init(bool music_muted, bool sfx_muted);
    void shutdown();

    void set_audio_settings(bool music_muted, bool sfx_muted);
    bool is_music_muted() const { return music_muted_; }
    bool is_sfx_muted() const { return sfx_muted_; }

    void play(SfxId id, float volume = 1.0f, float pitch = 1.0f);
    void update_loops(const GameState& g);

private:
    bool load_sound(SfxId id);

    static constexpr std::size_t SFX_COUNT = static_cast<std::size_t>(SfxId::Count);
    static constexpr std::size_t ALIAS_COUNT = 2;

    bool ready_ = false;
    bool music_muted_ = false;
    bool sfx_muted_ = false;
    float last_music_vol_ = -1.0f;
    float last_engine_vol_ = -1.0f;
    float last_engine_pitch_ = -1.0f;
    float last_thruster_pitch_ = -1.0f;
    bool thruster_vol_set_ = false;
    std::array<bool, SFX_COUNT> loaded_{};
    std::array<Sound, SFX_COUNT> base_{};
    std::array<std::array<Sound, ALIAS_COUNT>, SFX_COUNT> aliases_{};
    std::array<std::size_t, SFX_COUNT> next_voice_{};
};

} // namespace aerohop
