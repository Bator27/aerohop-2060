#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace aerohop {
namespace {

constexpr float MAX_DT = 0.05f;
constexpr float JUMP_BAR_DECAY_RATE = 3.5f;
constexpr float MIN_HAZARD_GAP = 320.0f;
constexpr float SPEED_GAP_FACTOR = 0.85f;
constexpr float HAZARD_OFFSCREEN_X = -60.0f;
constexpr float HAZARD_SPAWN_MARGIN = 40.0f;

void reset_run_fields(GameState& g) {
    g.health = max_health_for_armor(g.profile.armor_level);
    g.elapsed_sec = 0.0;
    g.score = 0.0;
    g.multiplier = 1.0;
    g.income_remainder = 0.0;
    g.speed = START_SPEED * engine_speed_mult(g.profile.engine_level);
    g.speed_boost_mult = 1.0f;
    g.road_scroll = 0.0f;
    g.rollout_timer = SALOON_ROLLOUT_SEC;
    g.distance_m = 0.0;
    g.car_y = ROAD_Y - CAR_H;
    g.car_vy = 0.0f;
    g.on_ground = true;
    g.holding_jump = false;
    g.double_jump_used = false;
    g.run_has_double_jump = false;
    g.nitro_charges = 0;
    g.nitro_timer = 0.0f;
    g.jump_hold_time = 0.0f;
    g.jump_bar_ratio = 0.0f;
    g.invuln_timer = 0.0f;
    g.hit_flash_timer = 0.0f;
    g.spawn_timer = 1.65f;
    g.hazards.clear();
    g.events = RunEvents{};
}

void spawn_hazard(GameState& g) {
    if (!g.hazards.empty()) {
        float rightmost = g.hazards[0].bounds.x + g.hazards[0].bounds.w;
        for (const auto& existing : g.hazards) {
            rightmost = std::max(rightmost, existing.bounds.x + existing.bounds.w);
        }
        const float min_gap = std::max(MIN_HAZARD_GAP, g.speed * SPEED_GAP_FACTOR);
        if (VIRTUAL_W + HAZARD_SPAWN_MARGIN - rightmost < min_gap) {
            return;
        }
    }

    std::uniform_real_distribution<float> type_dist(0.0f, 1.0f);
    std::uniform_int_distribution<int> label_dist(0, 3);
    std::uniform_int_distribution<int> npc_colour_dist(0, NPC_COLOUR_COUNT - 1);
    std::uniform_int_distribution<int> npc_style_dist(0, NPC_VEHICLE_STYLES - 1);
    const float spawn_x = VIRTUAL_W + HAZARD_SPAWN_MARGIN;
    const float roll = type_dist(g.rng);
    const bool same_dir = (type_dist(g.rng) < 0.5f);
    const float board_y = current_billboard_y(g.score);

    if (roll < 0.45f) {
        // Combo hazard: car and overhead billboard timed to converge at CAR_X (both spawn offscreen right).
        const float player_cx = CAR_X + CAR_W * 0.5f;
        Hazard car{};
        car.type = HazardType::RandomCar;
        car.style = npc_style_dist(g.rng);
        car.label_index = npc_colour_dist(g.rng);
        car.same_direction = same_dir;
        float car_w = RANDOM_CAR_W;
        float car_h = RANDOM_CAR_H;
        npc_dimensions_for_style(car.style, car_w, car_h);
        const float car_speed = hazard_move_speed(g, car);

        Hazard board{};
        board.type = HazardType::Billboard;
        board.label_index = label_dist(g.rng);

        float board_x = 0.0f;
        float car_x = 0.0f;
        if (!same_dir) {
            // Oncoming car is faster than the static billboard, so start the car further right.
            board_x = spawn_x - (BILLBOARD_W - car_w) * 0.5f;
            const float board_cx = board_x + BILLBOARD_W * 0.5f;
            const float travel_time = (board_cx - player_cx) / g.speed;
            car_x = player_cx + car_speed * travel_time - car_w * 0.5f;
        } else {
            // Same-direction car is slower than the billboard, so start the billboard further right.
            car_x = spawn_x;
            const float car_cx = car_x + car_w * 0.5f;
            const float travel_time = (car_cx - player_cx) / car_speed;
            board_x = player_cx + g.speed * travel_time - BILLBOARD_W * 0.5f;
        }

        board.bounds = Rect{board_x, board_y, BILLBOARD_W, BILLBOARD_H};
        car.bounds = Rect{car_x, ROAD_Y - car_h, car_w, car_h};
        g.hazards.push_back(board);
        g.hazards.push_back(car);
    } else if (roll < 0.75f) {
        Hazard car{};
        car.type = HazardType::RandomCar;
        car.style = npc_style_dist(g.rng);
        car.label_index = npc_colour_dist(g.rng);
        car.same_direction = same_dir;
        float car_w = RANDOM_CAR_W;
        float car_h = RANDOM_CAR_H;
        npc_dimensions_for_style(car.style, car_w, car_h);
        car.bounds = Rect{spawn_x, ROAD_Y - car_h, car_w, car_h};
        g.hazards.push_back(car);
    } else {
        // Two-car convoy with independently randomised silhouettes and colours.
        // Prevent unfair slow-crawl same-direction 2-car convoys below MIN_SAME_DIR_CONVOY_SPEED.
        const bool convoy_same_dir = same_dir && (g.speed >= MIN_SAME_DIR_CONVOY_SPEED);
        float cursor_x = spawn_x;
        for (int i = 0; i < 2; ++i) {
            Hazard car{};
            car.type = HazardType::RandomCar;
            car.style = npc_style_dist(g.rng);
            car.label_index = npc_colour_dist(g.rng);
            car.same_direction = convoy_same_dir;
            float car_w = RANDOM_CAR_W;
            float car_h = RANDOM_CAR_H;
            npc_dimensions_for_style(car.style, car_w, car_h);
            car.bounds = Rect{cursor_x, ROAD_Y - car_h, car_w, car_h};
            g.hazards.push_back(car);
            cursor_x += car_w + CONVOY_CAR_GAP;
        }
    }

    const float speed_factor = START_SPEED / g.speed;
    std::uniform_real_distribution<float> delay_dist(1.15f * speed_factor, 2.1f * speed_factor);
    g.spawn_timer = std::max(0.68f, delay_dist(g.rng));
}

bool parse_int64(const std::string& raw, std::int64_t& out) {
    if (raw.empty()) {
        return false;
    }
    try {
        std::size_t idx = 0;
        const long long parsed = std::stoll(raw, &idx, 10);
        if (idx != raw.size() || parsed < 0) {
            return false;
        }
        out = static_cast<std::int64_t>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace

bool rects_overlap(Rect a, Rect b) {
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

Rect player_hitbox(const GameState& g) {
    return Rect{
        CAR_X + PLAYER_HITBOX_INSET,
        g.car_y + PLAYER_HITBOX_INSET,
        CAR_W - 2.0f * PLAYER_HITBOX_INSET,
        CAR_H - 2.0f * PLAYER_HITBOX_INSET
    };
}

float player_visual_x(const GameState& g) {
    if (g.phase == GamePhase::SaloonStart || g.phase == GamePhase::AgePrompt || g.phase == GamePhase::Settings) {
        return SALOON_PARKED_X;
    }
    if (g.rollout_timer <= 0.0f) {
        return CAR_X;
    }
    const float t = 1.0f - std::clamp(g.rollout_timer / SALOON_ROLLOUT_SEC, 0.0f, 1.0f);
    const float ease = t * t * (3.0f - 2.0f * t);
    return SALOON_PARKED_X + (CAR_X - SALOON_PARKED_X) * ease;
}

float current_billboard_y(double score) {
    if (score <= BILLBOARD_DROP_START_SCORE) {
        return BILLBOARD_Y_HIGH;
    }
    if (score >= BILLBOARD_DROP_FULL_SCORE) {
        return BILLBOARD_Y_LOW;
    }
    const double t = (score - BILLBOARD_DROP_START_SCORE) / (BILLBOARD_DROP_FULL_SCORE - BILLBOARD_DROP_START_SCORE);
    return BILLBOARD_Y_HIGH + static_cast<float>(t) * (BILLBOARD_Y_LOW - BILLBOARD_Y_HIGH);
}

float hazard_move_speed(const GameState& g, const Hazard& h) {
    const float eff_speed = current_move_speed(g);
    if (h.type == HazardType::Billboard) {
        return eff_speed;
    }
    if (h.same_direction) {
        return std::max(MIN_OVERTAKE_REL_SPEED, eff_speed - TRAFFIC_OVERTAKE_SPEED);
    }
    return eff_speed + TRAFFIC_EXTRA_SPEED;
}

float jump_air_speed_mult(int jump_level) {
    const int lvl = std::clamp(jump_level, 0, MAX_JUMP_LEVEL);
    return AIR_SPEED_MULT_BASE + static_cast<float>(lvl) * AIR_SPEED_MULT_PER_LEVEL;
}

float current_move_speed(const GameState& g) {
    return g.speed * g.speed_boost_mult;
}

float current_speed_kmh(const GameState& g) {
    return (current_move_speed(g) / PIXELS_PER_METRE) * 3.6f;
}

std::string format_distance(double metres) {
    if (metres < 0.0) {
        metres = 0.0;
    }
    if (metres < 1000.0) {
        return std::to_string(static_cast<std::int64_t>(metres)) + " m";
    }
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f km", metres / 1000.0);
    return std::string(buf);
}

float jump_initial_vel(int jump_level) {
    const int lvl = std::clamp(jump_level, 0, MAX_JUMP_LEVEL);
    return JUMP_INITIAL_VEL - static_cast<float>(lvl) * JUMP_VEL_PER_LEVEL;
}

float jump_max_hold_sec(int jump_level) {
    const int lvl = std::clamp(jump_level, 0, MAX_JUMP_LEVEL);
    return MAX_JUMP_HOLD_SEC + static_cast<float>(lvl) * JUMP_HOLD_SEC_PER_LEVEL;
}

float jump_hold_gravity(int jump_level) {
    const int lvl = std::clamp(jump_level, 0, MAX_JUMP_LEVEL);
    return HOLD_GRAVITY - static_cast<float>(lvl) * JUMP_HOLD_GRAV_PER_LEVEL;
}

float jump_fall_gravity(int jump_level) {
    const int lvl = std::clamp(jump_level, 0, MAX_JUMP_LEVEL);
    return FALL_GRAVITY - static_cast<float>(lvl) * JUMP_FALL_GRAV_PER_LEVEL;
}

float jump_glide_apex_y(int jump_level) {
    const int lvl = std::clamp(jump_level, 0, MAX_JUMP_LEVEL);
    return std::max(MAX_AIR_Y + 8.0f, BASE_GLIDE_APEX_Y - static_cast<float>(lvl) * GLIDE_APEX_STEP_Y);
}

void npc_dimensions_for_style(int style, float& out_w, float& out_h) {
    switch (style) {
    case 1: // City Delivery Van
        out_w = 88.0f;
        out_h = 46.0f;
        break;
    case 2: // Wedge Sportster
        out_w = 82.0f;
        out_h = 33.0f;
        break;
    case 3: // Cyber Pickup
        out_w = 86.0f;
        out_h = 42.0f;
        break;
    default: // Cyber Sedan
        out_w = 78.0f;
        out_h = 38.0f;
        break;
    }
}

void init_game(GameState& g, const Profile& profile, std::uint32_t seed) {
    g.phase = needs_age_prompt(profile) ? GamePhase::AgePrompt : GamePhase::SaloonStart;
    g.profile = profile;
    g.rng.seed(seed);
    g.road_scroll = 0.0f;
    g.last_chest = ChestReward{};
    g.last_wheel = ChestWheel{};
    reset_run_fields(g);
    g.hazards.reserve(16);
}

void start_run(GameState& g) {
    g.phase = GamePhase::Running;
    reset_run_fields(g);
    g.run_has_double_jump = g.profile.has_double_jump || g.profile.temp_double_jump;
    if (!g.profile.has_double_jump && g.profile.temp_double_jump) {
        g.profile.temp_double_jump = false;
    }
    if (g.profile.auto_buy_revive && !g.profile.has_revive_token) {
        buy_revive_token(g.profile);
    }
    if (g.profile.auto_buy_nitro && !g.profile.has_nitro_pack) {
        buy_nitro_pack(g.profile);
    }
    if (g.profile.has_nitro_pack) {
        g.nitro_charges = NITRO_CHARGES_PER_PACK;
        g.profile.has_nitro_pack = false;
    }
}

bool has_active_double_jump(const GameState& g) {
    return g.profile.has_double_jump || g.run_has_double_jump;
}

void update_game(GameState& g, const InputState& input, float dt) {
    dt = std::clamp(dt, 0.0f, MAX_DT);
    g.events = RunEvents{};
    if (g.phase != GamePhase::Running) {
        return;
    }

    if (g.invuln_timer > 0.0f) {
        g.invuln_timer = std::max(0.0f, g.invuln_timer - dt);
    }
    if (g.hit_flash_timer > 0.0f) {
        g.hit_flash_timer = std::max(0.0f, g.hit_flash_timer - dt);
    }
    if (g.rollout_timer > 0.0f) {
        g.rollout_timer = std::max(0.0f, g.rollout_timer - dt);
    }

    if (g.nitro_timer > 0.0f) {
        g.nitro_timer = std::max(0.0f, g.nitro_timer - dt);
    }
    if (input.nitro_pressed && g.nitro_charges > 0 && g.nitro_timer <= 0.0f) {
        g.nitro_charges -= 1;
        g.nitro_timer = NITRO_DURATION;
        g.invuln_timer = std::max(g.invuln_timer, NITRO_DURATION + 0.35f);
        g.events.nitro_activated = true;
    }

    g.elapsed_sec += dt;
    g.multiplier = 1.0 + g.elapsed_sec * MULTIPLIER_PER_SEC;
    const float eng_spd = engine_speed_mult(g.profile.engine_level);
    g.speed = std::min(MAX_SPEED * eng_spd,
                       (START_SPEED + static_cast<float>(g.elapsed_sec) * SPEED_ACCEL) * eng_spd);
    const float air_mult = g.on_ground ? 1.0f : jump_air_speed_mult(g.profile.jump_level);
    const float target_mult = (g.nitro_timer > 0.0f) ? NITRO_SPEED_MULT : air_mult;
    const float rate = (target_mult > g.speed_boost_mult) ? BOOST_RAMP_UP_RATE : BOOST_RAMP_DOWN_RATE;
    const float alpha = 1.0f - std::exp(-rate * dt);
    g.speed_boost_mult += (target_mult - g.speed_boost_mult) * alpha;
    const float move_speed = current_move_speed(g);
    g.road_scroll += move_speed * dt;
    g.distance_m += (static_cast<double>(move_speed) / static_cast<double>(PIXELS_PER_METRE)) * static_cast<double>(dt);

    const double nitro_mult = (g.nitro_timer > 0.0f) ? NITRO_SCORE_MULT : 1.0;
    g.score += SCORE_PER_SEC_BASE * g.multiplier * engine_score_mult(g.profile.engine_level) * nitro_mult * dt;
    g.income_remainder += BASE_INCOME_PER_SEC * g.multiplier * engine_income_mult(g.profile.engine_level) * nitro_mult * dt;
    if (g.income_remainder >= 1.0) {
        const auto whole = static_cast<std::int64_t>(g.income_remainder);
        g.profile.money += whole;
        g.income_remainder -= static_cast<double>(whole);
    }

    const float max_hold = jump_max_hold_sec(g.profile.jump_level);
    const float glide_y = jump_glide_apex_y(g.profile.jump_level);

    // Jump initiation, aero-glide hold, and altitude-capped mid-air double jump.
    if (input.jump_pressed && g.on_ground) {
        g.car_vy = jump_initial_vel(g.profile.jump_level);
        g.on_ground = false;
        g.holding_jump = true;
        g.double_jump_used = false;
        g.jump_hold_time = 0.0f;
        g.events.jumped = true;
    } else if (input.jump_pressed && !g.on_ground && has_active_double_jump(g) && !g.double_jump_used) {
        const float headroom = std::max(0.0f, g.car_y - MAX_AIR_Y);
        const float max_up = std::sqrt(2.0f * GRAVITY * headroom);
        g.car_vy = -std::min(-DOUBLE_JUMP_VEL, max_up);
        g.double_jump_used = true;
        g.holding_jump = true;
        g.jump_hold_time = max_hold * DOUBLE_JUMP_HOLD_START_RATIO;
        g.events.double_jumped = true;
    }

    float gravity = GRAVITY;
    bool gliding = false;
    if (g.holding_jump) {
        if (input.jump_held && g.jump_hold_time < max_hold) {
            g.jump_hold_time = std::min(max_hold, g.jump_hold_time + dt);
            if (g.car_y <= glide_y) {
                // Smooth horizontal aero-glide: extends jump distance without climbing over billboards.
                g.car_y = glide_y;
                g.car_vy = 0.0f;
                gravity = 0.0f;
                gliding = true;
            } else if (g.car_vy < 0.0f) {
                gravity = jump_hold_gravity(g.profile.jump_level);
            } else if (g.car_y <= glide_y + 18.0f) {
                g.car_vy = 0.0f;
                gravity = 0.0f;
                gliding = true;
            } else {
                g.holding_jump = false;
            }
        } else {
            g.holding_jump = false;
        }
    }

    if (!g.on_ground && !gliding && g.car_vy > 0.0f) {
        gravity = jump_fall_gravity(g.profile.jump_level);
    }

    if (!g.on_ground) {
        g.car_vy += gravity * dt;

        // Smooth kinematic limiter so velocity hits 0 at MAX_AIR_Y with zero bounce.
        if (g.car_vy < 0.0f) {
            const float headroom = std::max(0.0f, g.car_y - MAX_AIR_Y);
            const float max_up = std::sqrt(2.0f * GRAVITY * headroom);
            if (-g.car_vy > max_up) {
                g.car_vy = -max_up;
            }
        }

        g.car_y += g.car_vy * dt;

        if (g.car_y < MAX_AIR_Y) {
            g.car_y = MAX_AIR_Y;
            if (g.car_vy < 0.0f) {
                g.car_vy = 0.0f;
            }
            g.holding_jump = false;
        }

        const float ground_y = ROAD_Y - CAR_H;
        if (g.car_y >= ground_y) {
            g.events.landed = true;
            g.events.land_impact_vy = g.car_vy;
            g.car_y = ground_y;
            g.car_vy = 0.0f;
            g.on_ground = true;
            g.holding_jump = false;
            g.double_jump_used = false;
            g.jump_hold_time = 0.0f;
        }
        g.jump_bar_ratio = std::clamp(g.jump_hold_time / max_hold, 0.0f, 1.0f);
    } else {
        g.jump_bar_ratio = std::max(0.0f, g.jump_bar_ratio - JUMP_BAR_DECAY_RATE * dt);
    }

    // Move and cull hazards based on direction relative to the player.
    for (auto& h : g.hazards) {
        h.bounds.x -= hazard_move_speed(g, h) * dt;
    }
    std::erase_if(g.hazards, [](const Hazard& h) {
        return h.bounds.x + h.bounds.w < HAZARD_OFFSCREEN_X;
    });

    g.spawn_timer -= dt;
    if (g.spawn_timer <= 0.0f) {
        spawn_hazard(g);
    }

    // Collision checks.
    const Rect pbox = player_hitbox(g);
    for (auto& h : g.hazards) {
        if (h.hit || g.invuln_timer > 0.0f) {
            continue;
        }
        if (rects_overlap(pbox, h.bounds)) {
            h.hit = true;
            g.invuln_timer = INVULN_DURATION;
            g.hit_flash_timer = HIT_FLASH_DURATION;

            if (h.type == HazardType::RandomCar) {
                g.health = std::max(0, g.health - RANDOM_CAR_HP_DAMAGE);
                g.profile.money = std::max<std::int64_t>(0, g.profile.money - RANDOM_CAR_MONEY_PENALTY);
                g.events.hit_car = true;
            } else {
                g.health = std::max(0, g.health - BILLBOARD_HP_DAMAGE);
                g.events.hit_billboard = true;
            }

            if (g.health <= 0) {
                if (g.profile.has_revive_token) {
                    g.profile.has_revive_token = false;
                    g.health = max_health_for_armor(g.profile.armor_level);
                    g.invuln_timer = REVIVE_INVULN_DURATION;
                    g.events.revived = true;
                } else {
                    finish_run(g);
                    return;
                }
            }
        }
    }
}

ChestReward roll_chest_reward(double elapsed_sec, std::mt19937& rng) {
    if (elapsed_sec < 30.0) {
        std::uniform_int_distribution<std::int64_t> dist(1000, 2000);
        return ChestReward{"Bronze Chest", dist(rng)};
    }
    if (elapsed_sec < 90.0) {
        std::uniform_int_distribution<std::int64_t> dist(2000, 4000);
        return ChestReward{"Silver Chest", dist(rng)};
    }
    if (elapsed_sec < 180.0) {
        std::uniform_int_distribution<std::int64_t> dist(4000, 7000);
        return ChestReward{"Gold Chest", dist(rng)};
    }
    std::uniform_int_distribution<std::int64_t> dist(7000, 12000);
    return ChestReward{"Neon 2060 Chest", dist(rng)};
}

namespace {

std::int64_t roll_100_step(std::int64_t min_val, std::int64_t max_val, std::mt19937& rng) {
    const int min_step = static_cast<int>(min_val / 100);
    const int max_step = static_cast<int>(max_val / 100);
    std::uniform_int_distribution<int> dist(min_step, max_step);
    return static_cast<std::int64_t>(dist(rng)) * 100;
}

void tier_reward_bounds(double elapsed_sec, std::int64_t& min_r, std::int64_t& max_r) {
    if (elapsed_sec < 30.0) {
        min_r = 1000;
        max_r = 2000;
    } else if (elapsed_sec < 90.0) {
        min_r = 2000;
        max_r = 4000;
    } else if (elapsed_sec < 180.0) {
        min_r = 4000;
        max_r = 7000;
    } else {
        min_r = 7000;
        max_r = 12000;
    }
}

} // namespace

ChestReward roll_chest_reward_for_profile(double elapsed_sec, const Profile& profile, std::mt19937& rng) {
    ChestReward reward = roll_chest_reward(elapsed_sec, rng);
    std::uniform_real_distribution<double> chance_dist(0.0, 1.0);
    const double p = chance_dist(rng);

    if (p < WHEEL_REVIVE_CHANCE) {
        if (!profile.has_revive_token) {
            reward.kind = WheelRewardKind::ReviveToken;
            reward.money = 0;
        } else {
            reward.kind = WheelRewardKind::BonusMoney;
            reward.money += roll_100_step(REVIVE_OWNED_BONUS_MIN, REVIVE_OWNED_BONUS_MAX, rng);
        }
    } else if (p < WHEEL_REVIVE_CHANCE + WHEEL_TEMP_DJ_CHANCE) {
        if (!profile.has_double_jump && !profile.temp_double_jump) {
            reward.kind = WheelRewardKind::TempDoubleJump;
            reward.money = 0;
        } else {
            reward.kind = WheelRewardKind::BonusMoney;
            reward.money += roll_100_step(DJ_OWNED_BONUS_MIN, DJ_OWNED_BONUS_MAX, rng);
        }
    } else {
        reward.kind = WheelRewardKind::Money;
    }
    return reward;
}

ChestWheel build_chest_wheel(double elapsed_sec, const ChestReward& winning_reward,
                             const Profile& profile, std::mt19937& rng) {
    ChestWheel wheel{};
    wheel.winner_index = WHEEL_WINNER_INDEX;
    tier_reward_bounds(elapsed_sec, wheel.min_reward, wheel.max_reward);

    wheel.slots.resize(static_cast<std::size_t>(WHEEL_SLOT_COUNT));
    for (int i = 0; i < WHEEL_SLOT_COUNT; ++i) {
        wheel.slots[static_cast<std::size_t>(i)] = WheelSlot{
            WheelRewardKind::Money,
            roll_100_step(wheel.min_reward, wheel.max_reward, rng)
        };
    }

    // Sprinkle rare teaser tiles at distinct non-winner indices.
    std::uniform_int_distribution<int> idx_dist(0, WHEEL_SLOT_COUNT - 1);
    auto pick_free_index = [&](const std::vector<int>& used) {
        for (int tries = 0; tries < 64; ++tries) {
            const int candidate = idx_dist(rng);
            if (candidate == wheel.winner_index) {
                continue;
            }
            if (std::find(used.begin(), used.end(), candidate) == used.end()) {
                return candidate;
            }
        }
        return (wheel.winner_index + 1) % WHEEL_SLOT_COUNT;
    };

    std::vector<int> used;
    const int rv_idx = pick_free_index(used);
    used.push_back(rv_idx);
    if (!profile.has_revive_token) {
        wheel.slots[static_cast<std::size_t>(rv_idx)] = WheelSlot{WheelRewardKind::ReviveToken, 0};
    } else {
        wheel.slots[static_cast<std::size_t>(rv_idx)] = WheelSlot{
            WheelRewardKind::BonusMoney,
            wheel.min_reward + roll_100_step(REVIVE_OWNED_BONUS_MIN, REVIVE_OWNED_BONUS_MAX, rng)
        };
    }

    for (int t = 0; t < 3; ++t) {
        const int dj_idx = pick_free_index(used);
        used.push_back(dj_idx);
        if (!profile.has_double_jump) {
            wheel.slots[static_cast<std::size_t>(dj_idx)] = WheelSlot{WheelRewardKind::TempDoubleJump, 0};
        } else {
            wheel.slots[static_cast<std::size_t>(dj_idx)] = WheelSlot{
                WheelRewardKind::BonusMoney,
                wheel.min_reward + roll_100_step(DJ_OWNED_BONUS_MIN, DJ_OWNED_BONUS_MAX, rng)
            };
        }
    }

    wheel.slots[static_cast<std::size_t>(wheel.winner_index)] = WheelSlot{
        winning_reward.kind,
        winning_reward.money
    };
    return wheel;
}

bool needs_age_prompt(const Profile& profile) {
    return profile.age < MIN_PLAYER_AGE || profile.age > MAX_PLAYER_AGE;
}

bool set_player_age(Profile& profile, int age) {
    if (age < MIN_PLAYER_AGE || age > MAX_PLAYER_AGE) {
        return false;
    }
    profile.age = age;
    return true;
}

void finish_run(GameState& g) {
    g.phase = GamePhase::Broken;
    g.health = 0;
    g.events.car_broken = true;
    g.last_chest = roll_chest_reward_for_profile(g.elapsed_sec, g.profile, g.rng);
    g.last_wheel = build_chest_wheel(g.elapsed_sec, g.last_chest, g.profile, g.rng);
    switch (g.last_chest.kind) {
    case WheelRewardKind::ReviveToken:
        g.profile.has_revive_token = true;
        break;
    case WheelRewardKind::TempDoubleJump:
        g.profile.temp_double_jump = true;
        break;
    case WheelRewardKind::Money:
    case WheelRewardKind::BonusMoney:
        g.profile.money += g.last_chest.money;
        break;
    }
    const auto final_score = static_cast<std::int64_t>(g.score);
    if (final_score > g.profile.best_score) {
        g.profile.best_score = final_score;
    }
}

bool buy_double_jump(Profile& profile) {
    if (profile.has_double_jump || profile.money < DOUBLE_JUMP_PRICE) {
        return false;
    }
    profile.money -= DOUBLE_JUMP_PRICE;
    profile.has_double_jump = true;
    return true;
}

std::int64_t jump_upgrade_price(int current_level) {
    static constexpr std::int64_t PRICES[MAX_JUMP_LEVEL] = {20000, 40000, 80000, 160000, 200000};
    if (current_level < 0 || current_level >= MAX_JUMP_LEVEL) {
        return 0;
    }
    return PRICES[current_level];
}

bool buy_jump_upgrade(Profile& profile) {
    const std::int64_t price = jump_upgrade_price(profile.jump_level);
    if (price <= 0 || profile.money < price) {
        return false;
    }
    profile.money -= price;
    profile.jump_level += 1;
    return true;
}

int max_health_for_armor(int armor_level) {
    const int lvl = std::clamp(armor_level, 0, MAX_ARMOR_LEVEL);
    if (lvl >= MAX_ARMOR_LEVEL) {
        return MAX_ARMOR_HEALTH;
    }
    return STARTING_HEALTH + lvl * ARMOR_HP_PER_LEVEL;
}

std::int64_t armor_upgrade_price(int current_level) {
    static constexpr std::int64_t PRICES[MAX_ARMOR_LEVEL] = {40000, 80000, 120000};
    if (current_level < 0 || current_level >= MAX_ARMOR_LEVEL) {
        return 0;
    }
    return PRICES[current_level];
}

bool buy_armor_upgrade(Profile& profile) {
    const std::int64_t price = armor_upgrade_price(profile.armor_level);
    if (price <= 0 || profile.money < price) {
        return false;
    }
    profile.money -= price;
    profile.armor_level += 1;
    return true;
}

std::int64_t revive_token_price(int purchases) {
    const std::int64_t raw = REVIVE_BASE_PRICE +
                             static_cast<std::int64_t>(std::max(0, purchases)) * REVIVE_PRICE_STEP;
    return std::min(REVIVE_MAX_PRICE, raw);
}

bool buy_revive_token(Profile& profile) {
    if (profile.has_revive_token) {
        return false;
    }
    const std::int64_t price = revive_token_price(profile.revive_purchases);
    if (profile.money < price) {
        return false;
    }
    profile.money -= price;
    profile.has_revive_token = true;
    profile.revive_purchases += 1;
    return true;
}

float engine_speed_mult(int engine_level) {
    const int lvl = std::clamp(engine_level, 0, MAX_ENGINE_LEVEL);
    return 1.0f + static_cast<float>(lvl) * ENGINE_SPEED_PER_LEVEL;
}

double engine_score_mult(int engine_level) {
    const int lvl = std::clamp(engine_level, 0, MAX_ENGINE_LEVEL);
    return 1.0 + static_cast<double>(lvl) * ENGINE_SCORE_PER_LEVEL;
}

double engine_income_mult(int engine_level) {
    const int lvl = std::clamp(engine_level, 0, MAX_ENGINE_LEVEL);
    return 1.0 + static_cast<double>(lvl) * ENGINE_INCOME_PER_LEVEL;
}

std::int64_t engine_upgrade_price(int current_level) {
    static constexpr std::int64_t PRICES[MAX_ENGINE_LEVEL] = {60000, 110000, 180000, 270000, 400000};
    if (current_level < 0 || current_level >= MAX_ENGINE_LEVEL) {
        return 0;
    }
    return PRICES[current_level];
}

bool buy_engine_upgrade(Profile& profile) {
    const std::int64_t price = engine_upgrade_price(profile.engine_level);
    if (price <= 0 || profile.money < price) {
        return false;
    }
    profile.money -= price;
    profile.engine_level += 1;
    return true;
}

bool buy_nitro_pack(Profile& profile) {
    if (profile.has_nitro_pack || profile.money < NITRO_PRICE) {
        return false;
    }
    profile.money -= NITRO_PRICE;
    profile.has_nitro_pack = true;
    return true;
}

std::string format_currency(std::int64_t amount) {
    if (amount < 0) {
        amount = 0;
    }
    if (amount < 1000) {
        return std::to_string(amount);
    }
    const std::int64_t rounded_tenths = (amount + 50) / 100;
    const std::int64_t whole = rounded_tenths / 10;
    const std::int64_t tenths = rounded_tenths % 10;
    if (tenths == 0) {
        return std::to_string(whole) + "K";
    }
    return std::to_string(whole) + "." + std::to_string(tenths) + "K";
}

Profile load_profile(const std::string& path) {
    Profile profile{};
    std::ifstream in(path);
    if (!in.is_open()) {
        return profile;
    }

    std::string line;
    bool got_money = false;
    bool got_best = false;
    bool got_music_muted = false;
    bool got_sfx_muted = false;
    bool legacy_muted = false;
    bool got_auto_revive = false;
    bool got_auto_nitro = false;
    bool legacy_auto_buy = false;
    std::int64_t parsed_money = profile.money;
    std::int64_t parsed_best = profile.best_score;

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        std::int64_t num = 0;
        if (key == "money" && parse_int64(value, num)) {
            parsed_money = num;
            got_money = true;
        } else if (key == "best_score" && parse_int64(value, num)) {
            parsed_best = num;
            got_best = true;
        } else if (key == "double_jump") {
            if (value == "1") {
                profile.has_double_jump = true;
            } else if (value == "0") {
                profile.has_double_jump = false;
            }
        } else if (key == "jump_level" && parse_int64(value, num) && num <= MAX_JUMP_LEVEL) {
            profile.jump_level = static_cast<int>(num);
        } else if (key == "music_muted") {
            if (value == "1") {
                profile.music_muted = true;
                got_music_muted = true;
            } else if (value == "0") {
                profile.music_muted = false;
                got_music_muted = true;
            }
        } else if (key == "sfx_muted") {
            if (value == "1") {
                profile.sfx_muted = true;
                got_sfx_muted = true;
            } else if (value == "0") {
                profile.sfx_muted = false;
                got_sfx_muted = true;
            }
        } else if (key == "muted") {
            if (value == "1") {
                legacy_muted = true;
            }
        } else if (key == "age" && parse_int64(value, num) &&
                   num >= MIN_PLAYER_AGE && num <= MAX_PLAYER_AGE) {
            profile.age = static_cast<int>(num);
        } else if (key == "armor_level" && parse_int64(value, num) && num <= MAX_ARMOR_LEVEL) {
            profile.armor_level = static_cast<int>(num);
        } else if (key == "revive_token") {
            if (value == "1") {
                profile.has_revive_token = true;
            } else if (value == "0") {
                profile.has_revive_token = false;
            }
        } else if (key == "revive_purchases" && parse_int64(value, num) && num <= 100000) {
            profile.revive_purchases = static_cast<int>(num);
        } else if (key == "temp_double_jump") {
            if (value == "1") {
                profile.temp_double_jump = true;
            } else if (value == "0") {
                profile.temp_double_jump = false;
            }
        } else if (key == "engine_level" && parse_int64(value, num) && num <= MAX_ENGINE_LEVEL) {
            profile.engine_level = static_cast<int>(num);
        } else if (key == "nitro_pack") {
            if (value == "1") {
                profile.has_nitro_pack = true;
            } else if (value == "0") {
                profile.has_nitro_pack = false;
            }
        } else if (key == "auto_buy_revive") {
            if (value == "1") {
                profile.auto_buy_revive = true;
                got_auto_revive = true;
            } else if (value == "0") {
                profile.auto_buy_revive = false;
                got_auto_revive = true;
            }
        } else if (key == "auto_buy_nitro") {
            if (value == "1") {
                profile.auto_buy_nitro = true;
                got_auto_nitro = true;
            } else if (value == "0") {
                profile.auto_buy_nitro = false;
                got_auto_nitro = true;
            }
        } else if (key == "auto_buy_consumables") {
            if (value == "1") {
                legacy_auto_buy = true;
            }
        }
    }

    if (legacy_muted && !got_music_muted && !got_sfx_muted) {
        profile.music_muted = true;
        profile.sfx_muted = true;
    }
    if (legacy_auto_buy && !got_auto_revive && !got_auto_nitro) {
        profile.auto_buy_revive = true;
        profile.auto_buy_nitro = true;
    }

    if (got_money) {
        profile.money = parsed_money;
    }
    if (got_best) {
        profile.best_score = parsed_best;
    }
    return profile;
}

bool save_profile(const std::string& path, const Profile& profile) {
    const std::string tmp_path = path + ".tmp";
    {
        std::ofstream out(tmp_path, std::ios::trunc);
        if (!out.is_open()) {
            return false;
        }
        out << "money=" << std::max<std::int64_t>(0, profile.money) << '\n';
        out << "best_score=" << std::max<std::int64_t>(0, profile.best_score) << '\n';
        out << "double_jump=" << (profile.has_double_jump ? 1 : 0) << '\n';
        out << "jump_level=" << std::clamp(profile.jump_level, 0, MAX_JUMP_LEVEL) << '\n';
        out << "music_muted=" << (profile.music_muted ? 1 : 0) << '\n';
        out << "sfx_muted=" << (profile.sfx_muted ? 1 : 0) << '\n';
        const int safe_age = (profile.age >= MIN_PLAYER_AGE && profile.age <= MAX_PLAYER_AGE) ? profile.age : 0;
        out << "age=" << safe_age << '\n';
        out << "armor_level=" << std::clamp(profile.armor_level, 0, MAX_ARMOR_LEVEL) << '\n';
        out << "revive_token=" << (profile.has_revive_token ? 1 : 0) << '\n';
        out << "revive_purchases=" << std::clamp(profile.revive_purchases, 0, 100000) << '\n';
        out << "temp_double_jump=" << (profile.temp_double_jump ? 1 : 0) << '\n';
        out << "engine_level=" << std::clamp(profile.engine_level, 0, MAX_ENGINE_LEVEL) << '\n';
        out << "nitro_pack=" << (profile.has_nitro_pack ? 1 : 0) << '\n';
        out << "auto_buy_revive=" << (profile.auto_buy_revive ? 1 : 0) << '\n';
        out << "auto_buy_nitro=" << (profile.auto_buy_nitro ? 1 : 0) << '\n';
        out.flush();
        if (!out.good()) {
            return false;
        }
    }

    std::error_code ec;
    std::filesystem::rename(tmp_path, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmp_path, path, ec);
        if (ec) {
            std::filesystem::remove(tmp_path, ec);
            return false;
        }
    }
    return true;
}

bool delete_profile_file(const std::string& path) {
    std::error_code ec1;
    std::error_code ec2;
    std::filesystem::remove(path, ec1);
    std::filesystem::remove(path + ".tmp", ec2);
    return !std::filesystem::exists(path, ec1);
}

} // namespace aerohop
