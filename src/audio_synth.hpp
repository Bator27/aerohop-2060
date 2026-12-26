#pragma once

#include <cstdint>
#include <vector>

namespace aerohop {

inline constexpr int AUDIO_SAMPLE_RATE = 44100;

enum class SfxId {
    Jump = 0,
    DoubleJump,
    Land,
    HitCar,
    HitBillboard,
    CarBroken,
    ChestReward,
    StartRun,
    UiClick,
    ShopInstall,
    ShopDenied,
    EngineLoop,
    ThrusterHoldLoop,
    WheelTick,
    MusicLoop,
    DesertMusicLoop,
    NitroBoost,
    Count
};

struct PcmBuffer {
    int sample_rate = AUDIO_SAMPLE_RATE;
    std::vector<std::int16_t> samples;
};

PcmBuffer synth_sfx(SfxId id);
bool is_looping_sfx(SfxId id);

} // namespace aerohop
