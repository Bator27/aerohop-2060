#include "audio_synth.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

namespace aerohop {
namespace {

constexpr float TWO_PI = 2.0f * std::numbers::pi_v<float>;
constexpr float SR = static_cast<float>(AUDIO_SAMPLE_RATE);

class NoiseRng {
public:
    explicit NoiseRng(std::uint32_t seed) : state_(seed ? seed : 0x20601234u) {}

    float next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        const float u = static_cast<float>(state_ & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFFu);
        return u * 2.0f - 1.0f;
    }

private:
    std::uint32_t state_;
};

float wrap_phase(float phase) {
    phase -= std::floor(phase);
    return phase;
}

float osc_sine(float phase) {
    return std::sin(TWO_PI * phase);
}

float osc_tri(float phase) {
    const float p = wrap_phase(phase);
    return p < 0.5f ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
}

inline float osc_tri_wrapped(float p) {
    return p < 0.5f ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
}

float osc_saw(float phase) {
    return 2.0f * wrap_phase(phase) - 1.0f;
}

inline float osc_saw_wrapped(float p) {
    return 2.0f * p - 1.0f;
}

struct OnePoleLpf {
    float z = 0.0f;

    float process_alpha(float x, float a) {
        z += a * (x - z);
        return z;
    }

    float process(float x, float cutoff_hz) {
        const float clamped = std::clamp(cutoff_hz, 20.0f, SR * 0.45f);
        const float a = 1.0f - std::exp(-TWO_PI * clamped / SR);
        return process_alpha(x, a);
    }
};

struct OnePoleHpf {
    float z = 0.0f;

    float process(float x, float cutoff_hz) {
        const float clamped = std::clamp(cutoff_hz, 20.0f, SR * 0.45f);
        const float a = 1.0f - std::exp(-TWO_PI * clamped / SR);
        z += a * (x - z);
        return x - z;
    }
};

struct TwoPoleLpf {
    OnePoleLpf s1{};
    OnePoleLpf s2{};

    float process(float x, float cutoff_hz) {
        const float clamped = std::clamp(cutoff_hz, 20.0f, SR * 0.45f);
        const float a = 1.0f - std::exp(-TWO_PI * clamped / SR);
        return s2.process_alpha(s1.process_alpha(x, a), a);
    }
};

void apply_slapback_delay(std::vector<float>& buf, float delay_sec, float feedback, float wet) {
    const auto delay_samples = static_cast<std::size_t>(std::max(1.0f, delay_sec * SR));
    if (delay_samples >= buf.size()) {
        return;
    }
    std::vector<float> line(delay_samples, 0.0f);
    std::size_t pos = 0;
    for (float& s : buf) {
        const float d = line[pos];
        line[pos] = s + d * feedback;
        s = s + d * wet;
        pos = (pos + 1) % delay_samples;
    }
}

PcmBuffer finalise_one_shot(std::vector<float>& buf, float target_peak, float drive = 1.0f) {
    const std::size_t fade_in = std::min<std::size_t>(buf.size() / 4, static_cast<std::size_t>(0.001f * SR));
    const std::size_t fade_out = std::min<std::size_t>(buf.size() / 4, static_cast<std::size_t>(0.006f * SR));
    for (std::size_t i = 0; i < fade_in; ++i) {
        const float w = static_cast<float>(i) / static_cast<float>(std::max<std::size_t>(1, fade_in));
        buf[i] *= w;
    }
    for (std::size_t i = 0; i < fade_out; ++i) {
        const float w = static_cast<float>(i) / static_cast<float>(std::max<std::size_t>(1, fade_out));
        buf[buf.size() - 1 - i] *= w;
    }

    float max_abs = 0.0f;
    for (float& s : buf) {
        s = std::tanh(s * drive);
        max_abs = std::max(max_abs, std::abs(s));
    }

    const float scale = max_abs > 1e-6f ? (std::clamp(target_peak, 0.1f, 0.96f) / max_abs) : 0.0f;
    PcmBuffer out{};
    out.sample_rate = AUDIO_SAMPLE_RATE;
    out.samples.resize(buf.size());
    for (std::size_t i = 0; i < buf.size(); ++i) {
        const float v = std::clamp(buf[i] * scale, -1.0f, 1.0f) * 32767.0f;
        out.samples[i] = static_cast<std::int16_t>(v + (v >= 0.0f ? 0.5f : -0.5f));
    }
    return out;
}

PcmBuffer finalise_loop(std::vector<float>& raw, std::size_t loop_len, std::size_t xf_len,
                        float target_peak, float drive = 1.0f) {
    const std::size_t clamped_xf = std::min(xf_len, raw.size() > loop_len ? (raw.size() - loop_len) : 0);

    // Equal-power crossfade tail into start in-place so wrap-around is seamless.
    for (std::size_t i = 0; i < clamped_xf; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(std::max<std::size_t>(1, clamped_xf));
        const float fade_in = std::sin(t * 0.5f * std::numbers::pi_v<float>);
        const float fade_out = std::cos(t * 0.5f * std::numbers::pi_v<float>);
        raw[i] = raw[i] * fade_in + raw[loop_len + i] * fade_out;
    }

    float max_abs = 0.0f;
    for (std::size_t i = 0; i < loop_len; ++i) {
        raw[i] = std::tanh(raw[i] * drive);
        max_abs = std::max(max_abs, std::abs(raw[i]));
    }

    const float scale = max_abs > 1e-6f ? (std::clamp(target_peak, 0.1f, 0.94f) / max_abs) : 0.0f;
    PcmBuffer out{};
    out.sample_rate = AUDIO_SAMPLE_RATE;
    out.samples.resize(loop_len);
    for (std::size_t i = 0; i < loop_len; ++i) {
        const float v = std::clamp(raw[i] * scale, -1.0f, 1.0f) * 32767.0f;
        out.samples[i] = static_cast<std::int16_t>(v + (v >= 0.0f ? 0.5f : -0.5f));
    }
    return out;
}

PcmBuffer synth_jump() {
    const std::size_t n = static_cast<std::size_t>(0.16f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x11001100u);
    TwoPoleLpf lp_lift{};
    TwoPoleLpf lp_air{};
    float p_sub = 0.0f;
    float p_lift = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);

        // Soft pneumatic low-mid "whoomp" (100 -> 52 Hz).
        const float f_sub = 100.0f * std::pow(52.0f / 100.0f, std::min(1.0f, u * 1.4f));
        p_sub += f_sub / SR;
        const float sub = osc_sine(p_sub) * std::exp(-t * 20.0f);

        // Smooth sine/triangle upward lift (130 -> 285 Hz).
        const float f_lift = 130.0f + 155.0f * (1.0f - std::pow(1.0f - u, 2.0f));
        p_lift += f_lift / SR;
        const float lift_env = std::min(1.0f, t / 0.004f) * std::exp(-t * 14.0f);
        const float lift = lp_lift.process(osc_sine(p_lift) * 0.72f + osc_tri(p_lift) * 0.28f, 820.0f) * lift_env;

        // Subtle soft low-mid air puff.
        const float air = lp_air.process(rng.next(), 850.0f) * std::exp(-t * 34.0f) * 0.26f;

        buf[i] = sub * 0.74f + lift * 0.62f + air;
    }
    return finalise_one_shot(buf, 0.78f, 1.08f);
}

PcmBuffer synth_double_jump() {
    const std::size_t n = static_cast<std::size_t>(0.24f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x22002200u);
    TwoPoleLpf lp_zap{};
    TwoPoleLpf lp_jet{};
    OnePoleHpf hp_jet{};
    float p_car = 0.0f;
    float p_mod = 0.0f;
    float p_sub = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);

        // Immediate sub-punch hitting at t = 0 ms (135 -> 48 Hz).
        const float f_sub = 135.0f * std::pow(48.0f / 135.0f, std::min(1.0f, u * 1.6f));
        p_sub += f_sub / SR;
        const float sub = osc_sine(p_sub) * std::exp(-t * 15.0f);

        // Instant 10 ms ignition snap (320 -> 540 Hz) then smooth warm descent (540 -> 210 Hz).
        float f_car = 320.0f;
        if (t < 0.010f) {
            f_car = 320.0f + (540.0f - 320.0f) * (t / 0.010f);
        } else {
            const float d = std::clamp((t - 0.010f) / (0.24f - 0.010f), 0.0f, 1.0f);
            f_car = 540.0f * std::pow(210.0f / 540.0f, d);
        }
        p_mod += (f_car * 1.5f) / SR;
        p_car += (f_car + osc_sine(p_mod) * 110.0f * std::exp(-t * 14.0f)) / SR;
        const float zap_cut = 1400.0f + (500.0f - 1400.0f) * u;
        const float zap = lp_zap.process(osc_sine(p_car) * 0.72f + osc_tri(p_car) * 0.28f, zap_cut) *
                          std::exp(-t * 9.5f);

        // Warm 2-pole band-limited thruster whoosh (300..1250 Hz, fast decay, no echo lag).
        const float jet_cut = 1250.0f * std::pow(420.0f / 1250.0f, u);
        const float jet = hp_jet.process(lp_jet.process(rng.next(), jet_cut), 300.0f) *
                          std::exp(-t * 9.0f);

        buf[i] = sub * 0.85f + zap * 0.62f + jet * 0.54f;
    }
    return finalise_one_shot(buf, 0.84f, 1.12f);
}

PcmBuffer synth_land() {
    const std::size_t n = static_cast<std::size_t>(0.10f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x33003300u);
    TwoPoleLpf lp_thud{};
    TwoPoleLpf lp_grit{};
    float p_sub = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);

        // Muted, rubbery suspension thud (95 -> 38 Hz).
        const float f = 95.0f * std::pow(38.0f / 95.0f, std::min(1.0f, u * 1.4f));
        p_sub += f / SR;
        const float thud = lp_thud.process(osc_sine(p_sub), 300.0f) * std::exp(-t * 32.0f);

        // Soft damped tyre grit.
        const float grit = lp_grit.process(rng.next(), 420.0f) * std::exp(-t * 48.0f) * 0.25f;

        buf[i] = thud * 0.90f + grit;
    }
    return finalise_one_shot(buf, 0.78f, 1.08f);
}

PcmBuffer synth_hit_car() {
    const std::size_t n = static_cast<std::size_t>(0.36f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x44004400u);
    NoiseRng rng_tex(0x44334433u);

    TwoPoleLpf lp_crunch{};
    OnePoleHpf hp_crunch{};
    OnePoleLpf lp_crumble{};
    TwoPoleLpf lp_scrape{};
    OnePoleHpf hp_scrape{};
    TwoPoleLpf lp_drag{};

    float p_sub = 0.0f;
    float p_drag = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;

        const float raw_n = rng.next();
        const float tex_n = rng_tex.next();

        // 1. Solid chassis impact boom (105 -> 28 Hz over 140 ms).
        const float f_sub = 105.0f * std::pow(28.0f / 105.0f, std::min(1.0f, t / 0.14f));
        p_sub += f_sub / SR;
        const float boom = osc_sine(p_sub) * std::exp(-t * 11.0f) * 0.86f;

        // 2. Heavy metal chassis crunch (derived from CarBroken, tighter single-hit + 28 ms rebound).
        float crunch_env = std::exp(-t * 13.5f);
        if (t >= 0.028f) {
            const float dt2 = t - 0.028f;
            crunch_env += 0.45f * std::min(1.0f, dt2 / 0.002f) * std::exp(-dt2 * 22.0f);
        }
        const float crumble = 0.40f + 0.60f * std::clamp(lp_crumble.process(std::abs(tex_n), 35.0f) * 2.2f, 0.0f, 1.0f);
        const float crunch_cut = 1850.0f * std::pow(260.0f / 1850.0f, std::min(1.0f, t / 0.22f));
        const float crunch = lp_crunch.process(hp_crunch.process(raw_n, 120.0f), crunch_cut) *
                             std::min(1.35f, crunch_env) * crumble * 1.05f;

        // 3. Brief metallic fender drag/scrape (20..260 ms, no comb filter or whining sine).
        float drag = 0.0f;
        if (t >= 0.020f && t < 0.280f) {
            const float st = t - 0.020f;
            const float su = std::clamp(st / 0.240f, 0.0f, 1.0f);
            const float drag_env = std::min(1.0f, st / 0.014f) * std::exp(-st * 12.0f);

            const float scrape_cut = 1350.0f * std::pow(360.0f / 1350.0f, su);
            const float scrape_n = lp_scrape.process(hp_scrape.process(tex_n, 260.0f), scrape_cut);

            const float f_drag = 155.0f * std::pow(78.0f / 155.0f, su);
            p_drag += f_drag / SR;
            const float drag_cut = 820.0f * std::pow(220.0f / 820.0f, su);
            const float drag_roar = lp_drag.process(osc_saw(p_drag) * 0.42f + raw_n * 0.58f, drag_cut);

            drag = (scrape_n * 0.72f + drag_roar * 0.48f) * drag_env;
        }

        buf[i] = boom + crunch + drag;
    }
    return finalise_one_shot(buf, 0.86f, 1.22f);
}

PcmBuffer synth_hit_billboard() {
    const std::size_t n = static_cast<std::size_t>(0.36f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x55005500u);
    NoiseRng rng_gran(0x55225522u);

    TwoPoleLpf lp_thwack{};
    OnePoleHpf hp_thwack{};
    TwoPoleLpf lp_spray{};
    OnePoleHpf hp_spray{};
    OnePoleLpf lp_gran{};
    TwoPoleLpf lp_cav{};

    float p_sub = 0.0f;
    float p_cav = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);

        // Lighter upper-bass thwack (180 -> 65 Hz).
        const float f_sub = 180.0f * std::pow(65.0f / 180.0f, std::min(1.0f, t / 0.065f));
        p_sub += f_sub / SR;
        const float thwack = osc_sine(p_sub) * std::exp(-t * 22.0f);

        // Crisp wooden / aluminium frame crack (0..70 ms).
        const float raw_n = rng.next();
        const float crack = lp_thwack.process(hp_thwack.process(raw_n, 400.0f), 2600.0f) *
                            std::exp(-t * 65.0f) * 1.05f;

        // Dense granular splinter / neon-glass spray (900 Hz .. 2700 -> 1050 Hz, zero tonal pings).
        const float gran_raw = std::pow(std::abs(rng_gran.next()), 1.5f);
        const float gran_env = 0.30f + 0.70f * std::clamp(lp_gran.process(gran_raw, 120.0f) * 3.0f, 0.0f, 1.0f);
        const float spray_cut = 2700.0f * std::pow(1050.0f / 2700.0f, u);
        const float spray_fade = std::min(1.0f, t / 0.005f) * std::exp(-t * 8.2f);
        const float spray = lp_spray.process(hp_spray.process(raw_n, 900.0f), spray_cut) *
                            gran_env * spray_fade * 1.25f;

        // Subtle hollow board cavity thud (195 -> 125 Hz + muffled 360 Hz noise).
        const float f_cav = 195.0f * std::pow(125.0f / 195.0f, std::min(1.0f, t / 0.11f));
        p_cav += f_cav / SR;
        const float cav = (osc_sine(p_cav) * 0.42f + lp_cav.process(raw_n, 360.0f) * 0.58f) *
                          std::exp(-t * 18.0f) * 0.45f;

        buf[i] = thwack * 0.62f + crack + spray + cav;
    }
    return finalise_one_shot(buf, 0.86f, 1.18f);
}

PcmBuffer synth_car_broken() {
    const std::size_t n = static_cast<std::size_t>(1.00f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x66006600u);
    NoiseRng rng_tex(0x66336633u);

    TwoPoleLpf lp_crunch{};
    OnePoleHpf hp_crunch{};
    OnePoleLpf lp_crumble{};
    TwoPoleLpf lp_skid{};
    OnePoleHpf hp_skid{};
    TwoPoleLpf lp_drag{};
    TwoPoleLpf lp_stall{};
    TwoPoleLpf lp_steam{};
    OnePoleHpf hp_steam{};

    float p_sub = 0.0f;
    float p_drag = 0.0f;
    float p_stall = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);

        const float raw_n = rng.next();
        const float tex_n = rng_tex.next();

        // Massive deep wreck sub boom (95 -> 22 Hz, decaying over ~350 ms).
        const float f_sub = 95.0f * std::pow(22.0f / 95.0f, std::min(1.0f, t / 0.28f));
        p_sub += f_sub / SR;
        const float boom = osc_sine(p_sub) * std::exp(-t * 5.6f);

        // Two-wave collapsing chassis crunch (0 ms + 48 ms secondary collapse).
        float crunch_env = std::exp(-t * 15.0f);
        if (t >= 0.048f) {
            const float dt2 = t - 0.048f;
            crunch_env += 0.90f * std::min(1.0f, dt2 / 0.003f) * std::exp(-dt2 * 11.0f);
        }
        const float crumble = 0.40f + 0.60f * std::clamp(lp_crumble.process(std::abs(tex_n), 35.0f) * 2.2f, 0.0f, 1.0f);
        const float crunch_cut = 2200.0f * std::pow(300.0f / 2200.0f, std::min(1.0f, t / 0.32f));
        const float crunch = lp_crunch.process(hp_crunch.process(raw_n, 120.0f), crunch_cut) *
                             std::min(1.4f, crunch_env) * crumble * 1.15f;

        // Asphalt metal skid / chassis grind (50..680 ms).
        float skid = 0.0f;
        if (t >= 0.050f && t < 0.72f) {
            const float st = t - 0.050f;
            const float su = std::clamp(st / 0.63f, 0.0f, 1.0f);
            const float skid_env = std::min(1.0f, st / 0.025f) * std::exp(-st * 4.2f);
            const float skid_cut = 1650.0f * std::pow(400.0f / 1650.0f, su);
            const float scrape_n = lp_skid.process(hp_skid.process(tex_n, 300.0f), skid_cut);

            const float f_drag = 140.0f * std::pow(62.0f / 140.0f, su);
            p_drag += f_drag / SR;
            const float drag_cut = 900.0f * std::pow(220.0f / 900.0f, su);
            const float drag_roar = lp_drag.process(osc_saw(p_drag) * 0.42f + raw_n * 0.58f, drag_cut);

            skid = (scrape_n * 0.78f + drag_roar * 0.48f) * skid_env;
        }

        // Engine stall / exhaust die-off (140..940 ms, warm EngineLoop-style choke down).
        float stall = 0.0f;
        if (t >= 0.140f) {
            const float et = t - 0.140f;
            const float eu = std::clamp(et / 0.80f, 0.0f, 1.0f);
            const float f_stall = 140.0f * std::pow(32.0f / 140.0f, eu);
            p_stall += f_stall / SR;
            const float stall_cut = 520.0f * std::pow(110.0f / 520.0f, eu);
            stall = lp_stall.process(osc_saw(p_stall) * 0.48f + osc_sine(p_stall * 0.5f) * 0.52f, stall_cut) *
                    std::min(1.0f, et / 0.025f) * std::exp(-et * 2.4f) * 0.58f;
        }

        // Gentle radiator / exhaust steam hiss (140..940 ms).
        float steam = 0.0f;
        if (t >= 0.140f) {
            const float et = t - 0.140f;
            const float eu = std::clamp(et / 0.80f, 0.0f, 1.0f);
            const float steam_cut = 1100.0f * std::pow(320.0f / 1100.0f, eu);
            steam = lp_steam.process(hp_steam.process(raw_n, 350.0f), steam_cut) *
                    std::min(1.0f, et / 0.04f) * std::exp(-et * 2.6f) * 0.36f;
        }

        (void)u;
        buf[i] = boom * 0.88f + crunch + skid + stall + steam;
    }
    return finalise_one_shot(buf, 0.88f, 1.24f);
}

PcmBuffer synth_chest_reward() {
    const std::size_t n = static_cast<std::size_t>(0.62f * SR);
    std::vector<float> buf(n, 0.0f);
    // Warm electric-piano arpeggio one octave lower: C4, E4, G4, B4, C5.
    constexpr float NOTES[5] = {261.63f, 329.63f, 392.00f, 493.88f, 523.25f};
    constexpr float STARTS[5] = {0.00f, 0.075f, 0.15f, 0.225f, 0.30f};

    float phase[5] = {};
    TwoPoleLpf lp{};

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        float sum = 0.0f;

        for (int k = 0; k < 5; ++k) {
            if (t < STARTS[k]) {
                continue;
            }
            const float lt = t - STARTS[k];
            phase[k] += NOTES[k] / SR;
            const float decay = (k == 4) ? 5.2f : 8.5f;
            const float env = std::min(1.0f, lt / 0.008f) * std::exp(-lt * decay);
            sum += (osc_sine(phase[k]) * 0.78f + osc_tri(phase[k]) * 0.22f) * env;
        }

        buf[i] = lp.process(sum * 0.62f, 1250.0f);
    }
    apply_slapback_delay(buf, 0.085f, 0.28f, 0.18f);
    return finalise_one_shot(buf, 0.80f, 1.05f);
}

PcmBuffer synth_start_run() {
    const std::size_t n = static_cast<std::size_t>(0.45f * SR);
    std::vector<float> buf(n, 0.0f);
    TwoPoleLpf lp_eng{};
    float p_eng = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);

        // Warm deep sports-car rev matching EngineLoop (60 -> 148 Hz, no starter whine or hiss).
        const float rev_curve = 1.0f - std::pow(1.0f - u, 1.85f);
        const float f_eng = 60.0f + 88.0f * rev_curve;
        p_eng += f_eng / SR;
        const float eng_raw = osc_saw(p_eng) * 0.50f + osc_saw(p_eng * 1.502f) * 0.22f +
                              osc_sine(p_eng * 0.5f) * 0.58f;
        const float eng_env = std::min(1.0f, t / 0.025f) * std::exp(-std::max(0.0f, u - 0.55f) * 3.8f);
        buf[i] = lp_eng.process(eng_raw, 340.0f + 340.0f * rev_curve) * eng_env;
    }
    return finalise_one_shot(buf, 0.80f, 1.12f);
}

PcmBuffer synth_ui_click() {
    const std::size_t n = static_cast<std::size_t>(0.06f * SR);
    std::vector<float> buf(n, 0.0f);
    TwoPoleLpf lp{};
    float phase = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);
        const float f = 330.0f + 130.0f * u;
        phase += f / SR;
        const float env = std::min(1.0f, t / 0.002f) * std::exp(-t * 58.0f);
        buf[i] = lp.process(osc_sine(phase), 1000.0f) * env;
    }
    return finalise_one_shot(buf, 0.72f, 1.00f);
}

PcmBuffer synth_shop_install() {
    const std::size_t n = static_cast<std::size_t>(0.48f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x88008800u);
    TwoPoleLpf lp_wrench{};
    TwoPoleLpf lp_chime{};
    float p_wrench = 0.0f;
    float p_a = 0.0f;
    float p_cs = 0.0f;
    float p_e = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;

        // Two soft muted pneumatic ratchet clicks.
        float wrench = 0.0f;
        const bool burst1 = t < 0.075f;
        const bool burst2 = t >= 0.105f && t < 0.180f;
        if (burst1 || burst2) {
            const float bt = burst1 ? t : (t - 0.105f);
            p_wrench += (burst1 ? 140.0f : 168.0f) / SR;
            const float env = std::min(1.0f, bt / 0.004f) * std::exp(-bt * 24.0f);
            wrench = lp_wrench.process(osc_tri(p_wrench) * 0.55f + rng.next() * 0.45f, 820.0f) *
                     env * 0.65f;
        }

        // Warm mellow confirmation chord (A3, C#4, E4).
        float chime = 0.0f;
        if (t >= 0.16f) {
            const float ct = t - 0.16f;
            p_a += 220.00f / SR;
            p_cs += 277.18f / SR;
            p_e += 329.63f / SR;
            const float env = std::min(1.0f, ct / 0.012f) * std::exp(-ct * 6.8f);
            const float chord = (osc_sine(p_a) * 0.48f + osc_sine(p_cs) * 0.40f + osc_sine(p_e) * 0.44f +
                                 osc_tri(p_e) * 0.16f);
            chime = lp_chime.process(chord, 1150.0f) * env * 0.80f;
        }

        buf[i] = wrench + chime;
    }
    return finalise_one_shot(buf, 0.80f, 1.05f);
}

PcmBuffer synth_shop_denied() {
    const std::size_t n = static_cast<std::size_t>(0.18f * SR);
    std::vector<float> buf(n, 0.0f);
    TwoPoleLpf lp{};
    float phase = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const bool second = t >= 0.085f;
        const float lt = second ? (t - 0.085f) : t;
        const float f = second ? 125.0f : 165.0f;
        phase += f / SR;
        const float env = std::min(1.0f, lt / 0.004f) * std::exp(-lt * 20.0f);
        const float sig = osc_sine(phase) * 0.72f + osc_tri(phase) * 0.28f;
        buf[i] = lp.process(sig, 420.0f) * env;
    }
    return finalise_one_shot(buf, 0.74f, 1.02f);
}

PcmBuffer synth_engine_loop() {
    // Integer cycles at 64 Hz over exactly 1.00s for smooth, click-free looping.
    const std::size_t loop_len = static_cast<std::size_t>(AUDIO_SAMPLE_RATE);
    const std::size_t xf_len = static_cast<std::size_t>(0.05f * SR);
    const std::size_t total = loop_len + xf_len;
    std::vector<float> raw(total, 0.0f);
    NoiseRng rng(0x99009900u);
    OnePoleLpf lp{};
    OnePoleLpf lp_rumble{};

    constexpr float BASE_HZ = 64.0f;
    float p_main = 0.0f;
    float p_fifth = 0.0f;
    float p_sub = 0.0f;
    float p_lfo = 0.0f;

    for (std::size_t i = 0; i < total; ++i) {
        p_lfo += 4.0f / SR;
        const float mod = 1.0f + 0.004f * osc_sine(p_lfo);
        const float f = BASE_HZ * mod;
        p_main += f / SR;
        p_fifth += (f * 1.5f) / SR;
        p_sub += (f * 0.5f) / SR;

        const float saw_pair = osc_saw(p_main) * 0.50f + osc_saw(p_fifth) * 0.22f;
        const float sub = osc_sine(p_sub) * 0.52f;
        const float rumble = lp_rumble.process(rng.next(), 145.0f) * 0.26f;

        const float cutoff = 290.0f + 45.0f * osc_sine(p_lfo);
        raw[i] = lp.process(saw_pair + sub, cutoff) + rumble;
    }
    return finalise_loop(raw, loop_len, xf_len, 0.80f, 1.30f);
}

PcmBuffer synth_thruster_hold_loop() {
    const std::size_t loop_len = static_cast<std::size_t>(0.60f * SR);
    const std::size_t xf_len = static_cast<std::size_t>(0.05f * SR);
    const std::size_t total = loop_len + xf_len;
    std::vector<float> raw(total, 0.0f);
    NoiseRng rng(0xAA00AA00u);
    TwoPoleLpf lp{};
    OnePoleHpf hp{};

    float p_hum = 0.0f;
    float p_fifth = 0.0f;
    float p_lfo = 0.0f;

    for (std::size_t i = 0; i < total; ++i) {
        p_lfo += (10.0f / 3.0f) / SR;
        p_hum += 110.0f / SR;
        p_fifth += 165.0f / SR;

        const float hum = (osc_sine(p_hum) * 0.54f + osc_tri(p_fifth) * 0.20f) *
                          (0.93f + 0.07f * osc_sine(p_lfo));
        const float whoosh = hp.process(lp.process(rng.next(), 620.0f), 200.0f) * 0.60f;

        raw[i] = hum + whoosh;
    }
    return finalise_loop(raw, loop_len, xf_len, 0.76f, 1.05f);
}

PcmBuffer synth_wheel_tick() {
    const std::size_t n = static_cast<std::size_t>(0.045f * SR); // 1984 samples (>= 1500).
    std::vector<float> buf(n, 0.0f);
    TwoPoleLpf lp{};
    float phase = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);
        const float f = 520.0f + 260.0f * u;
        phase += f / SR;
        const float env = std::min(1.0f, t / 0.0015f) * std::exp(-t * 95.0f);
        buf[i] = lp.process(osc_sine(phase) * 0.72f + osc_tri(phase) * 0.28f, 1500.0f) * env;
    }
    return finalise_one_shot(buf, 0.72f, 1.02f);
}

PcmBuffer synth_desert_music_loop() {
    // Saved for the future Desert biome.
    // Exact 8 bars at 112 BPM: 32 beats * 23625 samples/beat = 756,000 samples (17.142857 s).
    constexpr std::size_t SAMPLES_PER_BEAT = 23625;
    constexpr int TOTAL_BEATS = 32;
    const std::size_t loop_len = SAMPLES_PER_BEAT * static_cast<std::size_t>(TOTAL_BEATS);
    const std::size_t xf_len = static_cast<std::size_t>(0.10f * SR); // 4410 samples.
    const std::size_t total = loop_len + xf_len;
    constexpr float BEAT_SEC = static_cast<float>(SAMPLES_PER_BEAT) / SR;
    constexpr float EIGHTH_SEC = BEAT_SEC * 0.5f;

    struct BarChord {
        float bass;
        float pad[3];
        float arp[4];
    };
    // Am, F, C, G | Am, F, Dm, Em
    constexpr BarChord CHORDS[8] = {
        {55.00f, {220.00f, 261.63f, 329.63f}, {220.00f, 261.63f, 329.63f, 440.00f}},
        {43.65f, {174.61f, 220.00f, 261.63f}, {174.61f, 220.00f, 261.63f, 349.23f}},
        {65.41f, {261.63f, 329.63f, 392.00f}, {261.63f, 329.63f, 392.00f, 523.25f}},
        {49.00f, {196.00f, 246.94f, 293.66f}, {196.00f, 246.94f, 293.66f, 392.00f}},
        {55.00f, {220.00f, 261.63f, 329.63f}, {220.00f, 329.63f, 440.00f, 523.25f}},
        {43.65f, {174.61f, 220.00f, 261.63f}, {174.61f, 261.63f, 349.23f, 440.00f}},
        {73.42f, {220.00f, 293.66f, 349.23f}, {293.66f, 349.23f, 440.00f, 587.33f}},
        {41.20f, {196.00f, 246.94f, 329.63f}, {246.94f, 329.63f, 392.00f, 493.88f}}
    };

    std::vector<float> raw(total, 0.0f);
    const auto arp_delay_len = static_cast<std::size_t>(std::max(1.0f, EIGHTH_SEC * SR));
    std::vector<float> arp_delay(arp_delay_len, 0.0f);
    std::size_t arp_delay_pos = 0;
    NoiseRng rng(0x2060B0B0u);

    TwoPoleLpf lp_bass{};
    TwoPoleLpf lp_pad{};
    TwoPoleLpf lp_snare{};
    TwoPoleLpf lp_hat{};
    TwoPoleLpf lp_arp{};

    const float decay_bass_env = std::exp(-7.2f / SR);
    const float decay_bass_cut = std::exp(-11.0f / SR);
    const float decay_kick = std::exp(-12.5f / SR);
    const float decay_snare_body = std::exp(-24.0f / SR);
    const float decay_snare_tail = std::exp(-18.0f / SR);
    const float decay_hat = std::exp(-58.0f / SR);
    const float decay_arp = std::exp(-9.5f / SR);

    float p_bass = 0.0f;
    float p_pad[3] = {};
    float cs_pad[3] = {1.0f, 1.0f, 1.0f};
    float sn_pad[3] = {};
    float dc_pad[3] = {};
    float ds_pad[3] = {};
    float p_kick = 0.0f;
    float p_snare = 0.0f;
    float p_arp = 0.0f;

    float bass_env_d = 1.0f;
    float bass_cut_d = 1.0f;
    float kick_d = 1.0f;
    float snare_body_d = 1.0f;
    float snare_tail_d = 1.0f;
    float hat_d = 1.0f;
    float arp_d = 1.0f;

    int prev_bar = -1;
    int prev_kick_beat = -1;
    int prev_snare_beat = -1;
    int prev_eighth = -1;

    for (std::size_t i = 0; i < total; ++i) {
        const int global_beat = static_cast<int>(i / SAMPLES_PER_BEAT);
        const int beat_in_bar = global_beat & 3;
        const int bar = (global_beat >> 2) & 7;
        const float beat_t = static_cast<float>(i - static_cast<std::size_t>(global_beat) * SAMPLES_PER_BEAT) / SR;

        const float eighth_pos = (static_cast<float>(i) / static_cast<float>(SAMPLES_PER_BEAT)) * 2.0f;
        const int global_eighth = static_cast<int>(std::floor(eighth_pos));
        const int eighth_in_bar = global_eighth & 7;
        const float eighth_t = (eighth_pos - static_cast<float>(global_eighth)) * EIGHTH_SEC;

        const BarChord& ch = CHORDS[bar];
        if (bar != prev_bar) {
            prev_bar = bar;
            for (int k = 0; k < 3; ++k) {
                const float angle = TWO_PI * ch.pad[k] / SR;
                dc_pad[k] = std::cos(angle);
                ds_pad[k] = std::sin(angle);
                cs_pad[k] = std::cos(TWO_PI * p_pad[k]);
                sn_pad[k] = std::sin(TWO_PI * p_pad[k]);
            }
        }
        if (global_eighth != prev_eighth) {
            prev_eighth = global_eighth;
            bass_env_d = 1.0f;
            bass_cut_d = 1.0f;
            hat_d = 1.0f;
            arp_d = 1.0f;
        }

        // Gentle sidechain pump on kick beats (0 and 2).
        const bool is_kick_beat = (beat_in_bar == 0 || beat_in_bar == 2);
        const float sc = is_kick_beat ? (0.58f + 0.42f * std::min(1.0f, beat_t / 0.14f)) : 1.0f;

        // 1. Rolling 8th-note synthwave bass.
        const float f_bass = ch.bass * ((eighth_in_bar & 1) ? 2.0f : 1.0f);
        p_bass += f_bass / SR;
        if (p_bass >= 1.0f) p_bass -= 1.0f;
        const float bass_env = std::min(1.0f, eighth_t / 0.004f) * bass_env_d;
        const float bass_cut = 150.0f + 310.0f * bass_cut_d;
        const float bass = lp_bass.process(osc_saw_wrapped(p_bass) * 0.55f + osc_sine(p_bass) * 0.55f, bass_cut) *
                           bass_env * sc * 0.56f;
        bass_env_d *= decay_bass_env;
        bass_cut_d *= decay_bass_cut;

        // 2. Lush twilight pad chords (unit-circle phasors resynced per bar).
        float pad_sum = 0.0f;
        for (int k = 0; k < 3; ++k) {
            p_pad[k] += ch.pad[k] / SR;
            if (p_pad[k] >= 1.0f) p_pad[k] -= 1.0f;
            const float ncs = cs_pad[k] * dc_pad[k] - sn_pad[k] * ds_pad[k];
            const float nsn = sn_pad[k] * dc_pad[k] + cs_pad[k] * ds_pad[k];
            cs_pad[k] = ncs;
            sn_pad[k] = nsn;
            pad_sum += nsn * 0.72f + osc_tri_wrapped(p_pad[k]) * 0.28f;
        }
        const float pad = lp_pad.process(pad_sum * 0.34f, 780.0f) * sc * 0.44f;

        // 3. Soft muffled retro drums.
        float kick = 0.0f;
        if (is_kick_beat) {
            if (global_beat != prev_kick_beat) {
                prev_kick_beat = global_beat;
                p_kick = 0.0f;
                kick_d = 1.0f;
            }
            const float f_k = (beat_t < 0.085f) ? (108.0f * std::pow(42.0f / 108.0f, beat_t / 0.085f)) : 42.0f;
            p_kick += f_k / SR;
            if (p_kick >= 1.0f) p_kick -= 1.0f;
            kick = osc_sine(p_kick) * kick_d * 0.62f;
            kick_d *= decay_kick;
        }

        const float raw_n = rng.next();
        float snare = 0.0f;
        if (beat_in_bar == 1 || beat_in_bar == 3) {
            if (global_beat != prev_snare_beat) {
                prev_snare_beat = global_beat;
                p_snare = 0.0f;
                snare_body_d = 1.0f;
                snare_tail_d = 1.0f;
            }
            p_snare += 185.0f / SR;
            if (p_snare >= 1.0f) p_snare -= 1.0f;
            const float s_body = osc_sine(p_snare) * snare_body_d * 0.22f;
            const float s_tail = lp_snare.process(raw_n, 1050.0f) * snare_tail_d * 0.26f;
            snare = s_body + s_tail;
            snare_body_d *= decay_snare_body;
            snare_tail_d *= decay_snare_tail;
        }

        const float hat = lp_hat.process(raw_n, 1700.0f) * hat_d * 0.08f;
        hat_d *= decay_hat;

        // 4. Dreamy mid-register arpeggio motif with inline eighth-note feedback delay.
        const int arp_idx = (eighth_in_bar < 4) ? eighth_in_bar : (7 - eighth_in_bar);
        p_arp += ch.arp[arp_idx] / SR;
        if (p_arp >= 1.0f) p_arp -= 1.0f;
        const float arp_env = std::min(1.0f, eighth_t / 0.005f) * arp_d;
        const float arp_dry = lp_arp.process(osc_sine(p_arp) * 0.78f + osc_tri_wrapped(p_arp) * 0.22f, 1300.0f) *
                              arp_env * 0.28f;
        arp_d *= decay_arp;
        const float arp_dly = arp_delay[arp_delay_pos];
        arp_delay[arp_delay_pos] = arp_dry + arp_dly * 0.28f;
        if (++arp_delay_pos == arp_delay_len) arp_delay_pos = 0;

        raw[i] = bass + pad + kick + snare + hat + arp_dry + arp_dly * 0.20f;
    }

    return finalise_loop(raw, loop_len, xf_len, 0.78f, 1.08f);
}

PcmBuffer synth_city_music_loop() {
    // Neon Miami / Outrun City theme.
    // Exact 8 bars at 120 BPM: 32 beats * 22050 samples/beat = 705,600 samples (16.000 s).
    constexpr std::size_t SAMPLES_PER_BEAT = 22050;
    constexpr int TOTAL_BEATS = 32;
    const std::size_t loop_len = SAMPLES_PER_BEAT * static_cast<std::size_t>(TOTAL_BEATS);
    const std::size_t xf_len = static_cast<std::size_t>(0.10f * SR); // 4410 samples.
    const std::size_t total = loop_len + xf_len;
    constexpr float BEAT_SEC = static_cast<float>(SAMPLES_PER_BEAT) / SR;       // 0.500 s
    constexpr float SIXTEENTH_SEC = BEAT_SEC * 0.25f;                          // 0.125 s

    struct BarChord {
        float bass;
        float pad[4];
    };
    // Uplifting Miami progression: Fmaj7 -> G6 -> Em7 -> Am7 | Fmaj7 -> G6 -> Am7 -> G6
    constexpr BarChord CHORDS[8] = {
        {43.65f, {174.61f, 220.00f, 261.63f, 329.63f}}, // Fmaj7
        {49.00f, {196.00f, 246.94f, 293.66f, 329.63f}}, // G6
        {41.20f, {164.81f, 196.00f, 246.94f, 293.66f}}, // Em7
        {55.00f, {220.00f, 261.63f, 329.63f, 392.00f}}, // Am7
        {43.65f, {174.61f, 220.00f, 261.63f, 329.63f}}, // Fmaj7
        {49.00f, {196.00f, 246.94f, 293.66f, 329.63f}}, // G6
        {55.00f, {220.00f, 261.63f, 329.63f, 392.00f}}, // Am7
        {49.00f, {196.00f, 246.94f, 293.66f, 392.00f}}  // G6
    };

    // Groovy octave pattern over 16 sixteenths per bar (1 = octave jump).
    constexpr int BASS_OCT[16] = {
        0, 0, 1, 0,  0, 1, 0, 1,  0, 0, 1, 0,  1, 0, 1, 0
    };

    // Catchy Sunset Miami lead hook in 8th-note steps (0.0 = hold/rest).
    constexpr float LEAD_HZ[64] = {
        // Bar 0 (Fmaj7)
        523.25f, 0.0f, 440.00f, 523.25f, 659.25f, 0.0f, 523.25f, 440.00f,
        // Bar 1 (G6)
        587.33f, 0.0f, 493.88f, 587.33f, 659.25f, 0.0f, 587.33f, 493.88f,
        // Bar 2 (Em7)
        493.88f, 0.0f, 392.00f, 493.88f, 587.33f, 0.0f, 493.88f, 392.00f,
        // Bar 3 (Am7)
        523.25f, 0.0f, 440.00f, 392.00f, 440.00f, 0.0f, 0.0f,    392.00f,
        // Bar 4 (Fmaj7)
        659.25f, 0.0f, 523.25f, 659.25f, 783.99f, 0.0f, 659.25f, 523.25f,
        // Bar 5 (G6)
        659.25f, 0.0f, 587.33f, 493.88f, 587.33f, 0.0f, 659.25f, 587.33f,
        // Bar 6 (Am7)
        523.25f, 0.0f, 440.00f, 523.25f, 659.25f, 0.0f, 523.25f, 440.00f,
        // Bar 7 (G6 turnaround)
        493.88f, 0.0f, 392.00f, 493.88f, 587.33f, 0.0f, 493.88f, 392.00f
    };

    std::vector<float> raw(total, 0.0f);
    constexpr std::size_t SAMPLES_PER_EIGHTH = SAMPLES_PER_BEAT / 2; // Exact 11025 samples.
    std::vector<float> lead_delay(SAMPLES_PER_EIGHTH, 0.0f);
    std::size_t lead_delay_pos = 0;
    NoiseRng rng(0x3050FA11u);

    TwoPoleLpf lp_bass{};
    TwoPoleLpf lp_pad{};
    TwoPoleLpf lp_snare{};
    TwoPoleLpf lp_hat{};
    TwoPoleLpf lp_lead{};

    const float decay_bass_env = std::exp(-14.0f / SR);
    const float decay_bass_cut = std::exp(-18.0f / SR);
    const float decay_kick = std::exp(-13.0f / SR);
    const float decay_snare_body = std::exp(-26.0f / SR);
    const float decay_snare_gate = std::exp(-14.0f / SR);
    const float decay_hat = std::exp(-52.0f / SR);
    const float decay_lead = std::exp(-4.4f / SR);
    const float decay_lead_rel = std::exp(-45.0f / SR);

    float p_bass = 0.0f;
    float p_pad_a[4] = {};
    float p_pad_b[4] = {};
    float cs_a[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float sn_a[4] = {};
    float dc_a[4] = {};
    float ds_a[4] = {};
    float cs_b[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float sn_b[4] = {};
    float dc_b[4] = {};
    float ds_b[4] = {};
    float p_kick = 0.0f;
    float p_snare = 0.0f;
    struct LeadVoice {
        float hz = 523.25f;
        float phase = 0.0f;
        float age = 0.0f;
        float rel_age = 0.0f;
        float env_d = 1.0f;
        float rel_d = 1.0f;
        bool released = false;
        bool active = false;
    };
    LeadVoice lead_voices[2] = {};
    int active_lead = 0;
    float p_vib = 0.0f;

    float bass_env_d = 1.0f;
    float bass_cut_d = 1.0f;
    float kick_d = 1.0f;
    float snare_body_d = 1.0f;
    float snare_gate_d = 1.0f;
    float hat_d = 1.0f;

    int prev_bar = -1;
    int prev_kick_beat = -1;
    int prev_snare_beat = -1;
    int prev_eighth = -1;
    int prev_sixteenth = -1;

    for (std::size_t i = 0; i < total; ++i) {
        const int global_beat = static_cast<int>(i / SAMPLES_PER_BEAT);
        const int beat_in_bar = global_beat & 3;
        const int bar = (global_beat >> 2) & 7;
        const float beat_t = static_cast<float>(i - static_cast<std::size_t>(global_beat) * SAMPLES_PER_BEAT) / SR;

        const int global_eighth = static_cast<int>(i / SAMPLES_PER_EIGHTH);

        const float sixteenth_pos = (static_cast<float>(i) / static_cast<float>(SAMPLES_PER_BEAT)) * 4.0f;
        const int global_sixteenth = static_cast<int>(std::floor(sixteenth_pos));
        const int sixteenth_in_bar = global_sixteenth & 15;
        const float sixteenth_t = (sixteenth_pos - static_cast<float>(global_sixteenth)) * SIXTEENTH_SEC;

        const BarChord& ch = CHORDS[bar];
        if (bar != prev_bar) {
            prev_bar = bar;
            for (int k = 0; k < 4; ++k) {
                const float angle_a = TWO_PI * (ch.pad[k] * 0.9965f) / SR;
                const float angle_b = TWO_PI * (ch.pad[k] * 1.0035f) / SR;
                dc_a[k] = std::cos(angle_a);
                ds_a[k] = std::sin(angle_a);
                dc_b[k] = std::cos(angle_b);
                ds_b[k] = std::sin(angle_b);
                cs_a[k] = std::cos(TWO_PI * p_pad_a[k]);
                sn_a[k] = std::sin(TWO_PI * p_pad_a[k]);
                cs_b[k] = std::cos(TWO_PI * p_pad_b[k]);
                sn_b[k] = std::sin(TWO_PI * p_pad_b[k]);
            }
        }
        if (global_sixteenth != prev_sixteenth) {
            prev_sixteenth = global_sixteenth;
            bass_env_d = 1.0f;
            bass_cut_d = 1.0f;
        }

        // Classic 4-on-the-floor sidechain pump on every beat (smooth 4 ms onset, zero click).
        const float sc = (beat_t < 0.004f)
                             ? (1.0f - 0.44f * (beat_t / 0.004f))
                             : (0.56f + 0.44f * std::min(1.0f, (beat_t - 0.004f) / 0.16f));

        // 1. Driving 16th-note Outrun bass with syncopated octave jumps (env inside LPF for zero clicks).
        const float f_bass = ch.bass * (BASS_OCT[sixteenth_in_bar] ? 2.0f : 1.0f);
        p_bass += f_bass / SR;
        if (p_bass >= 1.0f) p_bass -= 1.0f;
        const float bass_env = std::min(1.0f, sixteenth_t / 0.003f) * bass_env_d;
        const float bass_cut = 170.0f + 350.0f * bass_cut_d;
        const float bass = lp_bass.process((osc_saw_wrapped(p_bass) * 0.58f + osc_sine(p_bass) * 0.52f) * bass_env,
                                           bass_cut) * sc * 0.58f;
        bass_env_d *= decay_bass_env;
        bass_cut_d *= decay_bass_cut;

        // 2. Lush detuned analog sunset poly-pads (±0.35% chorus detune, unit-circle phasors synced per bar).
        float pad_sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
            p_pad_a[k] += (ch.pad[k] * 0.9965f) / SR;
            if (p_pad_a[k] >= 1.0f) p_pad_a[k] -= 1.0f;
            p_pad_b[k] += (ch.pad[k] * 1.0035f) / SR;
            if (p_pad_b[k] >= 1.0f) p_pad_b[k] -= 1.0f;
            const float ncs_a = cs_a[k] * dc_a[k] - sn_a[k] * ds_a[k];
            const float nsn_a = sn_a[k] * dc_a[k] + cs_a[k] * ds_a[k];
            cs_a[k] = ncs_a;
            sn_a[k] = nsn_a;
            const float ncs_b = cs_b[k] * dc_b[k] - sn_b[k] * ds_b[k];
            const float nsn_b = sn_b[k] * dc_b[k] + cs_b[k] * ds_b[k];
            cs_b[k] = ncs_b;
            sn_b[k] = nsn_b;
            pad_sum += (nsn_a + nsn_b) * 0.36f +
                       (osc_tri_wrapped(p_pad_a[k]) + osc_tri_wrapped(p_pad_b[k])) * 0.14f;
        }
        const float pad = lp_pad.process(pad_sum * 0.28f, 950.0f) * sc * 0.40f;

        // 3. Four-on-the-floor 80s Club/Outrun drums.
        if (global_beat != prev_kick_beat) {
            prev_kick_beat = global_beat;
            p_kick = 0.0f;
            kick_d = 1.0f;
        }
        const float f_k = (beat_t < 0.080f) ? (112.0f * std::pow(42.0f / 112.0f, beat_t / 0.080f)) : 42.0f;
        p_kick += f_k / SR;
        if (p_kick >= 1.0f) p_kick -= 1.0f;
        const float kick = osc_sine(p_kick) * kick_d * 0.64f;
        kick_d *= decay_kick;

        const float raw_n = rng.next();
        float snare = 0.0f;
        if (beat_in_bar == 1 || beat_in_bar == 3) {
            if (global_beat != prev_snare_beat) {
                prev_snare_beat = global_beat;
                p_snare = 0.0f;
                snare_body_d = 1.0f;
                snare_gate_d = 1.0f;
            }
            p_snare += 195.0f / SR;
            if (p_snare >= 1.0f) p_snare -= 1.0f;
            const float s_body = osc_sine(p_snare) * snare_body_d * 0.22f;
            const float s_gate = (beat_t < 0.16f) ? snare_gate_d : 0.0f;
            const float s_noise = lp_snare.process(raw_n, 1250.0f) * s_gate * 0.28f;
            snare = s_body + s_noise;
            snare_body_d *= decay_snare_body;
            snare_gate_d *= decay_snare_gate;
        }

        // 4. Catchy Sunset Miami synth lead hook (2-voice alternating release for click-free transitions).
        if (global_eighth != prev_eighth) {
            prev_eighth = global_eighth;
            hat_d = 1.0f;
            const float note_hz = LEAD_HZ[global_eighth & 63];
            if (note_hz > 0.0f) {
                if (lead_voices[active_lead].active && !lead_voices[active_lead].released) {
                    lead_voices[active_lead].released = true;
                    lead_voices[active_lead].rel_age = 0.0f;
                    lead_voices[active_lead].rel_d = 1.0f;
                }
                active_lead = 1 - active_lead;
                LeadVoice& nv = lead_voices[active_lead];
                nv.hz = note_hz;
                nv.phase = 0.0f;
                nv.age = 0.0f;
                nv.rel_age = 0.0f;
                nv.env_d = 1.0f;
                nv.rel_d = 1.0f;
                nv.released = false;
                nv.active = true;
            }
        }

        // Subtle off-beat '&' soft hat sparkle.
        const float hat = (global_eighth & 1)
                              ? (lp_hat.process(raw_n, 1950.0f) * hat_d * 0.085f)
                              : 0.0f;
        hat_d *= decay_hat;

        p_vib += 5.2f / SR;
        if (p_vib >= 1.0f) p_vib -= 1.0f;
        float lead_sum = 0.0f;
        for (int v = 0; v < 2; ++v) {
            LeadVoice& lv = lead_voices[v];
            if (!lv.active) {
                continue;
            }
            lv.age += 1.0f / SR;
            const float vib = 1.0f + 0.0035f * osc_sine(p_vib) * std::min(1.0f, lv.age / 0.18f);
            lv.phase += (lv.hz * vib) / SR;
            if (lv.phase >= 1.0f) lv.phase -= 1.0f;
            float env = std::min(1.0f, lv.age / 0.008f) * lv.env_d;
            lv.env_d *= decay_lead;
            if (lv.released) {
                lv.rel_age += 1.0f / SR;
                env *= lv.rel_d;
                lv.rel_d *= decay_lead_rel;
                if (lv.rel_age > 0.18f) {
                    lv.active = false;
                }
            }
            const float p2 = lv.phase * 2.0f;
            lead_sum += (osc_sine(lv.phase) * 0.62f + osc_saw_wrapped(lv.phase) * 0.24f +
                         osc_tri_wrapped(p2 >= 1.0f ? p2 - 1.0f : p2) * 0.14f) * env;
        }
        const float lead_dry = lp_lead.process(lead_sum, 1550.0f) * 0.30f;
        const float lead_dly = lead_delay[lead_delay_pos];
        lead_delay[lead_delay_pos] = lead_dry + lead_dly * 0.30f;
        if (++lead_delay_pos == SAMPLES_PER_EIGHTH) lead_delay_pos = 0;

        raw[i] = bass + pad + kick + snare + hat + lead_dry + lead_dly * 0.22f;
    }

    return finalise_loop(raw, loop_len, xf_len, 0.78f, 1.08f);
}

PcmBuffer synth_nitro_boost() {
    const std::size_t n = static_cast<std::size_t>(0.42f * SR);
    std::vector<float> buf(n, 0.0f);
    NoiseRng rng(0x71717171u);
    TwoPoleLpf lp_jet{};
    OnePoleHpf hp_jet{};
    TwoPoleLpf lp_turb{};

    float p_sub = 0.0f;
    float p_turb = 0.0f;

    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / SR;
        const float u = static_cast<float>(i) / static_cast<float>(n);

        // Warm bass ignition punch (130 -> 58 Hz).
        const float f_sub = 130.0f * std::pow(58.0f / 130.0f, std::min(1.0f, t / 0.14f));
        p_sub += f_sub / SR;
        const float sub = osc_sine(p_sub) * std::exp(-t * 9.5f);

        // Sweeping low-passed afterburner jet roar (240 Hz .. 1600 -> 650 Hz).
        const float jet_cut = 1600.0f * std::pow(650.0f / 1600.0f, u);
        const float jet_env = std::min(1.0f, t / 0.015f) * std::exp(-t * 4.2f);
        const float jet = lp_jet.process(hp_jet.process(rng.next(), 240.0f), jet_cut) * jet_env * 0.78f;

        // Rising smooth turbine surge (180 -> 420 Hz).
        const float f_turb = 180.0f + 240.0f * (1.0f - std::pow(1.0f - u, 1.8f));
        p_turb += f_turb / SR;
        const float turb_env = std::min(1.0f, t / 0.025f) * std::exp(-t * 3.8f);
        const float turb = lp_turb.process(osc_sine(p_turb) * 0.65f + osc_tri(p_turb) * 0.35f, 1100.0f) *
                           turb_env * 0.48f;

        buf[i] = sub * 0.75f + jet + turb;
    }
    return finalise_one_shot(buf, 0.84f, 1.15f);
}

} // namespace

bool is_looping_sfx(SfxId id) {
    return id == SfxId::EngineLoop || id == SfxId::ThrusterHoldLoop ||
           id == SfxId::MusicLoop || id == SfxId::DesertMusicLoop;
}

PcmBuffer synth_sfx(SfxId id) {
    switch (id) {
    case SfxId::Jump:
        return synth_jump();
    case SfxId::DoubleJump:
        return synth_double_jump();
    case SfxId::Land:
        return synth_land();
    case SfxId::HitCar:
        return synth_hit_car();
    case SfxId::HitBillboard:
        return synth_hit_billboard();
    case SfxId::CarBroken:
        return synth_car_broken();
    case SfxId::ChestReward:
        return synth_chest_reward();
    case SfxId::StartRun:
        return synth_start_run();
    case SfxId::UiClick:
        return synth_ui_click();
    case SfxId::ShopInstall:
        return synth_shop_install();
    case SfxId::ShopDenied:
        return synth_shop_denied();
    case SfxId::EngineLoop:
        return synth_engine_loop();
    case SfxId::ThrusterHoldLoop:
        return synth_thruster_hold_loop();
    case SfxId::WheelTick:
        return synth_wheel_tick();
    case SfxId::MusicLoop:
        return synth_city_music_loop();
    case SfxId::DesertMusicLoop:
        return synth_desert_music_loop();
    case SfxId::NitroBoost:
        return synth_nitro_boost();
    case SfxId::Count:
        break;
    }
    return PcmBuffer{};
}

} // namespace aerohop
