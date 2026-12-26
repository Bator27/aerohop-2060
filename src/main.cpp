#include "audio.hpp"
#include "game.hpp"

#include "raylib.h"
#include "rlgl.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

namespace {

using namespace aerohop;

constexpr const char* SAVE_PATH = "save.dat";
constexpr std::array<const char*, 4> BILLBOARD_LABELS = {
    "NYC -> LDN",
    "AEROHOP",
    "2060",
    "SAVE MONEY"
};

struct CarPalette {
    Color body;
    Color body_dark;
    Color trim;
    Color rim;
};

constexpr std::array<CarPalette, 6> OBSTACLE_PALETTES = {{
    {Color{255, 152, 42, 255}, Color{186, 86, 18, 255}, Color{255, 224, 118, 255}, Color{255, 212, 112, 255}},   // Amber
    {Color{56, 224, 136, 255}, Color{24, 128, 72, 255}, Color{156, 255, 206, 255}, Color{98, 244, 168, 255}},   // Emerald
    {Color{154, 78, 255, 255}, Color{84, 34, 162, 255}, Color{72, 240, 255, 255}, Color{98, 232, 255, 255}},    // Synth Violet
    {Color{42, 204, 246, 255}, Color{18, 108, 156, 255}, Color{184, 250, 255, 255}, Color{112, 238, 255, 255}}, // Cyber Cyan
    {Color{246, 204, 48, 255}, Color{168, 124, 18, 255}, Color{255, 246, 178, 255}, Color{255, 226, 98, 255}},  // Taxi Gold
    {Color{188, 198, 218, 255}, Color{108, 118, 138, 255}, Color{72, 240, 255, 255}, Color{226, 236, 252, 255}} // Chrome Silver
}};

struct Particle {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    float max_life = 0.4f;
    float size = 4.0f;
    Color col{255, 255, 255, 255};
    bool smoke = false;
};

struct AppContext {
    GameState game{};
    GamePhase shop_return_phase = GamePhase::SaloonStart;
    GamePhase settings_return_phase = GamePhase::SaloonStart;
    int prev_touch_count = 0;
    bool suppress_jump_until_release = false;
    float anim_time = 0.0f;
    bool prev_double_jump_used = false;
    float dj_burst_timer = 0.0f;
    float dj_ring_x = 0.0f;
    float dj_ring_y = 0.0f;
    float dj_ring_timer = 0.0f;
    float smoke_emit_acc = 0.0f;
    float shop_spark_timer = 0.0f;
    int age_input = 18;
    bool age_typed = false;
    bool wheel_active = false;
    bool wheel_finished = false;
    float wheel_elapsed = 0.0f;
    float wheel_final_offset = 0.0f;
    int wheel_last_tick_slot = -1;
    std::int64_t wheel_bank_before = 0;
    float wheel_win_flash = 0.0f;
    float revive_banner_timer = 0.0f;
    bool settings_reset_confirm = false;
    int menu_focus = 0;
    int shop_focus = 0;
    int settings_focus = 0;
    bool kb_nav_active = false;
    Vector2 last_mouse_pos{0.0f, 0.0f};
    bool mouse_pos_init = false;
    AudioSystem audio{};
    std::uint32_t fx_seed = 0x2060A5A5u;
    std::vector<Particle> particles;
};

AppContext g_app{};

constexpr float WHEEL_START_DELAY = 0.25f;
constexpr float WHEEL_SPIN_DURATION = 4.85f;
constexpr float WHEEL_SLOT_W = 104.0f;
constexpr float WHEEL_SLOT_GAP = 8.0f;
constexpr float WHEEL_STRIDE = WHEEL_SLOT_W + WHEEL_SLOT_GAP; // 112.0f

float current_wheel_slot_pos(const GameState& g) {
    const float u = g_app.wheel_active
                        ? std::clamp((g_app.wheel_elapsed - WHEEL_START_DELAY) / WHEEL_SPIN_DURATION, 0.0f, 1.0f)
                        : 1.0f;
    const float ease = 1.0f - std::pow(1.0f - u, 4.6f);
    const float winner_f = static_cast<float>(g.last_wheel.winner_index) + g_app.wheel_final_offset;
    return 2.0f + (winner_f - 2.0f) * ease;
}

constexpr std::array<float, 4> THRUSTER_XS = {12.0f, 28.0f, CAR_W - 28.0f, CAR_W - 12.0f};
constexpr float DJ_BURST_DURATION = 0.24f;
constexpr float DJ_RING_DURATION = 0.28f;

float fx_rand01() {
    g_app.fx_seed ^= g_app.fx_seed << 13;
    g_app.fx_seed ^= g_app.fx_seed >> 17;
    g_app.fx_seed ^= g_app.fx_seed << 5;
    return static_cast<float>(g_app.fx_seed & 0xFFFFu) / 65535.0f;
}

void spawn_double_jump_fx(float car_x, float car_y, float road_speed) {
    g_app.dj_burst_timer = DJ_BURST_DURATION;
    g_app.dj_ring_timer = DJ_RING_DURATION;
    g_app.dj_ring_x = car_x + CAR_W * 0.5f;
    g_app.dj_ring_y = car_y + CAR_H + 6.0f;

    for (float lx : THRUSTER_XS) {
        const float nx = car_x + lx;
        const float ny = car_y + CAR_H - 2.0f;
        // Expanding smoke puffs drifting backwards with the slipstream.
        for (int s = 0; s < 4; ++s) {
            Particle p{};
            p.x = nx + (fx_rand01() - 0.5f) * 8.0f;
            p.y = ny + fx_rand01() * 6.0f;
            p.vx = -road_speed * (0.28f + fx_rand01() * 0.22f) + (fx_rand01() - 0.5f) * 45.0f;
            p.vy = 55.0f + fx_rand01() * 90.0f;
            p.max_life = 0.34f + fx_rand01() * 0.24f;
            p.life = p.max_life;
            p.size = 4.5f + fx_rand01() * 4.5f;
            p.col = (s % 2 == 0) ? Color{216, 224, 240, 200} : Color{186, 178, 214, 175};
            p.smoke = true;
            g_app.particles.push_back(p);
        }
        // Fast downward sparks.
        for (int sp = 0; sp < 3; ++sp) {
            Particle p{};
            p.x = nx + (fx_rand01() - 0.5f) * 5.0f;
            p.y = ny + 2.0f;
            p.vx = -road_speed * 0.14f + (fx_rand01() - 0.5f) * 140.0f;
            p.vy = 190.0f + fx_rand01() * 190.0f;
            p.max_life = 0.18f + fx_rand01() * 0.16f;
            p.life = p.max_life;
            p.size = 2.0f + fx_rand01() * 1.8f;
            p.col = (sp == 0) ? Color{96, 248, 255, 255} : Color{255, 216, 86, 255};
            p.smoke = false;
            g_app.particles.push_back(p);
        }
    }
}

constexpr float SHOP_FLOOR_Y = 446.0f;
constexpr float SHOP_HERO_X = 79.0f;
constexpr float SHOP_HERO_W = 356.0f;
constexpr float SHOP_HERO_H = 124.0f;
// Wheel centre sits at y + SHOP_HERO_H - 28 with radius 30 -> bottom touches SHOP_FLOOR_Y exactly.
constexpr float SHOP_HERO_Y = SHOP_FLOOR_Y - (SHOP_HERO_H - 28.0f + 30.0f);
constexpr std::array<float, 4> SHOP_POD_OFFSETS = {68.0f, 134.0f, 222.0f, 288.0f};

void spawn_shop_weld_sparks() {
    g_app.shop_spark_timer = 0.65f;
    for (float ox : SHOP_POD_OFFSETS) {
        const float nx = SHOP_HERO_X + ox;
        const float ny = SHOP_HERO_Y + SHOP_HERO_H - 18.0f;
        for (int i = 0; i < 7; ++i) {
            Particle p{};
            p.x = nx;
            p.y = ny;
            p.vx = (fx_rand01() - 0.5f) * 260.0f;
            p.vy = -45.0f + fx_rand01() * 250.0f;
            p.max_life = 0.35f + fx_rand01() * 0.38f;
            p.life = p.max_life;
            p.size = (i < 2) ? 8.0f : 2.8f;
            p.col = (i < 2) ? Color{218, 224, 240, 175}
                            : ((i % 2 == 0) ? Color{255, 228, 108, 255} : Color{86, 246, 255, 255});
            p.smoke = (i < 2);
            g_app.particles.push_back(p);
        }
    }
}

void update_particles(float dt, bool gravity_sparks) {
    std::size_t i = 0;
    while (i < g_app.particles.size()) {
        Particle& p = g_app.particles[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            p = g_app.particles.back();
            g_app.particles.pop_back();
            continue;
        }
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        if (p.smoke) {
            p.size += 18.0f * dt;
            p.vx *= (1.0f - std::min(0.9f, dt * 1.4f));
            p.vy *= (1.0f - std::min(0.9f, dt * 2.2f));
        } else if (gravity_sparks) {
            p.vy += 420.0f * dt;
        }
        ++i;
    }
}

void draw_particles() {
    for (const auto& p : g_app.particles) {
        const float ratio = std::clamp(p.life / p.max_life, 0.0f, 1.0f);
        Color c = p.col;
        c.a = static_cast<unsigned char>(static_cast<float>(p.col.a) * ratio);
        if (p.smoke) {
            DrawCircleV(Vector2{p.x, p.y}, p.size, c);
        } else {
            DrawLineEx(Vector2{p.x, p.y},
                       Vector2{p.x - p.vx * 0.025f, p.y - p.vy * 0.025f},
                       p.size, c);
        }
    }
}

std::uint32_t tile_hash(int tile, std::uint32_t salt) {
    std::uint32_t h = static_cast<std::uint32_t>(tile) * 0x9E3779B1u ^ salt;
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}

Color lerp_color(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

// Ensures CCW winding in screen space so raylib never backface-culls a polygon.
void draw_tri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    const float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) {
        DrawTriangle(a, c, b, col);
    } else {
        DrawTriangle(a, b, c, col);
    }
}

void draw_quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
    draw_tri(a, b, c, col);
    draw_tri(a, c, d, col);
}

Rectangle compute_dest_rect(int screen_w, int screen_h) {
    const float scale = std::min(
        static_cast<float>(screen_w) / VIRTUAL_W,
        static_cast<float>(screen_h) / VIRTUAL_H
    );
    const float w = VIRTUAL_W * scale;
    const float h = VIRTUAL_H * scale;
    return Rectangle{(static_cast<float>(screen_w) - w) * 0.5f, (static_cast<float>(screen_h) - h) * 0.5f, w, h};
}

Vector2 screen_to_virtual(Vector2 pt, Rectangle dest) {
    const float vx = (pt.x - dest.x) * (VIRTUAL_W / dest.width);
    const float vy = (pt.y - dest.y) * (VIRTUAL_H / dest.height);
    return Vector2{vx, vy};
}

bool point_in_rect(Vector2 v, Rectangle r) {
    return v.x >= r.x && v.x <= r.x + r.width &&
           v.y >= r.y && v.y <= r.y + r.height;
}

Rectangle start_button_rect() {
    return Rectangle{START_BTN_X, START_BTN_Y, START_BTN_W, START_BTN_H};
}

Rectangle shop_button_rect() {
    return Rectangle{SHOP_BTN_X, SHOP_BTN_Y, SHOP_BTN_W, SHOP_BTN_H};
}

Rectangle buy_button_rect() {
    return Rectangle{BUY_BTN_X, BUY_BTN_Y, BUY_BTN_W, BUY_BTN_H};
}

Rectangle jump_buy_button_rect() {
    return Rectangle{JUMP_BUY_BTN_X, JUMP_BUY_BTN_Y, JUMP_BUY_BTN_W, JUMP_BUY_BTN_H};
}

Rectangle armor_buy_button_rect() {
    return Rectangle{ARMOR_BUY_BTN_X, ARMOR_BUY_BTN_Y, ARMOR_BUY_BTN_W, ARMOR_BUY_BTN_H};
}

Rectangle engine_buy_button_rect() {
    return Rectangle{ENGINE_BUY_BTN_X, ENGINE_BUY_BTN_Y, ENGINE_BUY_BTN_W, ENGINE_BUY_BTN_H};
}

Rectangle revive_buy_button_rect() {
    return Rectangle{REVIVE_BUY_BTN_X, REVIVE_BUY_BTN_Y, REVIVE_BUY_BTN_W, REVIVE_BUY_BTN_H};
}

Rectangle nitro_buy_button_rect() {
    return Rectangle{NITRO_BUY_BTN_X, NITRO_BUY_BTN_Y, NITRO_BUY_BTN_W, NITRO_BUY_BTN_H};
}

Rectangle nitro_hud_button_rect() {
    return Rectangle{556.0f, ROAD_Y + 56.0f, 138.0f, 38.0f};
}

Rectangle back_button_rect() {
    return Rectangle{BACK_BTN_X, BACK_BTN_Y, BACK_BTN_W, BACK_BTN_H};
}

Rectangle auto_revive_button_rect() {
    return Rectangle{AUTO_REVIVE_BTN_X, AUTO_REVIVE_BTN_Y, AUTO_REVIVE_BTN_W, AUTO_REVIVE_BTN_H};
}

Rectangle auto_nitro_button_rect() {
    return Rectangle{AUTO_NITRO_BTN_X, AUTO_NITRO_BTN_Y, AUTO_NITRO_BTN_W, AUTO_NITRO_BTN_H};
}

Rectangle shop_auto_revive_button_rect() {
    return Rectangle{SHOP_AUTO_REVIVE_BTN_X, SHOP_AUTO_REVIVE_BTN_Y, SHOP_AUTO_REVIVE_BTN_W, SHOP_AUTO_REVIVE_BTN_H};
}

Rectangle shop_auto_nitro_button_rect() {
    return Rectangle{SHOP_AUTO_NITRO_BTN_X, SHOP_AUTO_NITRO_BTN_Y, SHOP_AUTO_NITRO_BTN_W, SHOP_AUTO_NITRO_BTN_H};
}

Rectangle settings_button_rect() {
    return Rectangle{SETTINGS_BTN_X, SETTINGS_BTN_Y, SETTINGS_BTN_W, SETTINGS_BTN_H};
}

Rectangle settings_music_row_rect() {
    return Rectangle{252.0f, 162.0f, 456.0f, 62.0f};
}

Rectangle settings_sfx_row_rect() {
    return Rectangle{252.0f, 236.0f, 456.0f, 62.0f};
}

Rectangle settings_reset_row_rect() {
    return Rectangle{252.0f, 310.0f, 456.0f, 62.0f};
}

Rectangle settings_back_rect() {
    return Rectangle{320.0f, 396.0f, 320.0f, 56.0f};
}

float chest_pitch_for_tier(const std::string& tier_name) {
    if (tier_name == "Bronze Chest") {
        return 0.95f;
    }
    if (tier_name == "Gold Chest") {
        return 1.06f;
    }
    if (tier_name == "Neon 2060 Chest") {
        return 1.12f;
    }
    return 1.00f;
}

void draw_centered_text(const char* text, float cx, float y, int font_size, Color col) {
    const int width = MeasureText(text, font_size);
    DrawText(text, static_cast<int>(cx - static_cast<float>(width) * 0.5f), static_cast<int>(y), font_size, col);
}

Color sky_colour_at(float y) {
    const float t = std::clamp(y / ROAD_Y, 0.0f, 1.0f);
    if (t < 0.36f) {
        return lerp_color(Color{14, 8, 34, 255}, Color{48, 16, 78, 255}, t / 0.36f);
    }
    if (t < 0.72f) {
        return lerp_color(Color{48, 16, 78, 255}, Color{168, 42, 114, 255}, (t - 0.36f) / 0.36f);
    }
    return lerp_color(Color{168, 42, 114, 255}, Color{255, 116, 108, 255}, (t - 0.72f) / 0.28f);
}

void draw_coin_icon(float cx, float cy, float radius) {
    DrawCircleV(Vector2{cx, cy}, radius, Color{255, 206, 68, 255});
    DrawCircleV(Vector2{cx, cy}, radius - 2.2f, Color{238, 168, 28, 255});
    DrawCircleLinesV(Vector2{cx, cy}, radius, Color{122, 68, 8, 255});
    DrawText("W", static_cast<int>(cx - radius * 0.44f), static_cast<int>(cy - radius * 0.58f),
             static_cast<int>(radius * 1.25f), Color{74, 34, 4, 255});
}

void draw_far_skyline(float scroll, float anim_t) {
    constexpr float STEP = 110.0f;
    const float layer_scroll = scroll * 0.12f;
    const int base_tile = static_cast<int>(std::floor(layer_scroll / STEP));
    const float rem = layer_scroll - static_cast<float>(base_tile) * STEP;
    const float base_y = ROAD_Y - 36.0f;

    for (int k = -2; k <= 10; ++k) {
        const int tile = base_tile + k;
        const std::uint32_t h1 = tile_hash(tile, 0x10293847u);
        const std::uint32_t h2 = tile_hash(tile, 0x56A7B8C9u);
        const float bx = static_cast<float>(k) * STEP - rem;
        const float bw = 74.0f + static_cast<float>(h1 % 42u);
        if (bx + bw < 0.0f || bx > VIRTUAL_W) {
            continue;
        }
        const float bh = 90.0f + static_cast<float>((h1 >> 8) % 135u);
        const float by = base_y - bh;
        const int roof_style = static_cast<int>((h2) % 4u);

        const Color tower_col = (h2 & 0x10u) ? Color{36, 15, 62, 255} : Color{44, 18, 72, 255};
        const Color rim_col = (h2 & 0x20u) ? Color{255, 84, 166, 95} : Color{92, 212, 255, 70};

        DrawRectangleRec(Rectangle{bx, by, bw, bh + 36.0f}, tower_col);
        DrawRectangleRec(Rectangle{bx - 0.5f, by, 1.0f, base_y - by}, rim_col);
        DrawRectangleRec(Rectangle{bx, by - 0.6f, bw, 1.2f}, rim_col);

        if (roof_style == 1) {
            // Stepped crown.
            const float cw = bw * 0.56f;
            const float cx = bx + (bw - cw) * 0.5f;
            DrawRectangleRec(Rectangle{cx, by - 18.0f, cw, 18.0f}, tower_col);
            DrawLineEx(Vector2{cx, by - 18.0f}, Vector2{cx + cw, by - 18.0f}, 1.2f, rim_col);
        } else if (roof_style == 2) {
            // Slanted rooftop.
            draw_tri(Vector2{bx, by}, Vector2{bx + bw, by}, Vector2{bx + bw * 0.85f, by - 24.0f}, tower_col);
            DrawLineEx(Vector2{bx, by}, Vector2{bx + bw * 0.85f, by - 24.0f}, 1.2f, rim_col);
        } else if (roof_style == 3) {
            // Twin spires with slow blinking aviation beacons.
            const float sp1 = bx + bw * 0.25f;
            const float sp2 = bx + bw * 0.75f;
            DrawRectangleRec(Rectangle{sp1 - 1.5f, by - 28.0f, 3.0f, 28.0f}, tower_col);
            DrawRectangleRec(Rectangle{sp2 - 1.5f, by - 20.0f, 3.0f, 20.0f}, tower_col);
            const float blink = std::sin(anim_t * 3.1f + static_cast<float>(tile) * 1.7f);
            if (blink > 0.25f) {
                DrawCircleV(Vector2{sp1, by - 28.0f}, 2.4f, Color{255, 76, 108, 220});
                DrawCircleV(Vector2{sp1, by - 28.0f}, 5.5f, Color{255, 76, 108, 55});
            }
        }

        // Subtle distant lit horizontal floor bands.
        const int bands = static_cast<int>(bh / 24.0f);
        for (int b = 1; b < bands; ++b) {
            if (((h2 >> (b % 16)) & 1u) != 0u) {
                const float wy = by + static_cast<float>(b) * 20.0f;
                DrawRectangleRec(Rectangle{bx + 8.0f, wy, bw - 16.0f, 2.0f}, Color{255, 138, 178, 38});
            }
        }
    }
}

void draw_mid_skyline(float scroll) {
    constexpr float STEP = 135.0f;
    const float layer_scroll = scroll * 0.28f;
    const int base_tile = static_cast<int>(std::floor(layer_scroll / STEP));
    const float rem = layer_scroll - static_cast<float>(base_tile) * STEP;
    const float base_y = ROAD_Y - 22.0f;

    for (int k = -2; k <= 9; ++k) {
        const int tile = base_tile + k;
        const std::uint32_t h1 = tile_hash(tile, 0xCAFEBABEu);
        const std::uint32_t h2 = tile_hash(tile, 0xDEADC0DEu);
        const float bx = static_cast<float>(k) * STEP - rem;
        const float bw = 96.0f + static_cast<float>(h1 % 34u);
        if (bx + bw < 0.0f || bx > VIRTUAL_W) {
            continue;
        }
        const float bh = 68.0f + static_cast<float>((h1 >> 8) % 98u);
        const float by = base_y - bh;

        const Color body = (h2 & 1u) ? Color{20, 11, 38, 255} : Color{26, 13, 46, 255};
        const Color side_shade = Color{13, 7, 26, 255};
        Color neon_trim = Color{56, 232, 255, 210};
        if ((h2 % 3u) == 1u) {
            neon_trim = Color{255, 62, 162, 210};
        } else if ((h2 % 3u) == 2u) {
            neon_trim = Color{255, 202, 74, 195};
        }

        DrawRectangleRec(Rectangle{bx, by, bw, bh + 22.0f}, body);
        DrawRectangleRec(Rectangle{bx + bw - 14.0f, by, 14.0f, bh + 22.0f}, side_shade);

        // Stepped penthouse on every second-ish building.
        if ((h2 & 0x4u) != 0u) {
            const float pw = bw * 0.48f;
            const float px = bx + 12.0f;
            DrawRectangleRec(Rectangle{px, by - 14.0f, pw, 14.0f}, body);
            DrawLineEx(Vector2{px, by - 14.0f}, Vector2{px + pw, by - 14.0f}, 2.0f, neon_trim);
        }

        // Sharp rooftop neon trim.
        DrawRectangleRec(Rectangle{bx, by, bw, 3.0f}, neon_trim);

        // Deterministic window grid.
        const int cols = static_cast<int>((bw - 24.0f) / 16.0f);
        const int rows = static_cast<int>((bh - 18.0f) / 15.0f);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const std::uint32_t wh = tile_hash(tile * 31 + r * 7 + c, 0x33445566u);
                const float wx = bx + 10.0f + static_cast<float>(c) * 16.0f;
                if (wx + 9.0f < 0.0f || wx > VIRTUAL_W) {
                    continue;
                }
                const float wy = by + 12.0f + static_cast<float>(r) * 15.0f;
                const int state = static_cast<int>(wh % 10u);
                if (state == 0 || state == 1) {
                    DrawRectangleRec(Rectangle{wx, wy, 9.0f, 6.0f}, Color{62, 234, 255, 190});
                } else if (state == 2) {
                    DrawRectangleRec(Rectangle{wx, wy, 9.0f, 6.0f}, Color{255, 214, 118, 185});
                } else if (state == 3) {
                    DrawRectangleRec(Rectangle{wx, wy, 9.0f, 6.0f}, Color{255, 86, 174, 140});
                } else {
                    DrawRectangleRec(Rectangle{wx, wy, 9.0f, 6.0f}, Color{36, 22, 62, 180});
                }
            }
        }
    }
}

void draw_sky_and_city(float scroll, float speed, float anim_t) {
    // Multi-band twilight sky gradient.
    const int band1_h = static_cast<int>(ROAD_Y * 0.36f);
    const int band2_h = static_cast<int>(ROAD_Y * 0.36f);
    const int band3_h = static_cast<int>(ROAD_Y) - band1_h - band2_h;
    DrawRectangleGradientV(0, 0, static_cast<int>(VIRTUAL_W), band1_h,
                           Color{14, 8, 34, 255}, Color{48, 16, 78, 255});
    DrawRectangleGradientV(0, band1_h, static_cast<int>(VIRTUAL_W), band2_h,
                           Color{48, 16, 78, 255}, Color{168, 42, 114, 255});
    DrawRectangleGradientV(0, band1_h + band2_h, static_cast<int>(VIRTUAL_W), band3_h + 2,
                           Color{168, 42, 114, 255}, Color{255, 116, 108, 255});

    // Deterministic upper starfield (precomputed once, drawn as 2-tri quads).
    struct Star {
        float x;
        float y;
        float r;
    };
    static const auto STARS = [] {
        std::array<Star, 42> s{};
        for (int i = 0; i < 42; ++i) {
            const std::uint32_t sh = tile_hash(i, 0x99887766u);
            s[static_cast<std::size_t>(i)] = Star{
                static_cast<float>(sh % 960u),
                static_cast<float>((sh >> 10) % 150u) + 8.0f,
                (sh & 3u) == 0u ? 1.8f : 1.1f
            };
        }
        return s;
    }();
    for (int i = 0; i < 42; ++i) {
        const Star& st = STARS[static_cast<std::size_t>(i)];
        const float twinkle = 0.55f + 0.45f * std::sin(anim_t * 2.2f + static_cast<float>(i) * 0.9f);
        const auto alpha = static_cast<unsigned char>(170.0f * twinkle);
        DrawRectangleRec(Rectangle{st.x - st.r, st.y - st.r, st.r * 2.0f, st.r * 2.0f},
                         Color{255, 240, 255, alpha});
    }

    // Retro synthwave sun with horizontal cutouts clipped cleanly to the circle chord (cached once).
    constexpr float sun_x = VIRTUAL_W * 0.72f;
    constexpr float sun_y = 202.0f;
    constexpr float sun_r = 96.0f;
    DrawCircleV(Vector2{sun_x, sun_y}, sun_r + 36.0f, Color{255, 92, 146, 26});
    DrawCircleV(Vector2{sun_x, sun_y}, sun_r + 16.0f, Color{255, 132, 124, 42});
    DrawCircleGradient(Vector2{sun_x, sun_y}, sun_r,
                       Color{255, 238, 128, 255}, Color{255, 76, 138, 255});
    struct SunStripe {
        Rectangle rect;
        Color col;
    };
    static const auto SUN_STRIPES = [] {
        std::array<SunStripe, 6> out{};
        for (int i = 0; i < 6; ++i) {
            const float stripe_y = sun_y + 12.0f + static_cast<float>(i) * 13.0f;
            const float stripe_h = 2.4f + static_cast<float>(i) * 1.15f;
            const float dy = stripe_y - sun_y;
            const float half_w = std::sqrt(std::max(0.0f, sun_r * sun_r - dy * dy)) + 1.0f;
            out[static_cast<std::size_t>(i)] = SunStripe{
                Rectangle{sun_x - half_w, stripe_y, half_w * 2.0f, stripe_h},
                sky_colour_at(stripe_y + stripe_h * 0.5f)
            };
        }
        return out;
    }();
    for (const SunStripe& s : SUN_STRIPES) {
        DrawRectangleRec(s.rect, s.col);
    }

    // Distant & midground parallax skylines (world-tile hashed, never snap vertically).
    draw_far_skyline(scroll, anim_t);
    draw_mid_skyline(scroll);

    // Subtle horizon glow behind the overpass deck.
    DrawRectangleGradientV(0, static_cast<int>(ROAD_Y - 76.0f), static_cast<int>(VIRTUAL_W), 44,
                           Color{255, 72, 168, 0}, Color{255, 72, 168, 48});

    // Elevated overpass streetlamps & support pillars.
    constexpr float LAMP_STEP = 220.0f;
    const float lamp_scroll = scroll * 0.65f;
    const int base_lamp = static_cast<int>(std::floor(lamp_scroll / LAMP_STEP));
    const float lamp_rem = lamp_scroll - static_cast<float>(base_lamp) * LAMP_STEP;
    for (int k = -1; k <= 6; ++k) {
        const float lx = static_cast<float>(k) * LAMP_STEP - lamp_rem;
        // Support pillar under guardrail.
        DrawRectangleRec(Rectangle{lx - 5.0f, ROAD_Y - 34.0f, 10.0f, 34.0f}, Color{44, 22, 68, 255});
        // Tall curved-top streetlamp behind the lane.
        DrawRectangleRec(Rectangle{lx - 2.0f, ROAD_Y - 118.0f, 4.0f, 84.0f}, Color{62, 32, 86, 255});
        DrawLineEx(Vector2{lx, ROAD_Y - 118.0f}, Vector2{lx + 24.0f, ROAD_Y - 122.0f}, 3.0f,
                   Color{92, 48, 126, 255});
        // Lamp head and light cone.
        const Vector2 bulb{lx + 24.0f, ROAD_Y - 121.0f};
        DrawCircleV(bulb, 4.0f, Color{190, 252, 255, 255});
        draw_tri(bulb, Vector2{lx - 20.0f, ROAD_Y}, Vector2{lx + 68.0f, ROAD_Y},
                 Color{64, 240, 255, 18});
    }

    // Double-rail neon overpass barrier.
    DrawRectangleRec(Rectangle{0.0f, ROAD_Y - 34.0f, VIRTUAL_W, 5.0f}, Color{255, 68, 168, 255});
    DrawRectangleRec(Rectangle{0.0f, ROAD_Y - 29.0f, VIRTUAL_W, 4.0f}, Color{84, 28, 96, 255});
    DrawRectangleRec(Rectangle{0.0f, ROAD_Y - 14.0f, VIRTUAL_W, 3.0f}, Color{255, 134, 206, 170});

    // Asphalt road deck with curbing and crisp cyan edge.
    DrawRectangleGradientV(0, static_cast<int>(ROAD_Y), static_cast<int>(VIRTUAL_W),
                           static_cast<int>(VIRTUAL_H - ROAD_Y),
                           Color{24, 20, 38, 255}, Color{12, 10, 22, 255});
    DrawRectangleRec(Rectangle{0.0f, ROAD_Y, VIRTUAL_W, 4.0f}, Color{68, 244, 255, 255});
    DrawRectangleRec(Rectangle{0.0f, ROAD_Y + 4.0f, VIRTUAL_W, 4.0f}, Color{255, 66, 164, 105});

    // Scrolling dashed lane markings.
    constexpr float DASH_STEP = 96.0f;
    const int base_dash = static_cast<int>(std::floor(scroll / DASH_STEP));
    const float dash_rem = scroll - static_cast<float>(base_dash) * DASH_STEP;
    for (int k = -1; k <= 12; ++k) {
        const float dx = static_cast<float>(k) * DASH_STEP - dash_rem;
        DrawRectangleRec(Rectangle{dx, ROAD_Y + 48.0f, 52.0f, 5.0f}, Color{68, 244, 255, 205});
    }

    // Subtle speed streaks at higher velocities.
    if (speed > 430.0f) {
        const float intensity = std::clamp((speed - 430.0f) / 420.0f, 0.0f, 1.0f);
        const auto streak_alpha = static_cast<unsigned char>(120.0f * intensity);
        for (int i = 0; i < 6; ++i) {
            const float sy = 96.0f + static_cast<float>(i) * 52.0f;
            const float len = 54.0f + 48.0f * intensity;
            const float sx = VIRTUAL_W - std::fmod(scroll * (1.35f + 0.15f * static_cast<float>(i)) +
                                                   static_cast<float>(i) * 187.0f, VIRTUAL_W + len);
            DrawRectangleRec(Rectangle{sx, sy - 0.75f, len, 1.5f},
                             Color{140, 246, 255, streak_alpha});
        }
    }
}

void draw_player_car_at(const GameState& g, float x, float y, float pitch_deg, bool show_thruster,
                        bool draw_shadow = true, float scale = 1.0f) {
    const float cx = x + CAR_W * 0.5f * scale;
    const float cy = y + CAR_H * 0.5f * scale;

    // Ground shadow stays flat on the road and shrinks with altitude.
    if (draw_shadow) {
        const float height = std::max(0.0f, (ROAD_Y - CAR_H * scale) - y);
        const float shadow_scale = std::clamp(1.0f - height / 260.0f, 0.30f, 1.0f);
        DrawEllipse(static_cast<int>(cx), static_cast<int>(ROAD_Y + 5.0f),
                    CAR_W * 0.52f * scale * shadow_scale, 6.5f * scale * shadow_scale, Color{0, 0, 0, 145});
    }

    rlPushMatrix();
    rlTranslatef(cx, cy, 0.0f);
    rlRotatef(pitch_deg, 0.0f, 0.0f, 1.0f);
    rlScalef(scale, scale, 1.0f);
    rlTranslatef(-CAR_W * 0.5f, -CAR_H * 0.5f, 0.0f);

    // Subtle headlight beam cone.
    draw_tri(Vector2{CAR_W - 2.0f, 20.0f}, Vector2{CAR_W + 108.0f, 8.0f},
             Vector2{CAR_W + 108.0f, 36.0f}, Color{255, 244, 178, 34});

    // Neon taillight motion trail.
    const float trail_len = g.phase == GamePhase::Running ? 16.0f + (g.speed - START_SPEED) * 0.045f : 10.0f;
    draw_quad(Vector2{-trail_len, 18.0f}, Vector2{2.0f, 18.0f},
              Vector2{2.0f, 24.0f}, Vector2{-trail_len, 21.0f}, Color{255, 36, 48, 128});

    // Twin afterburner exhaust flames & subtle plasma shield during active Nitro Boost.
    if (g.nitro_timer > 0.0f) {
        const float flick = 0.85f + 0.15f * std::sin(g_app.anim_time * 52.0f);
        const float flame_len = 34.0f + 26.0f * flick;
        draw_tri(Vector2{2.0f, 19.0f}, Vector2{2.0f, 30.0f}, Vector2{-flame_len, 24.5f},
                 Color{68, 224, 255, 225});
        draw_tri(Vector2{2.0f, 21.0f}, Vector2{2.0f, 28.0f}, Vector2{-flame_len * 0.72f, 24.5f},
                 Color{255, 206, 86, 245});
        draw_tri(Vector2{2.0f, 22.8f}, Vector2{2.0f, 26.2f}, Vector2{-flame_len * 0.42f, 24.5f},
                 Color{255, 250, 228, 255});
    }

    // Rear wing spoiler.
    draw_quad(Vector2{-4.0f, 7.0f}, Vector2{9.0f, 7.0f},
              Vector2{6.0f, 11.0f}, Vector2{-6.0f, 11.0f}, Color{56, 238, 255, 255});
    DrawRectangleRec(Rectangle{1.0f, 10.0f, 4.0f, 6.0f}, Color{24, 18, 42, 255});

    // Low-slung sporty red 2060 coupe main chassis.
    draw_quad(Vector2{0.0f, 16.0f}, Vector2{CAR_W - 8.0f, 15.0f},
              Vector2{CAR_W, 24.0f}, Vector2{0.0f, 30.0f}, Color{232, 30, 46, 255});
    DrawRectangleRec(Rectangle{0.0f, 24.0f, CAR_W, 7.0f}, Color{146, 14, 26, 255});
    // Crisp cyan beltline stripe.
    DrawLineEx(Vector2{2.0f, 22.0f}, Vector2{CAR_W - 4.0f, 21.0f}, 2.0f, Color{68, 244, 255, 230});

    // Sculpted cabin and glass with specular highlight.
    draw_quad(Vector2{14.0f, 16.0f}, Vector2{31.0f, 4.0f},
              Vector2{53.0f, 4.0f}, Vector2{69.0f, 15.0f}, Color{22, 24, 52, 255});
    draw_quad(Vector2{18.0f, 15.0f}, Vector2{32.0f, 6.0f},
              Vector2{44.0f, 6.0f}, Vector2{44.0f, 15.0f}, Color{52, 226, 255, 190});
    draw_quad(Vector2{47.0f, 6.0f}, Vector2{52.0f, 6.0f},
              Vector2{65.0f, 15.0f}, Vector2{47.0f, 15.0f}, Color{112, 244, 255, 135});
    DrawLineEx(Vector2{31.0f, 4.0f}, Vector2{53.0f, 4.0f}, 2.0f, Color{255, 118, 128, 255});

    // LED headlight and taillight bars.
    DrawRectangleRec(Rectangle{CAR_W - 8.0f, 18.0f, 8.0f, 4.0f}, Color{255, 248, 178, 255});
    DrawRectangleRec(Rectangle{0.0f, 18.0f, 5.0f, 5.0f}, Color{255, 28, 42, 255});

    // Four compact under-chassis thruster nozzles (cyan-rimmed once Double Jump is installed).
    const bool burst_active = show_thruster && g_app.dj_burst_timer > 0.0f;
    const float burst_ratio = burst_active ? (g_app.dj_burst_timer / DJ_BURST_DURATION) : 0.0f;
    const bool hold_jets = show_thruster && !g.on_ground && g.holding_jump && !burst_active;
    for (float lx : THRUSTER_XS) {
        DrawRectangleRec(Rectangle{lx - 3.5f, CAR_H - 9.0f, 7.0f, 5.0f}, Color{36, 38, 54, 255});
        if (has_active_double_jump(g) || g.profile.temp_double_jump) {
            DrawRectangleRec(Rectangle{lx - 3.0f, CAR_H - 5.0f, 6.0f, 2.0f}, Color{72, 244, 255, 235});
        }

        if (burst_active) {
            // Sudden crisp downward plasma jet from each of the 4 thrusters.
            const float jet_len = 14.0f + 26.0f * burst_ratio;
            const float outer_w = 5.5f + 2.5f * burst_ratio;
            draw_tri(Vector2{lx - outer_w, CAR_H - 3.0f},
                     Vector2{lx + outer_w, CAR_H - 3.0f},
                     Vector2{lx - 2.0f, CAR_H + jet_len},
                     Color{68, 242, 255, static_cast<unsigned char>(220.0f * burst_ratio)});
            draw_tri(Vector2{lx - outer_w * 0.52f, CAR_H - 3.0f},
                     Vector2{lx + outer_w * 0.52f, CAR_H - 3.0f},
                     Vector2{lx - 1.0f, CAR_H + jet_len * 0.68f},
                     Color{255, 248, 212, static_cast<unsigned char>(250.0f * burst_ratio)});
        } else if (hold_jets) {
            // Subtle micro-jets while holding jump (no bubble/shield).
            draw_tri(Vector2{lx - 3.0f, CAR_H - 3.0f},
                     Vector2{lx + 3.0f, CAR_H - 3.0f},
                     Vector2{lx - 1.0f, CAR_H + 8.0f + std::sin(g_app.anim_time * 40.0f + lx) * 2.5f},
                     Color{72, 238, 255, 165});
        }
    }

    // Wheel wells and rotating 3-spoke neon wheels.
    const float wheel_angle = g.road_scroll * 0.085f;
    Vector2 spoke_off[3];
    for (int s = 0; s < 3; ++s) {
        const float a = wheel_angle + static_cast<float>(s) * (2.0f * PI / 3.0f);
        spoke_off[s] = Vector2{std::cos(a) * 7.5f, std::sin(a) * 7.5f};
    }
    for (float wx : {18.0f, CAR_W - 18.0f}) {
        const float wy = CAR_H - 6.0f;
        DrawCircleV(Vector2{wx, wy}, 11.5f, Color{10, 8, 18, 255});
        DrawCircleV(Vector2{wx, wy}, 9.5f, Color{22, 22, 32, 255});
        DrawCircleLinesV(Vector2{wx, wy}, 9.5f, Color{68, 244, 255, 255});
        DrawCircleV(Vector2{wx, wy}, 2.5f, Color{255, 206, 78, 255});
        for (int s = 0; s < 3; ++s) {
            DrawLineEx(Vector2{wx, wy},
                       Vector2{wx + spoke_off[s].x, wy + spoke_off[s].y},
                       1.6f, Color{255, 206, 78, 255});
        }
    }

    rlPopMatrix();
}

void draw_saloon_building(float road_scroll) {
    if (road_scroll >= 420.0f) {
        return;
    }
    const float sx = -road_scroll;
    const float bw = 266.0f;
    const float bh = 196.0f;
    const float by = ROAD_Y - bh;

    // Illuminated driveway apron merging out onto the asphalt.
    draw_quad(Vector2{sx + 28.0f, ROAD_Y}, Vector2{sx + 244.0f, ROAD_Y},
              Vector2{sx + 286.0f, ROAD_Y + 34.0f}, Vector2{sx + 8.0f, ROAD_Y + 34.0f},
              Color{255, 204, 128, 32});

    // Main 2060 glass-and-concrete saloon facade sitting flush on ROAD_Y.
    DrawRectangleRec(Rectangle{sx, by, bw, bh}, Color{24, 18, 42, 255});
    DrawRectangleRec(Rectangle{sx + bw - 12.0f, by, 12.0f, bh}, Color{16, 12, 28, 255});
    DrawRectangleRec(Rectangle{sx, by, bw, 6.0f}, Color{68, 244, 255, 235});

    // Neon roof marquee sign.
    DrawRectangleRounded(Rectangle{sx + 18.0f, by - 36.0f, bw - 36.0f, 34.0f}, 0.2f, 6, Color{18, 12, 34, 250});
    DrawRectangleRoundedLinesEx(Rectangle{sx + 18.0f, by - 36.0f, bw - 36.0f, 34.0f}, 0.2f, 6, 2.5f,
                                Color{255, 198, 56, 255});
    draw_centered_text("2060 AUTO SALOON", sx + bw * 0.5f, by - 28.0f, 18, Color{72, 244, 255, 255});

    // Upper glass showroom window with warm spotlight glow & diagonal reflections.
    const Rectangle win{sx + 22.0f, by + 22.0f, bw - 44.0f, 68.0f};
    DrawRectangleGradientV(static_cast<int>(win.x), static_cast<int>(win.y),
                           static_cast<int>(win.width), static_cast<int>(win.height),
                           Color{58, 36, 86, 255}, Color{24, 18, 44, 255});
    DrawRectangleGradientV(static_cast<int>(win.x), static_cast<int>(win.y),
                           static_cast<int>(win.width), 34,
                           Color{255, 214, 132, 68}, Color{255, 214, 132, 0});
    draw_quad(Vector2{win.x + 28.0f, win.y + win.height}, Vector2{win.x + 62.0f, win.y},
              Vector2{win.x + 76.0f, win.y}, Vector2{win.x + 42.0f, win.y + win.height},
              Color{198, 248, 255, 58});
    draw_quad(Vector2{win.x + 128.0f, win.y + win.height}, Vector2{win.x + 162.0f, win.y},
              Vector2{win.x + 172.0f, win.y}, Vector2{win.x + 138.0f, win.y + win.height},
              Color{198, 248, 255, 42});
    DrawRectangleLinesEx(win, 2.0f, Color{255, 198, 56, 210});

    // Wide open roll-out exit bay behind the parked player car.
    const Rectangle bay{sx + 48.0f, ROAD_Y - 94.0f, 166.0f, 94.0f};
    DrawRectangleRec(bay, Color{20, 14, 34, 255});
    DrawRectangleGradientV(static_cast<int>(bay.x), static_cast<int>(bay.y),
                           static_cast<int>(bay.width), 58,
                           Color{255, 196, 98, 92}, Color{255, 196, 98, 0});
    for (int s = 0; s < 3; ++s) {
        DrawRectangleRec(Rectangle{bay.x, bay.y + static_cast<float>(s) * 7.0f, bay.width, 5.0f},
                         Color{58, 48, 82, 255});
    }
    DrawRectangleLinesEx(bay, 2.0f, Color{68, 244, 255, 175});
    // Exit awning strip above the bay.
    DrawRectangleRec(Rectangle{bay.x - 12.0f, bay.y - 8.0f, bay.width + 24.0f, 7.0f}, Color{232, 30, 46, 255});
    DrawRectangleRec(Rectangle{bay.x - 12.0f, bay.y - 3.0f, bay.width + 24.0f, 2.5f}, Color{255, 224, 108, 255});
}

void draw_player_car(const GameState& g) {
    if (g_app.dj_ring_timer > 0.0f) {
        const float t = 1.0f - (g_app.dj_ring_timer / DJ_RING_DURATION);
        const float half_w = 24.0f + t * 56.0f;
        const auto alpha = static_cast<unsigned char>(190.0f * (1.0f - t));
        DrawLineEx(Vector2{g_app.dj_ring_x - half_w, g_app.dj_ring_y + t * 14.0f},
                   Vector2{g_app.dj_ring_x + half_w, g_app.dj_ring_y + t * 14.0f},
                   3.5f * (1.0f - t * 0.6f), Color{220, 246, 255, alpha});
    }
    if (g.invuln_timer > 0.0f && static_cast<int>(g.invuln_timer * 6.0f) % 2 == 0) {
        return;
    }
    const float pitch_deg = g.on_ground ? 0.0f : std::clamp(g.car_vy * 0.025f, -11.0f, 9.0f);
    draw_player_car_at(g, player_visual_x(g), g.car_y, pitch_deg, true, true);
}

void draw_hazard(const Hazard& h, float road_scroll, float speed, float anim_t) {
    const Rect r = h.bounds;
    if (h.type == HazardType::RandomCar) {
        const CarPalette& pal = OBSTACLE_PALETTES[static_cast<std::size_t>(h.label_index) % OBSTACLE_PALETTES.size()];
        const Color body = h.hit ? Color{128, 68, 78, 190} : pal.body;
        const Color body_dark = h.hit ? Color{78, 42, 52, 190} : pal.body_dark;
        const float bounce = h.hit ? 0.0f : std::sin(anim_t * 20.0f + r.x * 0.04f) * 1.1f;
        const float ry = r.y + bounce;
        const float w = r.w;
        const float hh = r.h;

        // Coordinate mirror: lx = 0 is the front bumper, lx = w is the rear bumper.
        auto px = [&](float lx) { return h.same_direction ? (r.x + w - lx) : (r.x + lx); };
        auto rbox = [&](float lx, float ly, float bw, float bh, Color col) {
            const float x0 = h.same_direction ? (r.x + w - lx - bw) : (r.x + lx);
            DrawRectangleRec(Rectangle{x0, ry + ly, bw, bh}, col);
        };
        auto rquad = [&](float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, Color col) {
            draw_quad(Vector2{px(x0), ry + y0}, Vector2{px(x1), ry + y1},
                      Vector2{px(x2), ry + y2}, Vector2{px(x3), ry + y3}, col);
        };

        // Ground shadow.
        DrawEllipse(static_cast<int>(r.x + w * 0.5f), static_cast<int>(ROAD_Y + 4.0f),
                    w * 0.48f, 5.5f, Color{0, 0, 0, 140});

        // Headlight cone and rear motion streak.
        if (!h.hit) {
            const float beam_len = h.same_direction ? 52.0f : 62.0f;
            draw_tri(Vector2{px(2.0f), ry + hh * 0.55f},
                     Vector2{px(-beam_len), ry + hh * 0.36f},
                     Vector2{px(-beam_len), ry + hh * 0.90f},
                     Color{255, 240, 152, 32});
            const float trail = h.same_direction ? 18.0f : 28.0f;
            rquad(w - 2.0f, hh * 0.50f, w + trail, hh * 0.52f, w + trail, hh * 0.62f, w - 2.0f, hh * 0.62f,
                  Color{255, 42, 74, 120});
        }

        float wheel_r = 8.5f;
        float w1_x = 17.0f;
        float w2_x = w - 17.0f;

        switch (h.style) {
        case 1: { // City Delivery Van (88 x 46)
            wheel_r = 9.5f;
            w1_x = 18.0f;
            w2_x = w - 18.0f;
            // Tall cargo box + sloped cab nose.
            rquad(10.0f, 5.0f, w - 2.0f, 5.0f, w - 2.0f, 36.0f, 0.0f, 36.0f, body);
            rquad(0.0f, 22.0f, 12.0f, 5.0f, 12.0f, 36.0f, 0.0f, 36.0f, body);
            rbox(0.0f, 30.0f, w - 1.0f, 9.0f, body_dark);
            // Side neon cargo stripe and rear door seam.
            rbox(22.0f, 20.0f, w - 28.0f, 4.0f, pal.trim);
            rbox(w - 10.0f, 8.0f, 2.0f, 28.0f, Color{22, 24, 42, 190});
            // Roof luggage rack.
            rbox(26.0f, 2.0f, 44.0f, 3.0f, Color{56, 62, 84, 255});
            rbox(30.0f, 0.0f, 2.0f, 4.0f, Color{92, 98, 122, 255});
            rbox(64.0f, 0.0f, 2.0f, 4.0f, Color{92, 98, 122, 255});
            // Cab windshield and side window.
            rquad(5.0f, 20.0f, 13.0f, 8.0f, 22.0f, 8.0f, 22.0f, 20.0f, Color{22, 28, 52, 255});
            rbox(25.0f, 9.0f, 14.0f, 9.0f, Color{48, 78, 118, 220});
            rbox(0.0f, 25.0f, 6.0f, 5.0f, Color{255, 248, 178, 255});
            rbox(w - 4.0f, 22.0f, 4.0f, 7.0f, Color{255, 32, 68, 255});
            break;
        }
        case 2: { // Wedge Sportster (82 x 33)
            wheel_r = 8.0f;
            w1_x = 17.0f;
            w2_x = w - 18.0f;
            // Low aggressive wedge silhouette.
            rquad(0.0f, 19.0f, 24.0f, 12.0f, w, 12.0f, w, 24.0f, body);
            rbox(0.0f, 20.0f, w, 6.0f, body_dark);
            rbox(4.0f, 19.0f, w - 8.0f, 2.0f, pal.trim);
            // Steep raked glass canopy.
            rquad(20.0f, 13.0f, 36.0f, 3.0f, 56.0f, 3.0f, 66.0f, 13.0f, body_dark);
            rquad(24.0f, 12.0f, 37.0f, 5.0f, 49.0f, 5.0f, 49.0f, 12.0f, Color{22, 26, 48, 255});
            rquad(52.0f, 5.0f, 55.0f, 5.0f, 63.0f, 12.0f, 52.0f, 12.0f, Color{62, 92, 136, 215});
            // Rear aero spoiler.
            rquad(w - 11.0f, 6.0f, w + 2.0f, 5.0f, w + 1.0f, 8.0f, w - 10.0f, 8.0f, pal.trim);
            rbox(w - 7.0f, 8.0f, 3.0f, 5.0f, Color{24, 20, 38, 255});
            rbox(0.0f, 17.0f, 8.0f, 3.5f, Color{255, 248, 178, 255});
            rbox(w - 4.0f, 15.0f, 4.0f, 4.5f, Color{255, 32, 68, 255});
            break;
        }
        case 3: { // Cyber Pickup (86 x 42)
            wheel_r = 9.5f;
            w1_x = 18.0f;
            w2_x = w - 18.0f;
            // Glowing cargo crates inside open rear bed.
            rbox(50.0f, 10.0f, 16.0f, 10.0f, Color{68, 232, 255, 220});
            rbox(67.0f, 12.0f, 12.0f, 8.0f, Color{255, 198, 56, 225});
            // Rugged angular pickup body & bed wall.
            rquad(0.0f, 19.0f, 14.0f, 17.0f, w, 17.0f, w, 33.0f, body);
            rbox(0.0f, 26.0f, w, 9.0f, body_dark);
            rbox(2.0f, 24.0f, w - 4.0f, 2.0f, pal.trim);
            // Single cab + roof beacon bar.
            rquad(14.0f, 18.0f, 26.0f, 4.0f, 47.0f, 4.0f, 49.0f, 18.0f, body_dark);
            rquad(18.0f, 17.0f, 27.0f, 6.0f, 43.0f, 6.0f, 43.0f, 17.0f, Color{22, 26, 48, 255});
            rbox(31.0f, 1.0f, 11.0f, 3.0f, Color{255, 204, 52, 255});
            rbox(0.0f, 21.0f, 7.0f, 5.0f, Color{255, 248, 178, 255});
            rbox(w - 4.0f, 21.0f, 4.0f, 6.0f, Color{255, 32, 68, 255});
            break;
        }
        default: { // Cyber Sedan (78 x 38)
            rquad(8.0f, 14.0f, w, 14.0f, w, 29.0f, 0.0f, 25.0f, body);
            rbox(0.0f, 23.0f, w, 8.0f, body_dark);
            rbox(4.0f, 21.0f, w - 6.0f, 2.0f, pal.trim);
            rquad(16.0f, 15.0f, 28.0f, 4.0f, w - 18.0f, 4.0f, w - 8.0f, 15.0f, body_dark);
            rquad(20.0f, 14.0f, 29.0f, 6.0f, 46.0f, 6.0f, 46.0f, 14.0f, Color{22, 26, 48, 255});
            rquad(49.0f, 6.0f, w - 20.0f, 6.0f, w - 12.0f, 14.0f, 49.0f, 14.0f, Color{56, 86, 128, 210});
            rbox(0.0f, 18.0f, 7.0f, 4.0f, Color{255, 248, 178, 255});
            rbox(w - 4.0f, 18.0f, 4.0f, 5.0f, Color{255, 36, 72, 255});
            break;
        }
        }

        // Spinning 3-spoke wheels (direction matches traffic lane).
        const float wheel_angle = h.same_direction
                                      ? (road_scroll * 0.055f)
                                      : (-road_scroll * 0.095f * ((speed + TRAFFIC_EXTRA_SPEED) / std::max(1.0f, speed)));
        const float spoke_len = wheel_r - 2.0f;
        Vector2 spoke_off[3];
        for (int s = 0; s < 3; ++s) {
            const float a = wheel_angle + static_cast<float>(s) * (2.0f * PI / 3.0f);
            spoke_off[s] = Vector2{std::cos(a) * spoke_len, std::sin(a) * spoke_len};
        }
        for (float lx : {w1_x, w2_x}) {
            const float wx = px(lx);
            const float wy = r.y + hh - wheel_r + 2.5f;
            DrawCircleV(Vector2{wx, wy}, wheel_r + 2.0f, Color{10, 8, 18, 255});
            DrawCircleV(Vector2{wx, wy}, wheel_r, Color{22, 22, 30, 255});
            DrawCircleLinesV(Vector2{wx, wy}, wheel_r, pal.rim);
            for (int s = 0; s < 3; ++s) {
                DrawLineEx(Vector2{wx, wy},
                           Vector2{wx + spoke_off[s].x, wy + spoke_off[s].y},
                           1.5f, pal.trim);
            }
            DrawCircleV(Vector2{wx, wy}, 2.2f, pal.trim);
        }
        return;
    }

    // Industrial gantry legs with diagonal truss cross-bracing behind the board.
    const float leg_l = r.x + 14.0f;
    const float leg_r = r.x + r.w - 20.0f;
    const float leg_top = r.y + r.h;
    const Color truss_col = Color{48, 26, 74, 210};
    DrawRectangleRec(Rectangle{leg_l, leg_top, 6.0f, ROAD_Y - leg_top}, truss_col);
    DrawRectangleRec(Rectangle{leg_r, leg_top, 6.0f, ROAD_Y - leg_top}, truss_col);
    DrawLineEx(Vector2{leg_l + 3.0f, leg_top + 10.0f}, Vector2{leg_r + 3.0f, leg_top + 38.0f}, 1.5f,
               Color{78, 42, 114, 170});
    DrawLineEx(Vector2{leg_r + 3.0f, leg_top + 10.0f}, Vector2{leg_l + 3.0f, leg_top + 38.0f}, 1.5f,
               Color{78, 42, 114, 170});

    // Outer neon glow halo + crisp framed display screen.
    const Color border = h.hit ? Color{255, 86, 102, 255} : Color{255, 206, 68, 255};
    const Color glow = h.hit ? Color{255, 62, 82, 42} : Color{255, 198, 62, 42};
    DrawRectangleRec(Rectangle{r.x - 4.0f, r.y - 4.0f, r.w + 8.0f, r.h + 8.0f}, glow);
    DrawRectangleRec(Rectangle{r.x, r.y, r.w, r.h}, h.hit ? Color{86, 24, 52, 225} : Color{18, 12, 40, 248});

    // Subtle CRT scanlines inside the billboard screen.
    for (float sy = r.y + 6.0f; sy < r.y + r.h - 10.0f; sy += 6.0f) {
        DrawRectangleRec(Rectangle{r.x + 3.0f, sy - 0.5f, r.w - 6.0f, 1.0f},
                         Color{56, 232, 255, 18});
    }

    // Warning chevron strip along the bottom edge to telegraph overhead collision danger.
    const float strip_y = r.y + r.h - 9.0f;
    DrawRectangleRec(Rectangle{r.x + 2.0f, strip_y, r.w - 4.0f, 7.0f}, Color{36, 18, 24, 255});
    for (float cx = r.x + 4.0f; cx < r.x + r.w - 10.0f; cx += 14.0f) {
        draw_quad(Vector2{cx, strip_y + 7.0f}, Vector2{cx + 5.0f, strip_y},
                  Vector2{cx + 11.0f, strip_y}, Vector2{cx + 6.0f, strip_y + 7.0f},
                  h.hit ? Color{255, 86, 102, 210} : Color{255, 186, 48, 225});
    }

    DrawRectangleLinesEx(Rectangle{r.x, r.y, r.w, r.h}, 2.5f, border);

    const char* label = BILLBOARD_LABELS[static_cast<std::size_t>(h.label_index) % BILLBOARD_LABELS.size()];
    draw_centered_text(label, r.x + r.w * 0.5f, r.y + 22.0f, 16, Color{68, 244, 255, 255});
}

void draw_hud(const GameState& g) {
    // Health panel (top-left) with segmented bar.
    const Rectangle hp_panel{20.0f, 18.0f, 236.0f, 48.0f};
    DrawRectangleRounded(Rectangle{hp_panel.x + 3.0f, hp_panel.y + 3.0f, hp_panel.width, hp_panel.height},
                         0.22f, 6, Color{0, 0, 0, 95});
    DrawRectangleRounded(hp_panel, 0.22f, 6, Color{14, 10, 30, 220});
    DrawRectangleRoundedLinesEx(hp_panel, 0.22f, 6, 1.5f, Color{68, 244, 255, 140});

    const int max_hp = max_health_for_armor(g.profile.armor_level);
    char hp_buf[32];
    std::snprintf(hp_buf, sizeof(hp_buf), "HP  %d / %d", g.health, max_hp);
    DrawText(hp_buf, 34, 24, 14, Color{236, 244, 255, 255});

    constexpr int SEGMENTS = 10;
    const float hp_ratio = static_cast<float>(g.health) / static_cast<float>(std::max(1, max_hp));
    const Color hp_col = hp_ratio > 0.45f ? Color{56, 244, 186, 255}
                       : (hp_ratio > 0.25f ? Color{255, 198, 62, 255} : Color{255, 68, 104, 255});
    for (int s = 0; s < SEGMENTS; ++s) {
        const float sx = 34.0f + static_cast<float>(s) * 20.8f;
        DrawRectangleRec(Rectangle{sx, 43.0f, 17.5f, 11.0f}, Color{46, 22, 52, 255});
        const float seg_fill = std::clamp(hp_ratio * static_cast<float>(SEGMENTS) - static_cast<float>(s), 0.0f, 1.0f);
        if (seg_fill > 0.0f) {
            DrawRectangleRec(Rectangle{sx, 43.0f, 17.5f * seg_fill, 11.0f}, hp_col);
        }
    }

    // Score, multiplier, and currency panel (top-right).
    const Rectangle score_panel{VIRTUAL_W - 268.0f, 18.0f, 248.0f, 70.0f};
    DrawRectangleRounded(Rectangle{score_panel.x + 3.0f, score_panel.y + 3.0f, score_panel.width, score_panel.height},
                         0.18f, 6, Color{0, 0, 0, 95});
    DrawRectangleRounded(score_panel, 0.18f, 6, Color{14, 10, 30, 220});
    DrawRectangleRoundedLinesEx(score_panel, 0.18f, 6, 1.5f, Color{255, 68, 168, 150});

    char score_buf[48];
    std::snprintf(score_buf, sizeof(score_buf), "SCORE %lld", static_cast<long long>(g.score));
    DrawText(score_buf, static_cast<int>(score_panel.x + 16.0f), 25, 19, RAYWHITE);

    char mult_buf[32];
    std::snprintf(mult_buf, sizeof(mult_buf), "%.2fx", g.multiplier);
    DrawText(mult_buf, static_cast<int>(score_panel.x + 16.0f), 53, 21, Color{255, 206, 68, 255});
    if (g.profile.engine_level > 0) {
        char eng_buf[16];
        std::snprintf(eng_buf, sizeof(eng_buf), "ENG+%d", g.profile.engine_level);
        DrawText(eng_buf, static_cast<int>(score_panel.x + 86.0f), 58, 13, Color{255, 168, 68, 235});
    }

    const std::string cur = format_currency(g.profile.money);
    draw_coin_icon(VIRTUAL_W - 118.0f, 62.0f, 11.5f);
    DrawText(cur.c_str(), static_cast<int>(VIRTUAL_W - 100.0f), 53, 21, Color{255, 236, 156, 255});

    // Jump timer charge bar (bottom-left): cyan -> magenta -> amber near billboard height.
    const Rectangle jump_panel{20.0f, ROAD_Y + 60.0f, 252.0f, 34.0f};
    DrawRectangleRounded(jump_panel, 0.28f, 6, Color{14, 10, 30, 225});
    DrawRectangleRoundedLinesEx(jump_panel, 0.28f, 6, 1.5f, Color{68, 244, 255, 140});
    char jmp_lbl[16];
    if (g.profile.jump_level > 0) {
        std::snprintf(jmp_lbl, sizeof(jmp_lbl), "JMP+%d", g.profile.jump_level);
    } else {
        std::snprintf(jmp_lbl, sizeof(jmp_lbl), "JUMP");
    }
    DrawText(jmp_lbl, 31, static_cast<int>(ROAD_Y + 69.0f), 16, Color{68, 244, 255, 255});
    DrawRectangleRec(Rectangle{92.0f, ROAD_Y + 70.0f, 164.0f, 14.0f}, Color{42, 24, 64, 255});
    const Color bar_col = g.jump_bar_ratio < 0.50f
                              ? lerp_color(Color{68, 244, 255, 255}, Color{255, 58, 164, 255}, g.jump_bar_ratio * 2.0f)
                              : lerp_color(Color{255, 58, 164, 255}, Color{255, 198, 48, 255},
                                           (g.jump_bar_ratio - 0.50f) * 2.0f);
    DrawRectangleRec(Rectangle{92.0f, ROAD_Y + 70.0f, 164.0f * g.jump_bar_ratio, 14.0f}, bar_col);
    // Dynamic marker indicating approximate billboard-entry threshold (tightens with score and jump level).
    const float drop_t = (current_billboard_y(g.score) - BILLBOARD_Y_HIGH) /
                         std::max(1.0f, BILLBOARD_Y_LOW - BILLBOARD_Y_HIGH);
    const float lvl_shift = 0.032f * static_cast<float>(g.profile.jump_level);
    const float threshold = std::clamp(0.82f - 0.10f * std::clamp(drop_t, 0.0f, 1.0f) - lvl_shift, 0.45f, 0.85f);
    DrawRectangleRec(Rectangle{92.0f + 164.0f * threshold, ROAD_Y + 68.0f, 2.0f, 18.0f},
                     Color{255, 206, 68, 210});

    // Double-jump readiness pill when permanent or temporary 1-run bonus is active.
    const bool dj_active = has_active_double_jump(g);
    if (dj_active) {
        const bool is_temp = !g.profile.has_double_jump;
        const Rectangle dj_pill{284.0f, ROAD_Y + 60.0f, is_temp ? 132.0f : 112.0f, 34.0f};
        const bool ready = !g.double_jump_used;
        DrawRectangleRounded(dj_pill, 0.28f, 6, ready ? Color{14, 34, 48, 232} : Color{28, 16, 42, 210});
        const Color dj_border = ready
                                    ? (is_temp ? Color{255, 86, 186, 235} : Color{68, 244, 255, 235})
                                    : Color{118, 76, 146, 150};
        DrawRectangleRoundedLinesEx(dj_pill, 0.28f, 6, 1.5f, dj_border);
        draw_centered_text(is_temp ? "2X (1 RUN)" : "2X JUMP",
                           dj_pill.x + dj_pill.width * 0.5f, dj_pill.y + 9.0f, 16,
                           ready ? Color{118, 250, 255, 255} : Color{138, 108, 166, 175});
    }

    // Revive token readiness pill when held in inventory.
    if (g.profile.has_revive_token) {
        const float dj_w = (!g.profile.has_double_jump && g.run_has_double_jump) ? 144.0f : 124.0f;
        const float rx = dj_active ? (284.0f + dj_w) : 284.0f;
        const Rectangle rv_pill{rx, ROAD_Y + 60.0f, 114.0f, 34.0f};
        DrawRectangleRounded(rv_pill, 0.28f, 6, Color{16, 42, 34, 232});
        DrawRectangleRoundedLinesEx(rv_pill, 0.28f, 6, 1.5f, Color{72, 244, 186, 235});
        draw_centered_text("REVIVE x1", rv_pill.x + rv_pill.width * 0.5f, rv_pill.y + 9.0f, 16,
                           Color{156, 255, 218, 255});
    }

    // Brief celebratory banner right after a revive token saves the run.
    if (g_app.revive_banner_timer > 0.0f) {
        const float ratio = std::clamp(g_app.revive_banner_timer / 1.35f, 0.0f, 1.0f);
        const auto a = static_cast<unsigned char>(245.0f * std::min(1.0f, ratio * 2.0f));
        const Rectangle bn{VIRTUAL_W * 0.5f - 178.0f, 92.0f, 356.0f, 36.0f};
        DrawRectangleRounded(bn, 0.30f, 6, Color{12, 36, 30, static_cast<unsigned char>(220.0f * std::min(1.0f, ratio * 2.0f))});
        DrawRectangleRoundedLinesEx(bn, 0.30f, 6, 2.0f, Color{72, 244, 186, a});
        draw_centered_text("REVIVE TOKEN USED! FULL HP", VIRTUAL_W * 0.5f, 101.0f, 17,
                           Color{255, 236, 128, a});
    }

    // Clickable Nitro Boost HUD button when charges remain or boost is active.
    if (g.nitro_charges > 0 || g.nitro_timer > 0.0f) {
        const Rectangle nb = nitro_hud_button_rect();
        if (g.nitro_timer > 0.0f) {
            const float ratio = std::clamp(g.nitro_timer / NITRO_DURATION, 0.0f, 1.0f);
            DrawRectangleRounded(nb, 0.26f, 6, Color{34, 18, 48, 238});
            DrawRectangleRec(Rectangle{nb.x + 4.0f, nb.y + 4.0f, (nb.width - 8.0f) * ratio, nb.height - 8.0f},
                             Color{255, 142, 42, 215});
            DrawRectangleRoundedLinesEx(nb, 0.26f, 6, 2.0f, Color{255, 236, 118, 255});
            draw_centered_text("NITRO 2x!", nb.x + nb.width * 0.5f, nb.y + 10.0f, 17, RAYWHITE);
        } else {
            DrawRectangleRounded(nb, 0.26f, 6, Color{16, 28, 52, 235});
            DrawRectangleRoundedLinesEx(nb, 0.26f, 6, 1.8f, Color{68, 244, 255, 240});
            char n_buf[24];
            std::snprintf(n_buf, sizeof(n_buf), "NITRO x%d", g.nitro_charges);
            draw_centered_text(n_buf, nb.x + nb.width * 0.5f, nb.y + 6.0f, 16, Color{118, 250, 255, 255});
            draw_centered_text("[SHIFT / N]", nb.x + nb.width * 0.5f, nb.y + 23.0f, 10, Color{255, 206, 68, 220});
        }
    }

    // Bottom-right speedometer (km/h) & distance odometer (m / km).
    const Rectangle tel_panel{VIRTUAL_W - 252.0f, ROAD_Y + 56.0f, 232.0f, 38.0f};
    DrawRectangleRounded(Rectangle{tel_panel.x + 2.0f, tel_panel.y + 2.0f, tel_panel.width, tel_panel.height},
                         0.26f, 6, Color{0, 0, 0, 95});
    DrawRectangleRounded(tel_panel, 0.26f, 6, Color{14, 10, 30, 228});
    DrawRectangleRoundedLinesEx(tel_panel, 0.26f, 6, 1.5f, Color{255, 68, 168, 155});

    const float kmh = current_speed_kmh(g);
    const Color spd_col = kmh < 180.0f ? Color{72, 244, 255, 255}
                        : (kmh < 270.0f ? Color{255, 206, 68, 255} : Color{255, 72, 112, 255});
    char spd_buf[24];
    std::snprintf(spd_buf, sizeof(spd_buf), "%3d km/h", static_cast<int>(std::round(kmh)));
    DrawText(spd_buf, static_cast<int>(tel_panel.x + 14.0f), static_cast<int>(tel_panel.y + 10.0f), 19, spd_col);

    DrawRectangleRec(Rectangle{tel_panel.x + 126.0f, tel_panel.y + 8.0f, 1.5f, 22.0f},
                     Color{122, 92, 156, 185});

    const std::string dist_str = format_distance(g.distance_m);
    const int dist_w = MeasureText(dist_str.c_str(), 18);
    DrawText(dist_str.c_str(),
             static_cast<int>(tel_panel.x + tel_panel.width - 14.0f - static_cast<float>(dist_w)),
             static_cast<int>(tel_panel.y + 10.0f), 18, Color{236, 242, 255, 255});

    if (g.hit_flash_timer > 0.0f) {
        const auto alpha = static_cast<unsigned char>(155.0f * (g.hit_flash_timer / HIT_FLASH_DURATION));
        DrawRectangleLinesEx(Rectangle{0.0f, 0.0f, VIRTUAL_W, VIRTUAL_H}, 14.0f,
                             Color{255, 42, 82, alpha});
    }
}

void draw_menu_button(Rectangle btn, const char* label, Color base, Color hover, Color border, bool hovered,
                      int font_size = 34) {
    DrawRectangleRounded(Rectangle{btn.x, btn.y + 5.0f, btn.width, btn.height}, 0.22f, 8, Color{0, 0, 0, 120});
    DrawRectangleRounded(btn, 0.22f, 8, hovered ? hover : base);
    DrawRectangleRoundedLinesEx(btn, 0.22f, 8, hovered ? 3.5f : 2.5f,
                                hovered ? Color{255, 236, 120, 255} : border);
    draw_centered_text(label, btn.x + btn.width * 0.5f, btn.y + (btn.height - static_cast<float>(font_size)) * 0.5f,
                       font_size, RAYWHITE);
}

void draw_auto_buy_button(Rectangle btn, const char* title, bool enabled, bool hovered, bool compact,
                          Color on_base, Color on_hover, Color on_border) {
    const Color base = enabled ? on_base : Color{48, 28, 76, 255};
    const Color hover = enabled ? on_hover : Color{76, 46, 118, 255};
    const Color border = hovered ? Color{255, 236, 120, 255}
                                 : (enabled ? on_border : Color{136, 108, 172, 210});
    DrawRectangleRounded(Rectangle{btn.x, btn.y + 4.0f, btn.width, btn.height}, 0.22f, 8, Color{0, 0, 0, 120});
    DrawRectangleRounded(btn, 0.22f, 8, hovered ? hover : base);
    DrawRectangleRoundedLinesEx(btn, 0.22f, 8, hovered ? 3.0f : 2.2f, border);
    if (!compact) {
        draw_centered_text(title, btn.x + btn.width * 0.5f, btn.y + 8.0f, 15, RAYWHITE);
        draw_centered_text(enabled ? "ON" : "OFF",
                           btn.x + btn.width * 0.5f, btn.y + 28.0f, 16,
                           enabled ? Color{216, 255, 240, 255} : Color{190, 178, 214, 215});
    } else {
        char lbl[32];
        std::snprintf(lbl, sizeof(lbl), "%s: %s", title, enabled ? "ON" : "OFF");
        draw_centered_text(lbl, btn.x + btn.width * 0.5f, btn.y + 13.0f, 15, RAYWHITE);
    }
}

void draw_menu_buttons(bool start_hovered, bool shop_hovered,
                       bool auto_revive_hovered, bool auto_revive_enabled,
                       bool auto_nitro_hovered, bool auto_nitro_enabled,
                       bool settings_hovered) {
    draw_menu_button(start_button_rect(), "START",
                     Color{232, 30, 62, 255}, Color{255, 72, 102, 255},
                     Color{68, 244, 255, 255}, start_hovered);
    draw_menu_button(shop_button_rect(), "SHOP",
                     Color{28, 134, 152, 255}, Color{48, 186, 206, 255},
                     Color{255, 206, 68, 255}, shop_hovered);
    draw_auto_buy_button(auto_revive_button_rect(), "AUTO REVIVE", auto_revive_enabled, auto_revive_hovered, false,
                         Color{18, 124, 92, 255}, Color{32, 164, 124, 255}, Color{72, 244, 186, 255});
    draw_auto_buy_button(auto_nitro_button_rect(), "AUTO NITRO", auto_nitro_enabled, auto_nitro_hovered, false,
                         Color{16, 108, 146, 255}, Color{32, 148, 192, 255}, Color{72, 244, 255, 255});
    draw_menu_button(settings_button_rect(), "SETTINGS",
                     Color{58, 32, 92, 255}, Color{92, 52, 142, 255},
                     Color{68, 244, 255, 215}, settings_hovered, 20);
}

void draw_settings_toggle_row(Rectangle row, const char* title, const char* subtitle, bool is_muted, bool hovered) {
    const Color border = hovered ? Color{255, 236, 120, 255}
                                 : (is_muted ? Color{255, 72, 108, 195} : Color{68, 244, 255, 200});
    DrawRectangleRounded(row, 0.16f, 6, hovered ? Color{38, 28, 66, 255} : Color{28, 20, 50, 255});
    DrawRectangleRoundedLinesEx(row, 0.16f, 6, hovered ? 2.5f : 1.8f, border);

    DrawText(title, static_cast<int>(row.x + 20.0f), static_cast<int>(row.y + 11.0f), 21, RAYWHITE);
    DrawText(subtitle, static_cast<int>(row.x + 20.0f), static_cast<int>(row.y + 36.0f), 14,
             Color{174, 192, 224, 215});

    const Rectangle pill{row.x + row.width - 122.0f, row.y + 13.0f, 102.0f, 36.0f};
    const Color pill_bg = is_muted ? Color{96, 26, 46, 255} : Color{22, 124, 96, 255};
    const Color pill_border = is_muted ? Color{255, 86, 118, 255} : Color{72, 244, 210, 255};
    DrawRectangleRounded(pill, 0.32f, 6, pill_bg);
    DrawRectangleRoundedLinesEx(pill, 0.32f, 6, 1.8f, pill_border);
    draw_centered_text(is_muted ? "MUTED" : "ON",
                       pill.x + pill.width * 0.5f, pill.y + 9.0f, 18, RAYWHITE);
}

void draw_settings_overlay(const GameState& g, Vector2 hover_v, int kb_focus) {
    DrawRectangleRec(Rectangle{0.0f, 0.0f, VIRTUAL_W, VIRTUAL_H}, Color{10, 5, 24, 168});

    const Rectangle card{220.0f, 68.0f, 520.0f, 412.0f};
    DrawRectangleRounded(Rectangle{card.x + 4.0f, card.y + 5.0f, card.width, card.height}, 0.07f, 8, Color{0, 0, 0, 125});
    DrawRectangleRounded(card, 0.07f, 8, Color{20, 12, 42, 244});
    DrawRectangleRoundedLinesEx(card, 0.07f, 8, 2.5f, Color{68, 244, 255, 235});

    draw_centered_text("SETTINGS", VIRTUAL_W * 0.5f, 86.0f, 38, Color{255, 218, 86, 255});
    draw_centered_text("AUDIO & SAVE DATA", VIRTUAL_W * 0.5f, 130.0f, 18, Color{72, 244, 255, 255});

    const bool music_hi = point_in_rect(hover_v, settings_music_row_rect()) || kb_focus == 0;
    const bool sfx_hi = point_in_rect(hover_v, settings_sfx_row_rect()) || kb_focus == 1;
    draw_settings_toggle_row(settings_music_row_rect(), "MUSIC", "2060 Synthwave Soundtrack",
                             g.profile.music_muted, music_hi);
    draw_settings_toggle_row(settings_sfx_row_rect(), "SOUND EFFECTS", "Engine, Jumps, Crashes, UI",
                             g.profile.sfx_muted, sfx_hi);

    const Rectangle rrow = settings_reset_row_rect();
    const bool rhover = point_in_rect(hover_v, rrow) || kb_focus == 2;
    if (!g_app.settings_reset_confirm) {
        DrawRectangleRounded(rrow, 0.16f, 6, rhover ? Color{52, 24, 46, 255} : Color{36, 18, 38, 255});
        DrawRectangleRoundedLinesEx(rrow, 0.16f, 6, rhover ? 2.5f : 1.8f,
                                    rhover ? Color{255, 236, 120, 255} : Color{255, 96, 128, 200});
        DrawText("DELETE LOCAL SAVE", static_cast<int>(rrow.x + 20.0f), static_cast<int>(rrow.y + 11.0f), 20, RAYWHITE);
        DrawText("Clears save.dat, upgrades & age", static_cast<int>(rrow.x + 20.0f), static_cast<int>(rrow.y + 36.0f), 14,
                 Color{224, 178, 196, 215});
        const Rectangle pill{rrow.x + rrow.width - 122.0f, rrow.y + 13.0f, 102.0f, 36.0f};
        DrawRectangleRounded(pill, 0.32f, 6, Color{132, 32, 54, 255});
        DrawRectangleRoundedLinesEx(pill, 0.32f, 6, 1.8f, Color{255, 98, 128, 255});
        draw_centered_text("RESET", pill.x + pill.width * 0.5f, pill.y + 9.0f, 17, RAYWHITE);
    } else {
        DrawRectangleRounded(rrow, 0.16f, 6, Color{82, 22, 38, 255});
        DrawRectangleRoundedLinesEx(rrow, 0.16f, 6, rhover ? 3.0f : 2.5f,
                                    rhover ? Color{255, 236, 120, 255} : Color{255, 96, 96, 255});
        DrawText("CONFIRM RESET?", static_cast<int>(rrow.x + 20.0f), static_cast<int>(rrow.y + 11.0f), 20, Color{255, 236, 132, 255});
        DrawText("Activate again to erase all local data", static_cast<int>(rrow.x + 20.0f), static_cast<int>(rrow.y + 36.0f), 14,
                 Color{255, 208, 214, 235});
        const Rectangle pill{rrow.x + rrow.width - 122.0f, rrow.y + 13.0f, 102.0f, 36.0f};
        DrawRectangleRounded(pill, 0.32f, 6, Color{208, 36, 58, 255});
        DrawRectangleRoundedLinesEx(pill, 0.32f, 6, 2.0f, Color{255, 224, 118, 255});
        draw_centered_text("CONFIRM", pill.x + pill.width * 0.5f, pill.y + 9.0f, 16, RAYWHITE);
    }

    const bool back_hi = point_in_rect(hover_v, settings_back_rect()) || kb_focus == 3;
    draw_menu_button(settings_back_rect(), "BACK",
                     Color{74, 34, 96, 255}, Color{112, 54, 142, 255},
                     Color{255, 198, 48, 255}, back_hi, 26);
}

void draw_saloon_overlay(const GameState& g, bool start_hovered, bool shop_hovered,
                         bool auto_revive_hovered, bool auto_nitro_hovered, bool settings_hovered) {
    DrawRectangleRec(Rectangle{0.0f, 0.0f, VIRTUAL_W, VIRTUAL_H}, Color{12, 6, 26, 118});

    // Chromatic-offset retro title.
    draw_centered_text("AEROHOP 2060", VIRTUAL_W * 0.5f - 3.0f, 124.0f, 68, Color{255, 48, 138, 175});
    draw_centered_text("AEROHOP 2060", VIRTUAL_W * 0.5f + 3.0f, 128.0f, 68, Color{56, 238, 255, 165});
    draw_centered_text("AEROHOP 2060", VIRTUAL_W * 0.5f, 126.0f, 68, Color{255, 224, 96, 255});

    draw_centered_text("NEW YORK -> LONDON  //  CITY", VIRTUAL_W * 0.5f, 208.0f, 22,
                       Color{72, 244, 255, 255});

    // Dark-glass bank pill.
    const std::string cur = format_currency(g.profile.money);
    const int cur_w = MeasureText(cur.c_str(), 26);
    const float pill_w = static_cast<float>(cur_w) + 64.0f;
    const Rectangle pill{VIRTUAL_W * 0.5f - pill_w * 0.5f, 262.0f, pill_w, 46.0f};
    DrawRectangleRounded(pill, 0.35f, 6, Color{14, 10, 30, 220});
    DrawRectangleRoundedLinesEx(pill, 0.35f, 6, 1.5f, Color{255, 206, 68, 190});
    draw_coin_icon(pill.x + 26.0f, pill.y + 23.0f, 12.0f);
    DrawText(cur.c_str(), static_cast<int>(pill.x + 48.0f), static_cast<int>(pill.y + 10.0f), 26, RAYWHITE);

    if (g.profile.temp_double_jump && !g.profile.has_double_jump) {
        const Rectangle bonus_pill{VIRTUAL_W * 0.5f - 156.0f, 312.0f, 312.0f, 24.0f};
        DrawRectangleRounded(bonus_pill, 0.35f, 6, Color{34, 14, 52, 230});
        DrawRectangleRoundedLinesEx(bonus_pill, 0.35f, 6, 1.4f, Color{72, 244, 255, 225});
        draw_centered_text("NEXT RUN BONUS: 2X JUMP", VIRTUAL_W * 0.5f, 316.0f, 14, Color{118, 250, 255, 255});
    }

    draw_menu_buttons(start_hovered, shop_hovered,
                      auto_revive_hovered, g.profile.auto_buy_revive,
                      auto_nitro_hovered, g.profile.auto_buy_nitro,
                      settings_hovered);
}

void spawn_chest_win_fx() {
    const float cx = VIRTUAL_W * 0.5f;
    const float cy = 224.0f;
    for (int i = 0; i < 28; ++i) {
        const float angle = -PI * 0.08f - fx_rand01() * PI * 0.84f;
        const float speed = 95.0f + fx_rand01() * 225.0f;
        Particle p{};
        p.x = cx + (fx_rand01() - 0.5f) * 34.0f;
        p.y = cy + (fx_rand01() - 0.5f) * 20.0f;
        p.vx = std::cos(angle) * speed;
        p.vy = std::sin(angle) * speed - 40.0f;
        p.max_life = 0.48f + fx_rand01() * 0.42f;
        p.life = p.max_life;
        p.size = 2.6f + fx_rand01() * 2.2f;
        p.col = (i % 3 == 0) ? Color{72, 244, 255, 255}
                             : ((i % 2 == 0) ? Color{255, 218, 78, 255} : Color{255, 118, 186, 255});
        p.smoke = false;
        g_app.particles.push_back(p);
    }
}

void draw_broken_overlay(const GameState& g, Rectangle dest, bool start_hovered, bool shop_hovered,
                         bool auto_revive_hovered, bool auto_nitro_hovered, bool settings_hovered) {
    DrawRectangleRec(Rectangle{0.0f, 0.0f, VIRTUAL_W, VIRTUAL_H}, Color{10, 5, 22, 186});

    const Rectangle card{196.0f, 34.0f, 568.0f, 288.0f};
    DrawRectangleRounded(Rectangle{card.x + 4.0f, card.y + 5.0f, card.width, card.height}, 0.06f, 8, Color{0, 0, 0, 125});
    DrawRectangleRounded(card, 0.06f, 8, Color{20, 12, 42, 244});
    DrawRectangleRoundedLinesEx(card, 0.06f, 8, 2.5f, Color{255, 52, 138, 255});

    draw_centered_text("CAR BROKEN", VIRTUAL_W * 0.5f - 2.0f, 50.0f, 40, Color{255, 48, 112, 140});
    draw_centered_text("CAR BROKEN", VIRTUAL_W * 0.5f, 48.0f, 40, Color{255, 112, 138, 255});

    char summary[96];
    std::snprintf(summary, sizeof(summary), "SCORE %lld   |   BEST %lld",
                  static_cast<long long>(g.score), static_cast<long long>(g.profile.best_score));
    draw_centered_text(summary, VIRTUAL_W * 0.5f, 98.0f, 19, RAYWHITE);

    const std::string dist_str = format_distance(g.distance_m);
    std::snprintf(summary, sizeof(summary), "TIME %.1fs   |   %s   |   %.2fx",
                  g.elapsed_sec, dist_str.c_str(), g.multiplier);
    draw_centered_text(summary, VIRTUAL_W * 0.5f, 124.0f, 17, Color{72, 244, 255, 255});

    draw_centered_text(g.last_chest.tier_name.c_str(), VIRTUAL_W * 0.5f, 152.0f, 20,
                       Color{255, 206, 68, 255});

    // Horizontal prize wheelspin reel clipped strictly inside the reel viewport.
    const Rectangle reel{232.0f, 180.0f, 496.0f, 76.0f};
    DrawRectangleRounded(reel, 0.14f, 6, Color{12, 8, 26, 255});

    const float slot_pos = current_wheel_slot_pos(g);
    const float reel_cx = reel.x + reel.width * 0.5f;

    const float scale = dest.width / VIRTUAL_W;
    const int sc_x = static_cast<int>(dest.x + reel.x * scale);
    const int sc_y = static_cast<int>(dest.y + reel.y * scale);
    const int sc_w = std::max(1, static_cast<int>(reel.width * scale));
    const int sc_h = std::max(1, static_cast<int>(reel.height * scale));
    BeginScissorMode(sc_x, sc_y, sc_w, sc_h);

    const std::int64_t span = std::max<std::int64_t>(1, g.last_wheel.max_reward - g.last_wheel.min_reward);
    const int total_slots = static_cast<int>(g.last_wheel.slots.size());
    for (int i = 0; i < total_slots; ++i) {
        const float tx = reel_cx + (static_cast<float>(i) - slot_pos) * WHEEL_STRIDE - WHEEL_SLOT_W * 0.5f;
        if (tx + WHEEL_SLOT_W < reel.x - 4.0f || tx > reel.x + reel.width + 4.0f) {
            continue;
        }
        const WheelSlot& slot = g.last_wheel.slots[static_cast<std::size_t>(i)];
        const bool is_winner = g_app.wheel_finished && i == g.last_wheel.winner_index;
        const Rectangle tile{tx, reel.y + 8.0f, WHEEL_SLOT_W, reel.height - 16.0f};

        Color bg = Color{22, 34, 62, 255};
        Color border = Color{68, 224, 255, 220};
        Color txt = Color{186, 246, 255, 255};

        if (slot.kind == WheelRewardKind::ReviveToken) {
            bg = Color{16, 48, 36, 255};
            border = Color{255, 212, 68, 255};
            txt = Color{132, 255, 214, 255};
        } else if (slot.kind == WheelRewardKind::TempDoubleJump) {
            bg = Color{52, 16, 66, 255};
            border = Color{72, 244, 255, 255};
            txt = Color{255, 198, 246, 255};
        } else if (slot.kind == WheelRewardKind::BonusMoney) {
            bg = Color{68, 44, 14, 255};
            border = Color{255, 224, 78, 255};
            txt = Color{255, 240, 148, 255};
        } else {
            const float rel = static_cast<float>(slot.money - g.last_wheel.min_reward) / static_cast<float>(span);
            if (rel >= 0.80f) {
                bg = Color{64, 42, 16, 255};
                border = Color{255, 212, 68, 255};
                txt = Color{255, 236, 132, 255};
            } else if (rel >= 0.45f) {
                bg = Color{52, 20, 62, 255};
                border = Color{255, 72, 178, 235};
                txt = Color{255, 198, 234, 255};
            }
        }

        DrawRectangleRounded(tile, 0.16f, 6, bg);
        if (is_winner) {
            const float pulse = 0.55f + 0.45f * std::sin(g_app.anim_time * 10.0f);
            const auto glow_a = static_cast<unsigned char>(55.0f * pulse);
            DrawRectangleRounded(tile, 0.16f, 6, Color{255, 218, 86, glow_a});
            DrawRectangleRoundedLinesEx(tile, 0.16f, 6, 3.0f, Color{255, 236, 118, 255});
        } else {
            DrawRectangleRoundedLinesEx(tile, 0.16f, 6, 2.0f, border);
        }

        if (slot.kind == WheelRewardKind::ReviveToken) {
            DrawRectangleRec(Rectangle{tile.x + 14.0f, tile.y + 18.0f, 5.0f, 22.0f}, Color{72, 244, 186, 255});
            DrawRectangleRec(Rectangle{tile.x + 6.0f, tile.y + 26.5f, 21.0f, 5.0f}, Color{72, 244, 186, 255});
            draw_centered_text("REVIVE", tile.x + tile.width * 0.5f + 12.0f, tile.y + 14.0f, 15, txt);
            draw_centered_text("TOKEN", tile.x + tile.width * 0.5f + 12.0f, tile.y + 33.0f, 14, Color{255, 224, 96, 255});
        } else if (slot.kind == WheelRewardKind::TempDoubleJump) {
            draw_centered_text("2X JUMP", tile.x + tile.width * 0.5f, tile.y + 14.0f, 16, Color{118, 250, 255, 255});
            draw_centered_text("1 RUN", tile.x + tile.width * 0.5f, tile.y + 34.0f, 14, txt);
        } else if (slot.kind == WheelRewardKind::BonusMoney) {
            const std::string val_str = "+" + format_currency(slot.money);
            draw_centered_text(val_str.c_str(), tile.x + tile.width * 0.5f, tile.y + 12.0f, 18, txt);
            draw_centered_text("BONUS", tile.x + tile.width * 0.5f, tile.y + 34.0f, 13, Color{72, 244, 255, 255});
        } else {
            const std::string val_str = format_currency(slot.money);
            draw_coin_icon(tile.x + 20.0f, tile.y + tile.height * 0.5f, 8.5f);
            draw_centered_text(val_str.c_str(), tile.x + tile.width * 0.5f + 9.0f,
                               tile.y + tile.height * 0.5f - 10.0f, 20, txt);
        }
    }

    // Left / right edge fade bars inside the reel viewport.
    DrawRectangleGradientH(static_cast<int>(reel.x), static_cast<int>(reel.y), 46, static_cast<int>(reel.height),
                           Color{12, 8, 26, 220}, Color{12, 8, 26, 0});
    DrawRectangleGradientH(static_cast<int>(reel.x + reel.width - 46.0f), static_cast<int>(reel.y), 46, static_cast<int>(reel.height),
                           Color{12, 8, 26, 0}, Color{12, 8, 26, 220});

    // Restore main letterbox scissor.
    BeginScissorMode(static_cast<int>(dest.x), static_cast<int>(dest.y),
                     static_cast<int>(dest.width), static_cast<int>(dest.height));

    // Bright neon reel frame and golden top/bottom pointers.
    DrawRectangleRoundedLinesEx(reel, 0.14f, 6, 2.5f,
                                g_app.wheel_win_flash > 0.0f ? Color{255, 236, 118, 255} : Color{68, 244, 255, 225});
    DrawLineEx(Vector2{reel_cx, reel.y + 1.0f}, Vector2{reel_cx, reel.y + reel.height - 1.0f}, 1.5f,
               Color{255, 218, 78, 95});
    draw_tri(Vector2{reel_cx - 10.0f, reel.y - 6.0f}, Vector2{reel_cx + 10.0f, reel.y - 6.0f},
             Vector2{reel_cx, reel.y + 8.0f}, Color{255, 212, 68, 255});
    draw_tri(Vector2{reel_cx - 10.0f, reel.y + reel.height + 6.0f}, Vector2{reel_cx + 10.0f, reel.y + reel.height + 6.0f},
             Vector2{reel_cx, reel.y + reel.height - 8.0f}, Color{255, 212, 68, 255});

    // Reward / bank readout below the reel.
    if (g_app.wheel_active) {
        char text_buf[96];
        std::snprintf(text_buf, sizeof(text_buf), "SPINNING...  (SPACE / TAP REEL TO SKIP)  |  BANK %s",
                      format_currency(g_app.wheel_bank_before).c_str());
        draw_centered_text(text_buf, VIRTUAL_W * 0.5f, 274.0f, 16, Color{118, 244, 255, 235});
    } else if (g.last_chest.kind == WheelRewardKind::ReviveToken) {
        draw_centered_text("RARE DROP! WON REVIVE TOKEN (1/1 READY)", VIRTUAL_W * 0.5f, 273.0f, 18,
                           Color{118, 255, 214, 255});
    } else if (g.last_chest.kind == WheelRewardKind::TempDoubleJump) {
        draw_centered_text("BONUS! DOUBLE JUMP UNLOCKED FOR NEXT RUN", VIRTUAL_W * 0.5f, 273.0f, 18,
                           Color{118, 250, 255, 255});
    } else if (g.last_chest.kind == WheelRewardKind::BonusMoney) {
        char text_buf[96];
        std::snprintf(text_buf, sizeof(text_buf), "+%s BONUS!   (BANK %s)",
                      format_currency(g.last_chest.money).c_str(),
                      format_currency(g.profile.money).c_str());
        draw_centered_text(text_buf, VIRTUAL_W * 0.5f, 272.0f, 21,
                           Color{255, 236, 128, 255});
    } else {
        char text_buf[96];
        std::snprintf(text_buf, sizeof(text_buf), "+%s   (BANK %s)",
                      format_currency(g.last_chest.money).c_str(),
                      format_currency(g.profile.money).c_str());
        draw_centered_text(text_buf, VIRTUAL_W * 0.5f, 272.0f, 22,
                           g_app.wheel_win_flash > 0.0f ? Color{255, 236, 128, 255} : RAYWHITE);
    }

    draw_menu_buttons(start_hovered, shop_hovered,
                      auto_revive_hovered, g.profile.auto_buy_revive,
                      auto_nitro_hovered, g.profile.auto_buy_nitro,
                      settings_hovered);
    draw_particles();
}

Rectangle age_minus5_rect() { return Rectangle{262.0f, 276.0f, 88.0f, 44.0f}; }
Rectangle age_minus1_rect() { return Rectangle{364.0f, 276.0f, 88.0f, 44.0f}; }
Rectangle age_plus1_rect()  { return Rectangle{508.0f, 276.0f, 88.0f, 44.0f}; }
Rectangle age_plus5_rect()  { return Rectangle{610.0f, 276.0f, 88.0f, 44.0f}; }
Rectangle age_confirm_rect() { return Rectangle{320.0f, 344.0f, 320.0f, 64.0f}; }
Rectangle broken_reel_rect() { return Rectangle{232.0f, 180.0f, 496.0f, 76.0f}; }

void draw_age_prompt_overlay(int age_value, Vector2 hover_v) {
    DrawRectangleRec(Rectangle{0.0f, 0.0f, VIRTUAL_W, VIRTUAL_H}, Color{10, 5, 24, 168});

    const Rectangle card{220.0f, 104.0f, 520.0f, 348.0f};
    DrawRectangleRounded(Rectangle{card.x + 4.0f, card.y + 5.0f, card.width, card.height}, 0.07f, 8, Color{0, 0, 0, 125});
    DrawRectangleRounded(card, 0.07f, 8, Color{20, 12, 42, 244});
    DrawRectangleRoundedLinesEx(card, 0.07f, 8, 2.5f, Color{68, 244, 255, 235});

    draw_centered_text("AEROHOP 2060", VIRTUAL_W * 0.5f, 122.0f, 28, Color{255, 218, 86, 255});
    draw_centered_text("HOW OLD ARE YOU?", VIRTUAL_W * 0.5f, 158.0f, 22, Color{72, 244, 255, 255});

    const Rectangle display{380.0f, 196.0f, 200.0f, 56.0f};
    DrawRectangleRounded(display, 0.22f, 6, Color{12, 8, 26, 255});
    DrawRectangleRoundedLinesEx(display, 0.22f, 6, 2.0f, Color{255, 68, 168, 225});
    const std::string age_str = (age_value >= MIN_PLAYER_AGE && age_value <= MAX_PLAYER_AGE)
                                    ? std::to_string(age_value)
                                    : "--";
    draw_centered_text(age_str.c_str(), display.x + display.width * 0.5f, display.y + 10.0f, 38, RAYWHITE);
    draw_centered_text("TYPE AGE OR USE BUTTONS", VIRTUAL_W * 0.5f, 256.0f, 12, Color{178, 194, 224, 215});

    draw_menu_button(age_minus5_rect(), "-5", Color{44, 26, 74, 255}, Color{72, 44, 118, 255},
                     Color{68, 244, 255, 215}, point_in_rect(hover_v, age_minus5_rect()), 22);
    draw_menu_button(age_minus1_rect(), "-1", Color{44, 26, 74, 255}, Color{72, 44, 118, 255},
                     Color{68, 244, 255, 215}, point_in_rect(hover_v, age_minus1_rect()), 22);
    draw_menu_button(age_plus1_rect(), "+1", Color{44, 26, 74, 255}, Color{72, 44, 118, 255},
                     Color{255, 206, 68, 215}, point_in_rect(hover_v, age_plus1_rect()), 22);
    draw_menu_button(age_plus5_rect(), "+5", Color{44, 26, 74, 255}, Color{72, 44, 118, 255},
                     Color{255, 206, 68, 215}, point_in_rect(hover_v, age_plus5_rect()), 22);

    const bool valid = age_value >= MIN_PLAYER_AGE && age_value <= MAX_PLAYER_AGE;
    if (valid) {
        draw_menu_button(age_confirm_rect(), "CONTINUE",
                         Color{28, 168, 118, 255}, Color{48, 214, 154, 255},
                         Color{68, 244, 255, 255}, point_in_rect(hover_v, age_confirm_rect()), 28);
    } else {
        const Rectangle cbtn = age_confirm_rect();
        DrawRectangleRounded(cbtn, 0.22f, 8, Color{48, 34, 58, 215});
        DrawRectangleRoundedLinesEx(cbtn, 0.22f, 8, 1.5f, Color{128, 92, 134, 170});
        draw_centered_text("ENTER AGE", cbtn.x + cbtn.width * 0.5f, cbtn.y + 18.0f, 24, Color{168, 146, 182, 210});
    }
    draw_centered_text("Local profile only (never sent online). Erase anytime in Settings.",
                       VIRTUAL_W * 0.5f, 422.0f, 13, Color{164, 186, 218, 225});
}

void finish_wheelspin() {
    if (!g_app.wheel_active) {
        return;
    }
    g_app.wheel_active = false;
    g_app.wheel_finished = true;
    g_app.wheel_win_flash = 0.85f;
    g_app.audio.play(SfxId::ChestReward, 0.52f, chest_pitch_for_tier(g_app.game.last_chest.tier_name));
    spawn_chest_win_fx();
}

void draw_workshop_hero_car(const GameState& g, float x, float y) {
    // Dedicated full-size 2060 supercar (356 x 124 px) for authentic mechanic-bay proportions.
    const float w = SHOP_HERO_W;
    const float h = SHOP_HERO_H;
    const float rear_wx = x + 78.0f;
    const float front_wx = x + 282.0f;
    const float wheel_y = y + h - 28.0f;
    const float wheel_r = 30.0f;

    // Steel underbody chassis visible when elevated on the 2-post lift.
    DrawRectangleRec(Rectangle{x + 28.0f, y + h - 32.0f, w - 58.0f, 12.0f}, Color{24, 24, 34, 255});

    // Optional Double Jump Kit: 4 machined under-chassis thruster pods with cyan LEDs.
    if (g.profile.has_double_jump) {
        for (float ox : SHOP_POD_OFFSETS) {
            const float px = x + ox;
            DrawRectangleRec(Rectangle{px - 10.0f, y + h - 24.0f, 20.0f, 10.0f}, Color{72, 78, 96, 255});
            DrawRectangleLinesEx(Rectangle{px - 10.0f, y + h - 24.0f, 20.0f, 10.0f}, 1.2f, Color{156, 172, 198, 220});
            DrawRectangleRec(Rectangle{px - 7.0f, y + h - 16.0f, 14.0f, 3.5f}, Color{72, 248, 255, 255});
        }
    }

    // Optional Chassis Armor Plating (titanium/cyan Lv 1-2, gold-trimmed Lv 3 MAX).
    if (g.profile.armor_level > 0) {
        const Color armor_trim = (g.profile.armor_level >= MAX_ARMOR_LEVEL)
                                     ? Color{255, 212, 68, 255}
                                     : Color{72, 244, 255, 235};
        // Side-skirt reinforced armor bar between wheel arches.
        DrawRectangleRec(Rectangle{x + 112.0f, y + 84.0f, 134.0f, 12.0f}, Color{54, 62, 78, 255});
        DrawLineEx(Vector2{x + 112.0f, y + 84.0f}, Vector2{x + 246.0f, y + 84.0f}, 2.0f, armor_trim);
        // Front bumper bash bar.
        DrawRectangleRec(Rectangle{x + w - 12.0f, y + 72.0f, 18.0f, 18.0f}, Color{62, 70, 88, 255});
        DrawRectangleLinesEx(Rectangle{x + w - 12.0f, y + 72.0f, 18.0f, 18.0f}, 1.5f, armor_trim);
    }

    // Twin-strut carbon rear wing spoiler.
    DrawRectangleRec(Rectangle{x + 14.0f, y + 26.0f, 8.0f, 26.0f}, Color{28, 26, 38, 255});
    DrawRectangleRec(Rectangle{x + 30.0f, y + 26.0f, 7.0f, 26.0f}, Color{28, 26, 38, 255});
    draw_quad(Vector2{x - 8.0f, y + 18.0f}, Vector2{x + 44.0f, y + 16.0f},
              Vector2{x + 40.0f, y + 26.0f}, Vector2{x - 10.0f, y + 28.0f}, Color{36, 36, 52, 255});
    DrawLineEx(Vector2{x - 8.0f, y + 18.0f}, Vector2{x + 44.0f, y + 16.0f}, 2.0f, Color{72, 244, 255, 245});

    // Main sculpted scarlet coupe body.
    draw_quad(Vector2{x + 6.0f, y + 50.0f}, Vector2{x + 284.0f, y + 48.0f},
              Vector2{x + w - 4.0f, y + 72.0f}, Vector2{x + 4.0f, y + 88.0f}, Color{226, 26, 44, 255});
    // Glossy upper shoulder highlight.
    draw_quad(Vector2{x + 10.0f, y + 50.0f}, Vector2{x + 284.0f, y + 48.0f},
              Vector2{x + 312.0f, y + 56.0f}, Vector2{x + 8.0f, y + 58.0f}, Color{255, 86, 98, 210});
    // Shaded lower skirt / rocker panel.
    draw_quad(Vector2{x + 4.0f, y + 80.0f}, Vector2{x + w - 4.0f, y + 76.0f},
              Vector2{x + w - 2.0f, y + 96.0f}, Vector2{x + 8.0f, y + 96.0f}, Color{138, 14, 24, 255});
    // Front aerodynamic splitter & intake.
    DrawRectangleRec(Rectangle{x + w - 18.0f, y + 90.0f, 22.0f, 6.0f}, Color{32, 32, 46, 255});
    DrawLineEx(Vector2{x + w - 18.0f, y + 90.0f}, Vector2{x + w + 4.0f, y + 90.0f}, 1.5f, Color{72, 244, 255, 220});
    DrawRectangleRec(Rectangle{x + w - 22.0f, y + 74.0f, 18.0f, 12.0f}, Color{18, 14, 24, 255});

    // Crisp cyan beltline accent stripe.
    DrawLineEx(Vector2{x + 10.0f, y + 66.0f}, Vector2{x + w - 20.0f, y + 64.0f}, 2.2f, Color{68, 244, 255, 225});

    // Rear engine bay louver vents (highlighted when Engine Tuning is upgraded).
    const Color eng_glow = g.profile.engine_level >= MAX_ENGINE_LEVEL
                               ? Color{255, 212, 68, 255}
                               : Color{72, 244, 255, 235};
    for (int i = 0; i < 4; ++i) {
        const float lx = x + 48.0f + static_cast<float>(i) * 14.0f;
        DrawLineEx(Vector2{lx, y + 48.0f}, Vector2{lx + 10.0f, y + 42.0f},
                   g.profile.engine_level > 0 ? 2.8f : 2.0f,
                   g.profile.engine_level > 0 ? eng_glow : Color{24, 18, 30, 220});
    }
    if (g.profile.engine_level > 0) {
        // Upgraded twin rear exhaust tailpipes.
        DrawRectangleRec(Rectangle{x - 6.0f, y + 84.0f, 14.0f, 6.0f}, Color{84, 92, 112, 255});
        DrawRectangleRec(Rectangle{x - 8.0f, y + 85.0f, 4.0f, 4.0f}, eng_glow);
    }

    // Deep side air-intake scoop with metallic slat.
    draw_quad(Vector2{x + 126.0f, y + 60.0f}, Vector2{x + 162.0f, y + 64.0f},
              Vector2{x + 158.0f, y + 84.0f}, Vector2{x + 122.0f, y + 82.0f}, Color{24, 16, 28, 235});
    DrawLineEx(Vector2{x + 128.0f, y + 72.0f}, Vector2{x + 158.0f, y + 73.0f}, 2.0f, Color{108, 114, 134, 210});

    // Door seam and flush handle.
    DrawLineEx(Vector2{x + 168.0f, y + 52.0f}, Vector2{x + 162.0f, y + 92.0f}, 1.5f, Color{88, 10, 18, 220});
    DrawLineEx(Vector2{x + 244.0f, y + 50.0f}, Vector2{x + 248.0f, y + 92.0f}, 1.5f, Color{88, 10, 18, 220});
    DrawRectangleRec(Rectangle{x + 176.0f, y + 59.0f, 16.0f, 3.5f}, Color{42, 34, 48, 255});

    // Cabin greenhouse with A/B/C pillars, bucket seat & rollbar silhouette, and angled reflections.
    draw_quad(Vector2{x + 70.0f, y + 50.0f}, Vector2{x + 126.0f, y + 8.0f},
              Vector2{x + 210.0f, y + 8.0f}, Vector2{x + 268.0f, y + 49.0f}, Color{20, 20, 38, 255});
    DrawLineEx(Vector2{x + 126.0f, y + 8.0f}, Vector2{x + 210.0f, y + 8.0f}, 4.0f, Color{226, 26, 44, 255});
    // Rear & front tinted glass panes.
    draw_quad(Vector2{x + 88.0f, y + 48.0f}, Vector2{x + 132.0f, y + 14.0f},
              Vector2{x + 174.0f, y + 14.0f}, Vector2{x + 170.0f, y + 48.0f}, Color{36, 128, 168, 210});
    draw_quad(Vector2{x + 179.0f, y + 14.0f}, Vector2{x + 207.0f, y + 14.0f},
              Vector2{x + 256.0f, y + 48.0f}, Vector2{x + 176.0f, y + 48.0f}, Color{46, 152, 196, 215});
    // Interior bucket seat & rollbar silhouette.
    draw_quad(Vector2{x + 150.0f, y + 26.0f}, Vector2{x + 162.0f, y + 26.0f},
              Vector2{x + 166.0f, y + 48.0f}, Vector2{x + 146.0f, y + 48.0f}, Color{16, 14, 28, 220});
    DrawLineEx(Vector2{x + 134.0f, y + 15.0f}, Vector2{x + 144.0f, y + 48.0f}, 2.5f, Color{186, 198, 218, 165});
    // Diagonal specular glass reflections.
    draw_quad(Vector2{x + 190.0f, y + 15.0f}, Vector2{x + 200.0f, y + 15.0f},
              Vector2{x + 226.0f, y + 47.0f}, Vector2{x + 214.0f, y + 47.0f}, Color{196, 248, 255, 115});
    draw_quad(Vector2{x + 114.0f, y + 47.0f}, Vector2{x + 136.0f, y + 15.0f},
              Vector2{x + 144.0f, y + 15.0f}, Vector2{x + 124.0f, y + 47.0f}, Color{196, 248, 255, 95});

    // LED headlight & taillight bars.
    DrawRectangleRec(Rectangle{x + w - 28.0f, y + 58.0f, 22.0f, 7.0f}, Color{255, 248, 182, 255});
    DrawRectangleRec(Rectangle{x + 4.0f, y + 56.0f, 14.0f, 10.0f}, Color{255, 28, 48, 255});

    // Wheel arches, tucked coilover suspension upgrades, brake calipers, and 5-spoke alloys.
    for (float wx : {rear_wx, front_wx}) {
        DrawCircleV(Vector2{wx, wheel_y}, wheel_r + 6.0f, Color{14, 12, 22, 255});
        if (g.profile.jump_level > 0) {
            // Coilover spring tucked neatly inside the dark wheel-arch recess (never poking over paint).
            const Color spring_col = g.profile.jump_level >= MAX_JUMP_LEVEL
                                         ? Color{255, 206, 68, 255}
                                         : Color{72, 244, 255, 245};
            DrawRectangleRec(Rectangle{wx - 3.5f, wheel_y - wheel_r - 3.0f, 7.0f, 14.0f}, Color{46, 50, 66, 255});
            for (int c = 0; c < 3; ++c) {
                const float cy = wheel_y - wheel_r - 1.0f + static_cast<float>(c) * 3.5f;
                DrawLineEx(Vector2{wx - 5.0f, cy}, Vector2{wx + 5.0f, cy + 1.5f}, 1.8f, spring_col);
            }
        }
        // Tyre rubber.
        DrawCircleV(Vector2{wx, wheel_y}, wheel_r, Color{20, 20, 28, 255});
        DrawCircleLinesV(Vector2{wx, wheel_y}, wheel_r, Color{56, 56, 72, 255});
        // Rim outer barrel + cyan lip.
        DrawCircleV(Vector2{wx, wheel_y}, wheel_r - 8.5f, Color{38, 42, 56, 255});
        DrawCircleLinesV(Vector2{wx, wheel_y}, wheel_r - 8.5f, Color{72, 244, 255, 235});
        // Brake rotor & red caliper visible behind spokes.
        DrawCircleV(Vector2{wx, wheel_y}, wheel_r - 12.5f, Color{138, 146, 162, 210});
        DrawRectangleRec(Rectangle{wx - 15.0f, wheel_y - 9.0f, 7.0f, 14.0f}, Color{226, 26, 44, 245});
        // 5-spoke dark-gunmetal alloy spokes.
        for (int s = 0; s < 5; ++s) {
            const float a = static_cast<float>(s) * (2.0f * PI / 5.0f) - 0.3f;
            DrawLineEx(Vector2{wx, wheel_y},
                       Vector2{wx + std::cos(a) * (wheel_r - 9.0f), wheel_y + std::sin(a) * (wheel_r - 9.0f)},
                       4.5f, Color{62, 68, 86, 255});
        }
        // Centre hub cap.
        DrawCircleV(Vector2{wx, wheel_y}, 6.0f, Color{24, 26, 36, 255});
        DrawCircleV(Vector2{wx, wheel_y}, 2.8f, Color{255, 206, 78, 255});
    }
}

void spawn_revive_fx(float car_x, float car_y) {
    const float cx = car_x + CAR_W * 0.5f;
    const float cy = car_y + CAR_H * 0.5f;
    for (int i = 0; i < 24; ++i) {
        const float angle = (2.0f * PI * static_cast<float>(i)) / 24.0f;
        const float speed = 90.0f + fx_rand01() * 160.0f;
        Particle p{};
        p.x = cx;
        p.y = cy;
        p.vx = std::cos(angle) * speed;
        p.vy = std::sin(angle) * speed;
        p.max_life = 0.42f + fx_rand01() * 0.28f;
        p.life = p.max_life;
        p.size = 2.6f + fx_rand01() * 1.8f;
        p.col = (i % 2 == 0) ? Color{72, 244, 186, 255} : Color{255, 228, 98, 255};
        p.smoke = false;
        g_app.particles.push_back(p);
    }
}

void spawn_nitro_fx(float car_x, float car_y, float road_speed) {
    const float nx = car_x - 2.0f;
    const float ny = car_y + CAR_H * 0.62f;
    for (int i = 0; i < 20; ++i) {
        Particle p{};
        p.x = nx;
        p.y = ny + (fx_rand01() - 0.5f) * 14.0f;
        p.vx = -road_speed * (0.45f + fx_rand01() * 0.35f) - 120.0f;
        p.vy = (fx_rand01() - 0.5f) * 120.0f;
        p.max_life = 0.24f + fx_rand01() * 0.20f;
        p.life = p.max_life;
        p.size = 2.6f + fx_rand01() * 2.0f;
        p.col = (i % 2 == 0) ? Color{72, 244, 255, 255} : Color{255, 206, 68, 255};
        p.smoke = false;
        g_app.particles.push_back(p);
    }
}

void draw_shop_screen(const GameState& g, bool buy_hovered, bool jump_buy_hovered,
                      bool armor_buy_hovered, bool engine_buy_hovered, bool revive_buy_hovered,
                      bool nitro_buy_hovered, bool shop_auto_revive_hovered,
                      bool shop_auto_nitro_hovered, bool back_hovered) {
    // Clean split composition: Grounded 2060 Mechanic Bay (left) + Service Terminal (right).
    const float floor_y = SHOP_FLOOR_Y;
    DrawRectangleRec(Rectangle{0.0f, 0.0f, VIRTUAL_W, VIRTUAL_H}, Color{16, 14, 24, 255});

    // Concrete workshop floor with subtle reflection band and drain grate below the car.
    DrawRectangleGradientV(0, static_cast<int>(floor_y), static_cast<int>(VIRTUAL_W),
                           static_cast<int>(VIRTUAL_H - floor_y),
                           Color{42, 38, 52, 255}, Color{18, 16, 24, 255});
    DrawRectangleRec(Rectangle{0.0f, floor_y, 514.0f, 3.0f}, Color{78, 72, 96, 255});
    DrawRectangleRec(Rectangle{192.0f, floor_y + 12.0f, 132.0f, 14.0f}, Color{18, 16, 24, 255});
    for (float gx = 198.0f; gx < 318.0f; gx += 12.0f) {
        DrawRectangleRec(Rectangle{gx, floor_y + 14.0f, 5.0f, 10.0f}, Color{54, 50, 66, 255});
    }

    // Industrial back wall with vertical panel seams (kept calm behind the car).
    DrawRectangleRec(Rectangle{0.0f, 0.0f, 514.0f, floor_y}, Color{26, 22, 36, 255});
    for (float wx = 0.0f; wx < 514.0f; wx += 86.0f) {
        DrawLineEx(Vector2{wx, 0.0f}, Vector2{wx, floor_y}, 1.5f, Color{18, 15, 26, 210});
    }
    // Clean wall trim stripe strictly ABOVE the supercar roofline (roof is at y ~ 328).
    DrawRectangleRec(Rectangle{0.0f, 250.0f, 514.0f, 6.0f}, Color{255, 192, 42, 210});
    DrawRectangleRec(Rectangle{0.0f, 256.0f, 514.0f, floor_y - 256.0f}, Color{32, 28, 44, 255});

    // Overhead fluorescent workshop fixtures & warm light wash.
    for (float fx : {164.0f, 352.0f}) {
        DrawRectangleRec(Rectangle{fx - 56.0f, 14.0f, 112.0f, 8.0f}, Color{62, 58, 76, 255});
        DrawRectangleRec(Rectangle{fx - 50.0f, 20.0f, 100.0f, 5.0f}, Color{236, 248, 255, 255});
        draw_quad(Vector2{fx - 50.0f, 25.0f}, Vector2{fx + 50.0f, 25.0f},
                  Vector2{fx + 128.0f, floor_y}, Vector2{fx - 128.0f, floor_y},
                  Color{255, 234, 186, 20});
    }

    // Back-wall neon garage sign (y = 38..74).
    DrawRectangleRounded(Rectangle{106.0f, 38.0f, 304.0f, 36.0f}, 0.22f, 6, Color{16, 12, 28, 245});
    DrawRectangleRoundedLinesEx(Rectangle{106.0f, 38.0f, 304.0f, 36.0f}, 0.22f, 6, 2.0f,
                                Color{255, 186, 42, 245});
    draw_centered_text("2060 GARAGE // SERVICE", 258.0f, 47.0f, 18, Color{72, 244, 255, 255});

    // Upper wall zone strictly ABOVE the car (y = 98..218): zero overlap with vehicle.
    const Rectangle peg{38.0f, 102.0f, 174.0f, 104.0f};
    DrawRectangleRec(peg, Color{42, 38, 56, 255});
    DrawRectangleLinesEx(peg, 2.0f, Color{96, 88, 118, 255});
    for (int r = 0; r < 5; ++r) {
        for (int c = 0; c < 11; ++c) {
            DrawRectangleRec(Rectangle{peg.x + 10.9f + c * 15.0f, peg.y + 12.9f + r * 18.0f, 2.2f, 2.2f},
                             Color{24, 20, 34, 185});
        }
    }
    for (int w = 0; w < 4; ++w) {
        const float wx = peg.x + 22.0f + w * 22.0f;
        const float len = 34.0f + w * 8.0f;
        DrawRectangleRec(Rectangle{wx, peg.y + 20.0f, 4.5f, len}, Color{164, 174, 194, 230});
        DrawCircleV(Vector2{wx + 2.2f, peg.y + 18.0f}, 5.0f, Color{164, 174, 194, 230});
        DrawCircleV(Vector2{wx + 2.2f, peg.y + 16.0f}, 2.2f, Color{42, 38, 56, 255});
    }
    for (int s = 0; s < 3; ++s) {
        const float sx = peg.x + 116.0f + s * 16.0f;
        DrawRectangleRec(Rectangle{sx, peg.y + 22.0f, 6.5f, 14.0f},
                         s == 0 ? Color{232, 48, 58, 235} : Color{255, 192, 42, 235});
        DrawRectangleRec(Rectangle{sx + 2.2f, peg.y + 36.0f, 2.0f, 28.0f}, Color{186, 196, 214, 230});
    }

    // Wall-mounted spare tyre rack + oil canister shelf on upper right wall.
    DrawRectangleRec(Rectangle{238.0f, 108.0f, 236.0f, 5.0f}, Color{84, 78, 98, 255});
    for (int t = 0; t < 3; ++t) {
        const float tx = 250.0f + t * 34.0f;
        DrawRectangleRounded(Rectangle{tx, 113.0f, 26.0f, 50.0f}, 0.35f, 4, Color{20, 18, 26, 255});
        DrawRectangleLinesEx(Rectangle{tx + 2.0f, 117.0f, 22.0f, 42.0f}, 1.5f, Color{62, 58, 74, 255});
    }
    // Lower tool/oil shelf beside the tyres.
    DrawRectangleRec(Rectangle{362.0f, 166.0f, 108.0f, 6.0f}, Color{92, 86, 112, 255});
    DrawRectangleRec(Rectangle{372.0f, 134.0f, 22.0f, 32.0f}, Color{232, 36, 48, 240});
    DrawRectangleRec(Rectangle{402.0f, 140.0f, 20.0f, 26.0f}, Color{255, 192, 42, 240});
    DrawRectangleRec(Rectangle{430.0f, 136.0f, 24.0f, 30.0f}, Color{56, 208, 232, 240});

    // Sleek yellow-and-black garage bay side pillars well outside the car's width (79..435).
    for (float px : {8.0f, 490.0f}) {
        DrawRectangleRec(Rectangle{px, 0.0f, 16.0f, floor_y}, Color{226, 168, 30, 255});
        DrawRectangleRec(Rectangle{px + 11.0f, 0.0f, 5.0f, floor_y}, Color{154, 108, 16, 255});
        DrawRectangleRec(Rectangle{px - 2.0f, floor_y - 10.0f, 20.0f, 10.0f}, Color{36, 32, 46, 255});
    }

    // Grounded contact shadows directly under chassis & both tyres on concrete floor.
    DrawEllipse(static_cast<int>(SHOP_HERO_X + SHOP_HERO_W * 0.5f), static_cast<int>(floor_y + 2.0f),
                172.0f, 9.0f, Color{0, 0, 0, 175});
    DrawEllipse(static_cast<int>(SHOP_HERO_X + 78.0f), static_cast<int>(floor_y + 1.0f),
                38.0f, 5.0f, Color{0, 0, 0, 225});
    DrawEllipse(static_cast<int>(SHOP_HERO_X + 282.0f), static_cast<int>(floor_y + 1.0f),
                38.0f, 5.0f, Color{0, 0, 0, 225});

    // Grounded full-size red 2060 supercar resting cleanly on its tyres.
    draw_workshop_hero_car(g, SHOP_HERO_X, SHOP_HERO_Y);

    // Subtle mechanic welding glow right after purchasing an upgrade.
    if (g_app.shop_spark_timer > 0.0f) {
        const auto glow_a = static_cast<unsigned char>(130.0f * (g_app.shop_spark_timer / 0.65f));
        DrawCircleV(Vector2{SHOP_HERO_X + SHOP_HERO_W * 0.5f, SHOP_HERO_Y + SHOP_HERO_H - 12.0f}, 96.0f,
                    Color{86, 246, 255, glow_a});
    }

    // Active workshop particles (welding sparks & smoke).
    draw_particles();

    // Right side (x = 514..960): rugged dark-metallic Service Terminal.
    DrawRectangleRec(Rectangle{514.0f, 0.0f, VIRTUAL_W - 514.0f, VIRTUAL_H}, Color{18, 16, 28, 255});
    DrawRectangleRec(Rectangle{514.0f, 0.0f, 4.0f, VIRTUAL_H}, Color{255, 186, 42, 235});

    // Hazard-stripe terminal header (y = 10..40).
    const Rectangle hdr{528.0f, 10.0f, 414.0f, 30.0f};
    DrawRectangleRec(hdr, Color{255, 186, 42, 255});
    for (float hx = hdr.x; hx < hdr.x + hdr.width; hx += 34.0f) {
        draw_tri(Vector2{hx, hdr.y + hdr.height}, Vector2{hx + 16.0f, hdr.y + hdr.height},
                 Vector2{hx + 28.0f, hdr.y}, Color{28, 24, 38, 185});
    }
    DrawRectangleRec(Rectangle{hdr.x + 3.0f, hdr.y + 3.0f, hdr.width - 6.0f, hdr.height - 6.0f},
                     Color{22, 18, 34, 240});
    DrawText("WORK ORDER // BAY 01", static_cast<int>(hdr.x + 14.0f), static_cast<int>(hdr.y + 7.0f),
             16, Color{255, 206, 68, 255});

    // Bank readout strip (y = 46..74).
    const Rectangle bank_row{528.0f, 46.0f, 414.0f, 28.0f};
    DrawRectangleRounded(bank_row, 0.22f, 6, Color{26, 22, 42, 255});
    DrawRectangleRoundedLinesEx(bank_row, 0.22f, 6, 1.4f, Color{68, 244, 255, 170});
    DrawText("ACCOUNT BALANCE", static_cast<int>(bank_row.x + 12.0f), static_cast<int>(bank_row.y + 8.0f),
             13, Color{168, 186, 212, 255});
    const std::string cur = format_currency(g.profile.money);
    const int cur_w = MeasureText(cur.c_str(), 18);
    draw_coin_icon(bank_row.x + bank_row.width - static_cast<float>(cur_w) - 28.0f,
                   bank_row.y + 14.0f, 8.0f);
    DrawText(cur.c_str(), static_cast<int>(bank_row.x + bank_row.width - static_cast<float>(cur_w) - 12.0f),
             static_cast<int>(bank_row.y + 6.0f), 18, RAYWHITE);

    auto draw_compact_card_btn = [&](Rectangle btn, const char* owned_lbl, const char* buy_lbl,
                                     const std::string& price_str, bool owned_or_max, bool can_afford,
                                     bool hovered, Color accent) {
        if (owned_or_max) {
            DrawRectangleRounded(btn, 0.22f, 8, hovered ? Color{58, 48, 86, 255} : Color{42, 34, 62, 255});
            DrawRectangleRoundedLinesEx(btn, 0.22f, 8, hovered ? 3.0f : 1.6f,
                                        hovered ? Color{255, 236, 120, 255} : Color{255, 206, 68, 245});
            draw_centered_text(owned_lbl, btn.x + btn.width * 0.5f, btn.y + 10.0f, 14, Color{255, 206, 68, 255});
        } else if (can_afford) {
            draw_menu_button(btn, buy_lbl, Color{28, 168, 118, 255}, Color{48, 214, 154, 255}, accent, hovered, 16);
        } else {
            const std::string need_lbl = "NEED " + price_str;
            DrawRectangleRounded(btn, 0.22f, 8, hovered ? Color{68, 48, 82, 235} : Color{48, 34, 58, 215});
            DrawRectangleRoundedLinesEx(btn, 0.22f, 8, hovered ? 3.0f : 1.4f,
                                        hovered ? Color{255, 236, 120, 255} : Color{128, 92, 134, 170});
            draw_centered_text(need_lbl.c_str(), btn.x + btn.width * 0.5f, btn.y + 10.0f, 13, Color{168, 146, 182, 210});
        }
    };

    // Card 1: Double Jump Kit (y = 80..142).
    const Rectangle c1{528.0f, 80.0f, 414.0f, 62.0f};
    DrawRectangleRounded(c1, 0.12f, 8, Color{28, 24, 48, 255});
    DrawRectangleRoundedLinesEx(c1, 0.12f, 8, 1.6f, g.profile.has_double_jump ? Color{255, 206, 68, 220} : Color{68, 244, 255, 200});
    DrawText("DOUBLE JUMP KIT", static_cast<int>(c1.x + 14.0f), static_cast<int>(c1.y + 9.0f), 15, Color{72, 244, 255, 255});
    DrawText("4x mid-air thrusters", static_cast<int>(c1.x + 14.0f), static_cast<int>(c1.y + 26.0f), 11, Color{198, 214, 240, 210});
    const std::string dj_p = format_currency(DOUBLE_JUMP_PRICE);
    draw_coin_icon(c1.x + 20.0f, c1.y + 49.0f, 6.5f);
    DrawText(dj_p.c_str(), static_cast<int>(c1.x + 32.0f), static_cast<int>(c1.y + 42.0f), 14, Color{255, 236, 156, 255});
    draw_compact_card_btn(buy_button_rect(), "INSTALLED", "INSTALL", dj_p,
                          g.profile.has_double_jump, g.profile.money >= DOUBLE_JUMP_PRICE,
                          buy_hovered, Color{68, 244, 255, 255});

    // Card 2: Jump Suspension (y = 147..209).
    const Rectangle c2{528.0f, 147.0f, 414.0f, 62.0f};
    const bool jmax = g.profile.jump_level >= MAX_JUMP_LEVEL;
    DrawRectangleRounded(c2, 0.12f, 8, Color{28, 24, 48, 255});
    DrawRectangleRoundedLinesEx(c2, 0.12f, 8, 1.6f, jmax ? Color{255, 206, 68, 220} : Color{68, 244, 255, 200});
    DrawText("JUMP SUSPENSION", static_cast<int>(c2.x + 14.0f), static_cast<int>(c2.y + 9.0f), 15, Color{72, 244, 255, 255});
    char lv_buf[24];
    std::snprintf(lv_buf, sizeof(lv_buf), "LV %d/%d", g.profile.jump_level, MAX_JUMP_LEVEL);
    DrawText(lv_buf, static_cast<int>(c2.x + 202.0f), static_cast<int>(c2.y + 10.0f), 12, jmax ? Color{255, 206, 68, 255} : Color{220, 232, 255, 235});
    for (int s = 0; s < MAX_JUMP_LEVEL; ++s) {
        const float sx = c2.x + 14.0f + static_cast<float>(s) * 28.0f;
        const bool owned = s < g.profile.jump_level;
        DrawRectangleRec(Rectangle{sx, c2.y + 28.0f, 24.0f, 7.0f}, owned ? (jmax ? Color{255, 206, 68, 255} : Color{68, 244, 255, 245}) : Color{44, 34, 68, 255});
    }
    const std::int64_t jprice = jump_upgrade_price(g.profile.jump_level);
    const std::string jp_str = format_currency(jprice);
    if (jmax) {
        DrawText("MAX LEVEL", static_cast<int>(c2.x + 14.0f), static_cast<int>(c2.y + 42.0f), 13, Color{255, 206, 68, 255});
    } else {
        draw_coin_icon(c2.x + 20.0f, c2.y + 49.0f, 6.5f);
        DrawText(jp_str.c_str(), static_cast<int>(c2.x + 32.0f), static_cast<int>(c2.y + 42.0f), 14, Color{255, 236, 156, 255});
    }
    draw_compact_card_btn(jump_buy_button_rect(), "MAXED", "UPGRADE", jp_str,
                          jmax, g.profile.money >= jprice, jump_buy_hovered, Color{68, 244, 255, 255});

    // Card 3: Chassis Armor (y = 214..276).
    const Rectangle c3{528.0f, 214.0f, 414.0f, 62.0f};
    const bool amax = g.profile.armor_level >= MAX_ARMOR_LEVEL;
    DrawRectangleRounded(c3, 0.12f, 8, Color{28, 24, 48, 255});
    DrawRectangleRoundedLinesEx(c3, 0.12f, 8, 1.6f, amax ? Color{255, 206, 68, 220} : Color{72, 244, 186, 200});
    DrawText("CHASSIS ARMOR", static_cast<int>(c3.x + 14.0f), static_cast<int>(c3.y + 9.0f), 15, Color{72, 244, 186, 255});
    char alv_buf[24];
    std::snprintf(alv_buf, sizeof(alv_buf), "LV %d/%d", g.profile.armor_level, MAX_ARMOR_LEVEL);
    DrawText(alv_buf, static_cast<int>(c3.x + 202.0f), static_cast<int>(c3.y + 10.0f), 12, amax ? Color{255, 206, 68, 255} : Color{220, 232, 255, 235});
    for (int s = 0; s < MAX_ARMOR_LEVEL; ++s) {
        const float sx = c3.x + 14.0f + static_cast<float>(s) * 34.0f;
        const bool owned = s < g.profile.armor_level;
        DrawRectangleRec(Rectangle{sx, c3.y + 28.0f, 28.0f, 7.0f}, owned ? (amax ? Color{255, 206, 68, 255} : Color{72, 244, 186, 245}) : Color{44, 34, 68, 255});
    }
    char hp_info[32];
    if (amax) {
        std::snprintf(hp_info, sizeof(hp_info), "MAX %d HP", MAX_ARMOR_HEALTH);
    } else {
        std::snprintf(hp_info, sizeof(hp_info), "%d->%d HP", max_health_for_armor(g.profile.armor_level), max_health_for_armor(g.profile.armor_level + 1));
    }
    DrawText(hp_info, static_cast<int>(c3.x + 114.0f), static_cast<int>(c3.y + 42.0f), 12, Color{198, 246, 226, 230});
    const std::int64_t aprice = armor_upgrade_price(g.profile.armor_level);
    const std::string ap_str = format_currency(aprice);
    if (amax) {
        DrawText("MAX LEVEL", static_cast<int>(c3.x + 14.0f), static_cast<int>(c3.y + 42.0f), 13, Color{255, 206, 68, 255});
    } else {
        draw_coin_icon(c3.x + 20.0f, c3.y + 49.0f, 6.5f);
        DrawText(ap_str.c_str(), static_cast<int>(c3.x + 32.0f), static_cast<int>(c3.y + 42.0f), 14, Color{255, 236, 156, 255});
    }
    draw_compact_card_btn(armor_buy_button_rect(), "MAXED", "UPGRADE", ap_str,
                          amax, g.profile.money >= aprice, armor_buy_hovered, Color{72, 244, 186, 255});

    // Card 4: Engine Tuning (y = 281..343).
    const Rectangle c4{528.0f, 281.0f, 414.0f, 62.0f};
    const bool emax = g.profile.engine_level >= MAX_ENGINE_LEVEL;
    DrawRectangleRounded(c4, 0.12f, 8, Color{28, 24, 48, 255});
    DrawRectangleRoundedLinesEx(c4, 0.12f, 8, 1.6f, emax ? Color{255, 206, 68, 220} : Color{255, 162, 62, 210});
    DrawText("ENGINE TUNING", static_cast<int>(c4.x + 14.0f), static_cast<int>(c4.y + 9.0f), 15, Color{255, 178, 76, 255});
    char elv_buf[24];
    std::snprintf(elv_buf, sizeof(elv_buf), "LV %d/%d", g.profile.engine_level, MAX_ENGINE_LEVEL);
    DrawText(elv_buf, static_cast<int>(c4.x + 202.0f), static_cast<int>(c4.y + 10.0f), 12, emax ? Color{255, 206, 68, 255} : Color{220, 232, 255, 235});
    for (int s = 0; s < MAX_ENGINE_LEVEL; ++s) {
        const float sx = c4.x + 14.0f + static_cast<float>(s) * 28.0f;
        const bool owned = s < g.profile.engine_level;
        DrawRectangleRec(Rectangle{sx, c4.y + 28.0f, 24.0f, 7.0f}, owned ? (emax ? Color{255, 206, 68, 255} : Color{255, 162, 62, 245}) : Color{44, 34, 68, 255});
    }
    char eng_info[40];
    if (emax) {
        std::snprintf(eng_info, sizeof(eng_info), "2.25x PTS | 1.30x SPD");
    } else {
        std::snprintf(eng_info, sizeof(eng_info), "%.2fx->%.2fx PTS", engine_score_mult(g.profile.engine_level), engine_score_mult(g.profile.engine_level + 1));
    }
    DrawText(eng_info, static_cast<int>(c4.x + 114.0f), static_cast<int>(c4.y + 42.0f), 12, Color{255, 224, 178, 230});
    const std::int64_t eprice = engine_upgrade_price(g.profile.engine_level);
    const std::string ep_str = format_currency(eprice);
    if (emax) {
        DrawText("MAX", static_cast<int>(c4.x + 14.0f), static_cast<int>(c4.y + 42.0f), 13, Color{255, 206, 68, 255});
    } else {
        draw_coin_icon(c4.x + 20.0f, c4.y + 49.0f, 6.5f);
        DrawText(ep_str.c_str(), static_cast<int>(c4.x + 32.0f), static_cast<int>(c4.y + 42.0f), 14, Color{255, 236, 156, 255});
    }
    draw_compact_card_btn(engine_buy_button_rect(), "MAXED", "TUNE", ep_str,
                          emax, g.profile.money >= eprice, engine_buy_hovered, Color{255, 162, 62, 255});

    // Card 5: Revive Token (y = 348..410).
    const Rectangle c5{528.0f, 348.0f, 414.0f, 62.0f};
    const bool has_rv = g.profile.has_revive_token;
    DrawRectangleRounded(c5, 0.12f, 8, Color{28, 24, 48, 255});
    DrawRectangleRoundedLinesEx(c5, 0.12f, 8, 1.6f, has_rv ? Color{255, 206, 68, 220} : Color{255, 86, 168, 205});
    DrawText("REVIVE TOKEN", static_cast<int>(c5.x + 14.0f), static_cast<int>(c5.y + 9.0f), 15, Color{255, 118, 192, 255});
    DrawText(has_rv ? "1/1" : "0/1", static_cast<int>(c5.x + 214.0f), static_cast<int>(c5.y + 10.0f), 12, has_rv ? Color{255, 206, 68, 255} : Color{220, 232, 255, 235});
    DrawText("Auto-revive on crash (max 1)", static_cast<int>(c5.x + 14.0f), static_cast<int>(c5.y + 26.0f), 11, Color{216, 206, 236, 210});
    const std::int64_t rprice = revive_token_price(g.profile.revive_purchases);
    const std::string rp_str = format_currency(rprice);
    draw_coin_icon(c5.x + 20.0f, c5.y + 49.0f, 6.5f);
    DrawText(rp_str.c_str(), static_cast<int>(c5.x + 32.0f), static_cast<int>(c5.y + 42.0f), 14, Color{255, 236, 156, 255});
    draw_compact_card_btn(revive_buy_button_rect(), "OWNED", "BUY", rp_str,
                          has_rv, g.profile.money >= rprice, revive_buy_hovered, Color{255, 118, 192, 255});

    // Card 6: Nitro Boost x5 (y = 415..477).
    const Rectangle c6{528.0f, 415.0f, 414.0f, 62.0f};
    const bool has_nb = g.profile.has_nitro_pack;
    DrawRectangleRounded(c6, 0.12f, 8, Color{28, 24, 48, 255});
    DrawRectangleRoundedLinesEx(c6, 0.12f, 8, 1.6f, has_nb ? Color{255, 206, 68, 220} : Color{68, 224, 255, 215});
    DrawText("NITRO BOOST x5", static_cast<int>(c6.x + 14.0f), static_cast<int>(c6.y + 9.0f), 15, Color{96, 236, 255, 255});
    DrawText(has_nb ? "1/1" : "0/1", static_cast<int>(c6.x + 214.0f), static_cast<int>(c6.y + 10.0f), 12, has_nb ? Color{255, 206, 68, 255} : Color{220, 232, 255, 235});
    DrawText("5x turbo shield bursts (1 run)", static_cast<int>(c6.x + 14.0f), static_cast<int>(c6.y + 26.0f), 11, Color{198, 224, 246, 215});
    const std::string np_str = format_currency(NITRO_PRICE);
    draw_coin_icon(c6.x + 20.0f, c6.y + 49.0f, 6.5f);
    DrawText(np_str.c_str(), static_cast<int>(c6.x + 32.0f), static_cast<int>(c6.y + 42.0f), 14, Color{255, 236, 156, 255});
    draw_compact_card_btn(nitro_buy_button_rect(), "READY", "BUY", np_str,
                          has_nb, g.profile.money >= NITRO_PRICE, nitro_buy_hovered, Color{96, 236, 255, 255});

    draw_auto_buy_button(shop_auto_revive_button_rect(), "AUTO REVIVE", g.profile.auto_buy_revive,
                         shop_auto_revive_hovered, true,
                         Color{18, 124, 92, 255}, Color{32, 164, 124, 255}, Color{72, 244, 186, 255});
    draw_auto_buy_button(shop_auto_nitro_button_rect(), "AUTO NITRO", g.profile.auto_buy_nitro,
                         shop_auto_nitro_hovered, true,
                         Color{16, 108, 146, 255}, Color{32, 148, 192, 255}, Color{72, 244, 255, 255});
    draw_menu_button(back_button_rect(), "BACK TO ROAD",
                     Color{74, 34, 96, 255}, Color{112, 54, 142, 255},
                     Color{255, 198, 48, 255}, back_hovered, 20);
}

void update_and_draw_frame() {
    const float dt = GetFrameTime();
    g_app.anim_time += dt;

    const int screen_w = GetScreenWidth();
    const int screen_h = GetScreenHeight();
    const Rectangle dest = compute_dest_rect(screen_w, screen_h);

    const int touch_count = GetTouchPointCount();
    const bool touch_pressed = touch_count > 0 && g_app.prev_touch_count == 0;
    const bool touch_held = touch_count > 0;
    g_app.prev_touch_count = touch_count;

    const bool mouse_pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    const bool mouse_held = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    const bool key_jump_pressed = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP);
    const bool key_jump_held = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_UP);
    const bool key_activate = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER);
    const bool shift_held = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    const bool tab_next = IsKeyPressed(KEY_TAB) && !shift_held;
    const bool tab_prev = IsKeyPressed(KEY_TAB) && shift_held;

    const Vector2 cur_mouse = GetMousePosition();
    if (!g_app.mouse_pos_init) {
        g_app.last_mouse_pos = cur_mouse;
        g_app.mouse_pos_init = true;
    } else if (std::fabs(cur_mouse.x - g_app.last_mouse_pos.x) > 1.5f ||
               std::fabs(cur_mouse.y - g_app.last_mouse_pos.y) > 1.5f) {
        g_app.kb_nav_active = false;
        g_app.last_mouse_pos = cur_mouse;
    }

    const Vector2 hover_ptr = touch_count > 0 ? GetTouchPosition(0) : cur_mouse;
    const Vector2 hover_v = screen_to_virtual(hover_ptr, dest);

    const bool any_pointer_pressed = touch_pressed || mouse_pressed;
    const bool any_held = touch_held || mouse_held || key_jump_held;
    if (any_pointer_pressed) {
        g_app.kb_nav_active = false;
    }

    if (g_app.dj_burst_timer > 0.0f) {
        g_app.dj_burst_timer = std::max(0.0f, g_app.dj_burst_timer - dt);
    }
    if (g_app.dj_ring_timer > 0.0f) {
        g_app.dj_ring_timer = std::max(0.0f, g_app.dj_ring_timer - dt);
    }
    if (g_app.shop_spark_timer > 0.0f) {
        g_app.shop_spark_timer = std::max(0.0f, g_app.shop_spark_timer - dt);
    }
    if (g_app.wheel_win_flash > 0.0f) {
        g_app.wheel_win_flash = std::max(0.0f, g_app.wheel_win_flash - dt);
    }
    if (g_app.revive_banner_timer > 0.0f) {
        g_app.revive_banner_timer = std::max(0.0f, g_app.revive_banner_timer - dt);
    }

    if (g_app.game.phase == GamePhase::AgePrompt) {
        // Keyboard digits (top row & numpad).
        for (int d = 0; d <= 9; ++d) {
            if (IsKeyPressed(KEY_ZERO + d) || IsKeyPressed(KEY_KP_0 + d)) {
                if (!g_app.age_typed) {
                    g_app.age_input = d;
                    g_app.age_typed = true;
                } else {
                    const int next_age = g_app.age_input * 10 + d;
                    if (next_age <= MAX_PLAYER_AGE) {
                        g_app.age_input = next_age;
                    }
                }
                g_app.audio.play(SfxId::UiClick, 0.28f);
            }
        }
        if (IsKeyPressed(KEY_BACKSPACE)) {
            g_app.age_input /= 10;
            g_app.age_typed = true;
            g_app.audio.play(SfxId::UiClick, 0.28f);
        }
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_DOWN)) {
            g_app.age_input = std::max(MIN_PLAYER_AGE, g_app.age_input - 1);
            g_app.age_typed = true;
            g_app.audio.play(SfxId::UiClick, 0.28f);
        }
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_UP)) {
            g_app.age_input = std::min(MAX_PLAYER_AGE, g_app.age_input + 1);
            g_app.age_typed = true;
            g_app.audio.play(SfxId::UiClick, 0.28f);
        }

        bool confirm_age = IsKeyPressed(KEY_ENTER);
        if (any_pointer_pressed) {
            const Vector2 ptr = touch_pressed ? GetTouchPosition(0) : GetMousePosition();
            const Vector2 pv = screen_to_virtual(ptr, dest);
            if (point_in_rect(pv, age_minus5_rect())) {
                g_app.age_input = std::max(MIN_PLAYER_AGE, g_app.age_input - 5);
                g_app.age_typed = true;
                g_app.audio.play(SfxId::UiClick, 0.32f);
            } else if (point_in_rect(pv, age_minus1_rect())) {
                g_app.age_input = std::max(MIN_PLAYER_AGE, g_app.age_input - 1);
                g_app.age_typed = true;
                g_app.audio.play(SfxId::UiClick, 0.32f);
            } else if (point_in_rect(pv, age_plus1_rect())) {
                g_app.age_input = std::min(MAX_PLAYER_AGE, g_app.age_input + 1);
                g_app.age_typed = true;
                g_app.audio.play(SfxId::UiClick, 0.32f);
            } else if (point_in_rect(pv, age_plus5_rect())) {
                g_app.age_input = std::min(MAX_PLAYER_AGE, g_app.age_input + 5);
                g_app.age_typed = true;
                g_app.audio.play(SfxId::UiClick, 0.32f);
            } else if (point_in_rect(pv, age_confirm_rect())) {
                confirm_age = true;
            }
        }
        if (confirm_age && set_player_age(g_app.game.profile, g_app.age_input)) {
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::UiClick, 0.38f);
            g_app.menu_focus = 0;
            g_app.game.phase = GamePhase::SaloonStart;
        }
    } else if (g_app.game.phase == GamePhase::Settings) {
        if (IsKeyPressed(KEY_DOWN) || tab_next) {
            g_app.settings_focus = (g_app.settings_focus + 1) % 4;
            g_app.kb_nav_active = true;
            if (g_app.settings_focus != 2) {
                g_app.settings_reset_confirm = false;
            }
            g_app.audio.play(SfxId::UiClick, 0.24f);
        } else if (IsKeyPressed(KEY_UP) || tab_prev) {
            g_app.settings_focus = (g_app.settings_focus + 3) % 4;
            g_app.kb_nav_active = true;
            if (g_app.settings_focus != 2) {
                g_app.settings_reset_confirm = false;
            }
            g_app.audio.play(SfxId::UiClick, 0.24f);
        }

        int settings_action = -1;
        bool leave_settings = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE);
        if (any_pointer_pressed) {
            const Vector2 ptr = touch_pressed ? GetTouchPosition(0) : GetMousePosition();
            const Vector2 pv = screen_to_virtual(ptr, dest);
            if (point_in_rect(pv, settings_music_row_rect())) {
                settings_action = 0;
            } else if (point_in_rect(pv, settings_sfx_row_rect())) {
                settings_action = 1;
            } else if (point_in_rect(pv, settings_reset_row_rect())) {
                settings_action = 2;
            } else if (point_in_rect(pv, settings_back_rect())) {
                settings_action = 3;
            }
        } else if (key_activate) {
            g_app.kb_nav_active = true;
            settings_action = g_app.settings_focus;
        } else if ((IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_RIGHT)) &&
                   (g_app.settings_focus == 0 || g_app.settings_focus == 1)) {
            g_app.kb_nav_active = true;
            settings_action = g_app.settings_focus;
        }

        switch (settings_action) {
        case 0:
            g_app.settings_reset_confirm = false;
            g_app.game.profile.music_muted = !g_app.game.profile.music_muted;
            g_app.audio.set_audio_settings(g_app.game.profile.music_muted, g_app.game.profile.sfx_muted);
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::UiClick, 0.32f);
            break;
        case 1:
            g_app.settings_reset_confirm = false;
            g_app.game.profile.sfx_muted = !g_app.game.profile.sfx_muted;
            g_app.audio.set_audio_settings(g_app.game.profile.music_muted, g_app.game.profile.sfx_muted);
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::UiClick, 0.32f);
            break;
        case 2:
            if (!g_app.settings_reset_confirm) {
                g_app.settings_reset_confirm = true;
                g_app.audio.play(SfxId::UiClick, 0.32f);
            } else {
                delete_profile_file(SAVE_PATH);
                init_game(g_app.game, Profile{}, static_cast<std::uint32_t>(std::time(nullptr)) ^ 2060U);
                g_app.audio.set_audio_settings(false, false);
                g_app.settings_reset_confirm = false;
                g_app.age_input = 18;
                g_app.age_typed = false;
                g_app.wheel_active = false;
                g_app.wheel_finished = false;
                g_app.wheel_win_flash = 0.0f;
                g_app.revive_banner_timer = 0.0f;
                g_app.menu_focus = 0;
                g_app.shop_focus = 0;
                g_app.settings_focus = 0;
                g_app.particles.clear();
                SetExitKey(KEY_ESCAPE);
                g_app.audio.play(SfxId::UiClick, 0.38f);
            }
            break;
        case 3:
            leave_settings = true;
            break;
        default:
            break;
        }
        if (leave_settings) {
            g_app.settings_reset_confirm = false;
            g_app.audio.play(SfxId::UiClick, 0.32f);
            g_app.game.phase = g_app.settings_return_phase;
            SetExitKey(KEY_ESCAPE);
        }
    } else if (g_app.game.phase == GamePhase::Shop) {
        update_particles(dt, true);
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_RIGHT) || tab_next) {
            g_app.shop_focus = (g_app.shop_focus + 1) % 9;
            g_app.kb_nav_active = true;
            g_app.audio.play(SfxId::UiClick, 0.24f);
        } else if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_LEFT) || tab_prev) {
            g_app.shop_focus = (g_app.shop_focus + 8) % 9;
            g_app.kb_nav_active = true;
            g_app.audio.play(SfxId::UiClick, 0.24f);
        }

        int shop_action = -1;
        bool leave_shop = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE);
        if (any_pointer_pressed) {
            const Vector2 ptr = touch_pressed ? GetTouchPosition(0) : GetMousePosition();
            const Vector2 pv = screen_to_virtual(ptr, dest);
            if (point_in_rect(pv, buy_button_rect())) {
                shop_action = 0;
            } else if (point_in_rect(pv, jump_buy_button_rect())) {
                shop_action = 1;
            } else if (point_in_rect(pv, armor_buy_button_rect())) {
                shop_action = 2;
            } else if (point_in_rect(pv, engine_buy_button_rect())) {
                shop_action = 3;
            } else if (point_in_rect(pv, revive_buy_button_rect())) {
                shop_action = 4;
            } else if (point_in_rect(pv, nitro_buy_button_rect())) {
                shop_action = 5;
            } else if (point_in_rect(pv, shop_auto_revive_button_rect())) {
                shop_action = 6;
            } else if (point_in_rect(pv, shop_auto_nitro_button_rect())) {
                shop_action = 7;
            } else if (point_in_rect(pv, back_button_rect())) {
                shop_action = 8;
            }
        } else if (key_activate) {
            g_app.kb_nav_active = true;
            shop_action = g_app.shop_focus;
        }

        switch (shop_action) {
        case 0:
            if (buy_double_jump(g_app.game.profile)) {
                save_profile(SAVE_PATH, g_app.game.profile);
                spawn_shop_weld_sparks();
                g_app.audio.play(SfxId::ShopInstall, 0.50f);
            } else {
                g_app.audio.play(SfxId::ShopDenied, 0.38f);
            }
            break;
        case 1:
            if (buy_jump_upgrade(g_app.game.profile)) {
                save_profile(SAVE_PATH, g_app.game.profile);
                spawn_shop_weld_sparks();
                g_app.audio.play(SfxId::ShopInstall, 0.50f);
            } else {
                g_app.audio.play(SfxId::ShopDenied, 0.38f);
            }
            break;
        case 2:
            if (buy_armor_upgrade(g_app.game.profile)) {
                save_profile(SAVE_PATH, g_app.game.profile);
                spawn_shop_weld_sparks();
                g_app.audio.play(SfxId::ShopInstall, 0.50f);
            } else {
                g_app.audio.play(SfxId::ShopDenied, 0.38f);
            }
            break;
        case 3:
            if (buy_engine_upgrade(g_app.game.profile)) {
                save_profile(SAVE_PATH, g_app.game.profile);
                spawn_shop_weld_sparks();
                g_app.audio.play(SfxId::ShopInstall, 0.50f);
            } else {
                g_app.audio.play(SfxId::ShopDenied, 0.38f);
            }
            break;
        case 4:
            if (buy_revive_token(g_app.game.profile)) {
                save_profile(SAVE_PATH, g_app.game.profile);
                spawn_shop_weld_sparks();
                g_app.audio.play(SfxId::ShopInstall, 0.50f);
            } else {
                g_app.audio.play(SfxId::ShopDenied, 0.38f);
            }
            break;
        case 5:
            if (buy_nitro_pack(g_app.game.profile)) {
                save_profile(SAVE_PATH, g_app.game.profile);
                spawn_shop_weld_sparks();
                g_app.audio.play(SfxId::ShopInstall, 0.50f);
            } else {
                g_app.audio.play(SfxId::ShopDenied, 0.38f);
            }
            break;
        case 6:
            g_app.game.profile.auto_buy_revive = !g_app.game.profile.auto_buy_revive;
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::UiClick, 0.32f);
            break;
        case 7:
            g_app.game.profile.auto_buy_nitro = !g_app.game.profile.auto_buy_nitro;
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::UiClick, 0.32f);
            break;
        case 8:
            leave_shop = true;
            break;
        default:
            break;
        }
        if (leave_shop) {
            g_app.audio.play(SfxId::UiClick, 0.32f);
            g_app.particles.clear();
            g_app.game.phase = g_app.shop_return_phase;
            SetExitKey(KEY_ESCAPE);
        }
    } else if (g_app.game.phase != GamePhase::Running) {
        bool skip_consumed = false;
        if (g_app.game.phase == GamePhase::Broken) {
            update_particles(dt, true);
            if (g_app.wheel_active) {
                g_app.wheel_elapsed += dt;
                const float u = std::clamp((g_app.wheel_elapsed - WHEEL_START_DELAY) / WHEEL_SPIN_DURATION, 0.0f, 1.0f);
                const float slot_pos = current_wheel_slot_pos(g_app.game);
                const int cur_slot = static_cast<int>(std::floor(slot_pos + 0.5f));
                if (u > 0.0f && cur_slot != g_app.wheel_last_tick_slot) {
                    g_app.wheel_last_tick_slot = cur_slot;
                    g_app.audio.play(SfxId::WheelTick, 0.36f, 0.94f + 0.14f * u);
                }
                if (u >= 1.0f) {
                    finish_wheelspin();
                } else if (g_app.wheel_elapsed > 0.35f) {
                    bool reel_clicked = false;
                    if (any_pointer_pressed) {
                        const Vector2 ptr = touch_pressed ? GetTouchPosition(0) : GetMousePosition();
                        const Vector2 pv = screen_to_virtual(ptr, dest);
                        if (point_in_rect(pv, broken_reel_rect())) {
                            reel_clicked = true;
                        }
                    }
                    if (key_activate || IsKeyPressed(KEY_UP) || reel_clicked) {
                        finish_wheelspin();
                        skip_consumed = true;
                    }
                }
            }
        }

        if (!g_app.wheel_active) {
            if (tab_next || IsKeyPressed(KEY_RIGHT)) {
                g_app.menu_focus = (g_app.menu_focus + 1) % 5;
                g_app.kb_nav_active = true;
                g_app.audio.play(SfxId::UiClick, 0.24f);
            } else if (tab_prev || IsKeyPressed(KEY_LEFT)) {
                g_app.menu_focus = (g_app.menu_focus + 4) % 5;
                g_app.kb_nav_active = true;
                g_app.audio.play(SfxId::UiClick, 0.24f);
            } else if (IsKeyPressed(KEY_DOWN)) {
                static constexpr std::array<int, 5> DOWN_MAP = {2, 4, 0, 0, 1};
                g_app.menu_focus = DOWN_MAP[static_cast<std::size_t>(g_app.menu_focus)];
                g_app.kb_nav_active = true;
                g_app.audio.play(SfxId::UiClick, 0.24f);
            } else if (IsKeyPressed(KEY_UP)) {
                static constexpr std::array<int, 5> UP_MAP = {2, 4, 0, 1, 1};
                g_app.menu_focus = UP_MAP[static_cast<std::size_t>(g_app.menu_focus)];
                g_app.kb_nav_active = true;
                g_app.audio.play(SfxId::UiClick, 0.24f);
            }
        }

        int menu_action = -1;
        if (any_pointer_pressed && !skip_consumed) {
            const Vector2 ptr = touch_pressed ? GetTouchPosition(0) : GetMousePosition();
            const Vector2 pv = screen_to_virtual(ptr, dest);
            if (point_in_rect(pv, start_button_rect())) {
                menu_action = 0;
            } else if (point_in_rect(pv, shop_button_rect())) {
                menu_action = 1;
            } else if (point_in_rect(pv, auto_revive_button_rect())) {
                menu_action = 2;
            } else if (point_in_rect(pv, auto_nitro_button_rect())) {
                menu_action = 3;
            } else if (point_in_rect(pv, settings_button_rect())) {
                menu_action = 4;
            }
        } else if (key_activate && !skip_consumed && !g_app.wheel_active) {
            menu_action = g_app.kb_nav_active ? g_app.menu_focus : 0;
        }

        if (menu_action == 2) {
            g_app.game.profile.auto_buy_revive = !g_app.game.profile.auto_buy_revive;
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::UiClick, 0.32f);
        } else if (menu_action == 3) {
            g_app.game.profile.auto_buy_nitro = !g_app.game.profile.auto_buy_nitro;
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::UiClick, 0.32f);
        } else if (menu_action == 4) {
            g_app.audio.play(SfxId::UiClick, 0.32f);
            g_app.settings_reset_confirm = false;
            g_app.settings_focus = 0;
            if (g_app.wheel_active) {
                g_app.wheel_active = false;
                g_app.wheel_finished = true;
            }
            g_app.particles.clear();
            g_app.settings_return_phase = g_app.game.phase;
            g_app.game.phase = GamePhase::Settings;
            SetExitKey(KEY_NULL);
        } else if (menu_action == 1) {
            g_app.audio.play(SfxId::UiClick, 0.32f);
            g_app.shop_focus = 0;
            if (g_app.wheel_active) {
                g_app.wheel_active = false;
                g_app.wheel_finished = true;
            }
            g_app.particles.clear();
            g_app.shop_return_phase = g_app.game.phase;
            g_app.game.phase = GamePhase::Shop;
            SetExitKey(KEY_NULL);
        } else if (menu_action == 0) {
            const std::int64_t money_before = g_app.game.profile.money;
            start_run(g_app.game);
            if (g_app.game.profile.money != money_before ||
                (g_app.game.run_has_double_jump && !g_app.game.profile.has_double_jump) ||
                g_app.game.nitro_charges > 0) {
                save_profile(SAVE_PATH, g_app.game.profile);
            }
            g_app.audio.play(SfxId::StartRun, 0.50f);
            g_app.wheel_active = false;
            g_app.wheel_finished = false;
            g_app.wheel_win_flash = 0.0f;
            g_app.revive_banner_timer = 0.0f;
            g_app.particles.clear();
            g_app.prev_double_jump_used = false;
            g_app.dj_burst_timer = 0.0f;
            g_app.dj_ring_timer = 0.0f;
            g_app.suppress_jump_until_release = true;
        }
    } else {
        bool nitro_btn_clicked = false;
        if (any_pointer_pressed && g_app.game.nitro_charges > 0 && g_app.game.nitro_timer <= 0.0f) {
            const Vector2 ptr = touch_pressed ? GetTouchPosition(0) : GetMousePosition();
            const Vector2 pv = screen_to_virtual(ptr, dest);
            if (point_in_rect(pv, nitro_hud_button_rect())) {
                nitro_btn_clicked = true;
            }
        }
        const bool nitro_pressed = nitro_btn_clicked ||
                                   IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT) ||
                                   IsKeyPressed(KEY_N) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);

        if (g_app.suppress_jump_until_release) {
            if (!any_held) {
                g_app.suppress_jump_until_release = false;
            }
            update_game(g_app.game, InputState{false, false, nitro_pressed}, dt);
        } else {
            const InputState input{
                key_jump_pressed || (any_pointer_pressed && !nitro_btn_clicked),
                nitro_btn_clicked ? key_jump_held : any_held,
                nitro_pressed
            };
            update_game(g_app.game, input, dt);
        }

        const RunEvents& ev = g_app.game.events;
        if (ev.nitro_activated) {
            g_app.audio.play(SfxId::NitroBoost, 0.68f);
            spawn_nitro_fx(player_visual_x(g_app.game), g_app.game.car_y, current_move_speed(g_app.game));
        }
        if (ev.jumped) {
            g_app.audio.play(SfxId::Jump, 0.42f, 1.0f + 0.02f * static_cast<float>(g_app.game.profile.jump_level));
        }
        if (ev.double_jumped) {
            g_app.audio.play(SfxId::DoubleJump, 0.56f);
        }
        if (ev.landed) {
            const float impact_t = std::clamp(ev.land_impact_vy / 720.0f, 0.0f, 1.0f);
            g_app.audio.play(SfxId::Land, 0.24f + 0.22f * impact_t);
        }
        if (ev.revived) {
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::ChestReward, 0.56f, 1.12f);
            spawn_revive_fx(player_visual_x(g_app.game), g_app.game.car_y);
            g_app.revive_banner_timer = 1.35f;
        } else if (ev.car_broken) {
            save_profile(SAVE_PATH, g_app.game.profile);
            g_app.audio.play(SfxId::CarBroken, 0.76f);
            g_app.menu_focus = 0;
            g_app.wheel_active = true;
            g_app.wheel_finished = false;
            g_app.wheel_elapsed = 0.0f;
            g_app.wheel_final_offset = (fx_rand01() - 0.5f) * 0.36f;
            g_app.wheel_last_tick_slot = 2;
            g_app.wheel_bank_before = std::max<std::int64_t>(0, g_app.game.profile.money - g_app.game.last_chest.money);
            g_app.wheel_win_flash = 0.0f;
            g_app.particles.clear();
        } else if (ev.hit_car) {
            g_app.audio.play(SfxId::HitCar, 0.72f);
        } else if (ev.hit_billboard) {
            g_app.audio.play(SfxId::HitBillboard, 0.68f);
        }

        // Trigger sudden 4-thruster plasma/smoke burst on double jump transition.
        const float cur_car_x = player_visual_x(g_app.game);
        if (g_app.game.double_jump_used && !g_app.prev_double_jump_used) {
            spawn_double_jump_fx(cur_car_x, g_app.game.car_y, g_app.game.speed);
        }
        g_app.prev_double_jump_used = g_app.game.double_jump_used;

        // Subtle smoke wisps while holding a normal jump.
        if (!g_app.game.on_ground && g_app.game.holding_jump && !g_app.game.double_jump_used) {
            g_app.smoke_emit_acc += dt;
            if (g_app.smoke_emit_acc >= 0.045f) {
                g_app.smoke_emit_acc = 0.0f;
                const float lx = THRUSTER_XS[static_cast<std::size_t>(g_app.fx_seed % 4u)];
                Particle p{};
                p.x = cur_car_x + lx;
                p.y = g_app.game.car_y + CAR_H;
                p.vx = -g_app.game.speed * 0.25f + (fx_rand01() - 0.5f) * 20.0f;
                p.vy = 28.0f + fx_rand01() * 35.0f;
                p.max_life = 0.24f;
                p.life = p.max_life;
                p.size = 3.2f;
                p.col = Color{210, 224, 240, 120};
                p.smoke = true;
                g_app.particles.push_back(p);
            }
        }
        update_particles(dt, false);
    }

    g_app.audio.update_loops(g_app.game);

    // Crisp native-resolution rendering scaled via Camera2D inside a letterboxed scissor box.
    Camera2D cam{};
    cam.offset = Vector2{dest.x, dest.y};
    cam.target = Vector2{0.0f, 0.0f};
    cam.rotation = 0.0f;
    cam.zoom = dest.width / VIRTUAL_W;

    // Compute hover/keyboard-focus states after input handling so highlights stay in sync.
    const bool in_menu = (g_app.game.phase == GamePhase::SaloonStart || g_app.game.phase == GamePhase::Broken);
    const bool in_shop = (g_app.game.phase == GamePhase::Shop);
    const int menu_kb = (in_menu && g_app.kb_nav_active) ? g_app.menu_focus : -1;
    const int shop_kb = (in_shop && g_app.kb_nav_active) ? g_app.shop_focus : -1;
    const int settings_kb = (g_app.game.phase == GamePhase::Settings && g_app.kb_nav_active) ? g_app.settings_focus : -1;

    const bool start_hovered = in_menu && (point_in_rect(hover_v, start_button_rect()) || menu_kb == 0);
    const bool shop_hovered = in_menu && (point_in_rect(hover_v, shop_button_rect()) || menu_kb == 1);
    const bool auto_revive_hovered = in_menu && (point_in_rect(hover_v, auto_revive_button_rect()) || menu_kb == 2);
    const bool auto_nitro_hovered = in_menu && (point_in_rect(hover_v, auto_nitro_button_rect()) || menu_kb == 3);
    const bool settings_hovered = in_menu && (point_in_rect(hover_v, settings_button_rect()) || menu_kb == 4);

    const bool buy_hovered = in_shop && (point_in_rect(hover_v, buy_button_rect()) || shop_kb == 0);
    const bool jump_buy_hovered = in_shop && (point_in_rect(hover_v, jump_buy_button_rect()) || shop_kb == 1);
    const bool armor_buy_hovered = in_shop && (point_in_rect(hover_v, armor_buy_button_rect()) || shop_kb == 2);
    const bool engine_buy_hovered = in_shop && (point_in_rect(hover_v, engine_buy_button_rect()) || shop_kb == 3);
    const bool revive_buy_hovered = in_shop && (point_in_rect(hover_v, revive_buy_button_rect()) || shop_kb == 4);
    const bool nitro_buy_hovered = in_shop && (point_in_rect(hover_v, nitro_buy_button_rect()) || shop_kb == 5);
    const bool shop_auto_revive_hovered = in_shop && (point_in_rect(hover_v, shop_auto_revive_button_rect()) || shop_kb == 6);
    const bool shop_auto_nitro_hovered = in_shop && (point_in_rect(hover_v, shop_auto_nitro_button_rect()) || shop_kb == 7);
    const bool back_hovered = in_shop && (point_in_rect(hover_v, back_button_rect()) || shop_kb == 8);

    BeginDrawing();
    ClearBackground(Color{10, 6, 18, 255});
    BeginScissorMode(static_cast<int>(dest.x), static_cast<int>(dest.y),
                     static_cast<int>(dest.width), static_cast<int>(dest.height));
    BeginMode2D(cam);

    if (g_app.game.phase == GamePhase::Shop) {
        draw_shop_screen(g_app.game, buy_hovered, jump_buy_hovered,
                         armor_buy_hovered, engine_buy_hovered, revive_buy_hovered,
                         nitro_buy_hovered, shop_auto_revive_hovered,
                         shop_auto_nitro_hovered, back_hovered);
    } else {
        draw_sky_and_city(g_app.game.road_scroll, current_move_speed(g_app.game), g_app.anim_time);
        draw_saloon_building(g_app.game.road_scroll);
        for (const auto& h : g_app.game.hazards) {
            if (h.bounds.x > VIRTUAL_W + 120.0f || h.bounds.x + h.bounds.w < -120.0f) {
                continue;
            }
            draw_hazard(h, g_app.game.road_scroll, current_move_speed(g_app.game), g_app.anim_time);
        }
        draw_particles();
        draw_player_car(g_app.game);

        if (g_app.game.phase == GamePhase::Running) {
            draw_hud(g_app.game);
        } else if (g_app.game.phase == GamePhase::AgePrompt) {
            draw_age_prompt_overlay(g_app.age_input, hover_v);
        } else if (g_app.game.phase == GamePhase::Settings) {
            draw_settings_overlay(g_app.game, hover_v, settings_kb);
        } else if (g_app.game.phase == GamePhase::SaloonStart) {
            draw_saloon_overlay(g_app.game, start_hovered, shop_hovered,
                                auto_revive_hovered, auto_nitro_hovered, settings_hovered);
        } else {
            draw_broken_overlay(g_app.game, dest, start_hovered, shop_hovered,
                                auto_revive_hovered, auto_nitro_hovered, settings_hovered);
        }
    }

    EndMode2D();
    EndScissorMode();
    EndDrawing();
}

} // namespace

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    InitWindow(static_cast<int>(VIRTUAL_W), static_cast<int>(VIRTUAL_H), "AeroHop 2060");
    SetTargetFPS(60);

    g_app.particles.reserve(128);
    const Profile profile = load_profile(SAVE_PATH);
    const auto seed = static_cast<std::uint32_t>(std::time(nullptr)) ^ 2060U;
    init_game(g_app.game, profile, seed);
    g_app.audio.init(g_app.game.profile.music_muted, g_app.game.profile.sfx_muted);

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(update_and_draw_frame, 60, 1);
#else
    while (!WindowShouldClose()) {
        update_and_draw_frame();
    }
#endif

    if (g_app.game.phase != GamePhase::AgePrompt) {
        save_profile(SAVE_PATH, g_app.game.profile);
    }
    g_app.audio.shutdown();
    CloseWindow();
    return 0;
}
