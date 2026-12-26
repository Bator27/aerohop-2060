#include "audio_synth.hpp"
#include "game.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

using namespace aerohop;

namespace {

constexpr float FIXED_DT = 1.0f / 60.0f;

void test_initial_state() {
    GameState g{};
    init_game(g, Profile{}, 1234);
    assert(needs_age_prompt(g.profile));
    assert(g.phase == GamePhase::AgePrompt);
    assert(g.health == STARTING_HEALTH);
    assert(g.profile.money == STARTING_MONEY);
    assert(g.profile.best_score == 0);
    assert(g.on_ground);

    assert(!set_player_age(g.profile, 0));
    assert(!set_player_age(g.profile, -5));
    assert(!set_player_age(g.profile, 121));
    assert(set_player_age(g.profile, 1));
    assert(g.profile.age == 1);
    assert(set_player_age(g.profile, 120));
    assert(g.profile.age == 120);
    assert(set_player_age(g.profile, 20));
    assert(g.profile.age == 20);
    assert(!needs_age_prompt(g.profile));

    GameState returning{};
    init_game(returning, g.profile, 1234);
    assert(returning.phase == GamePhase::SaloonStart);
}

void test_jump_heights() {
    // Short hop clears random car height while staying below overhead billboards.
    GameState short_g{};
    init_game(short_g, Profile{}, 1);
    start_run(short_g);
    short_g.spawn_timer = 999.0f;

    float min_short_y = short_g.car_y;
    for (int i = 0; i < 60; ++i) {
        update_game(short_g, InputState{i == 0, false}, FIXED_DT);
        min_short_y = std::min(min_short_y, short_g.car_y);
    }
    const float short_height = (ROAD_Y - CAR_H) - min_short_y;
    assert(short_height > 45.0f);
    assert(min_short_y > BILLBOARD_Y_LOW + BILLBOARD_H);
    assert(short_g.on_ground);

    // Full hold goes significantly higher, reaches high billboard altitude, and respects ceiling.
    GameState hold_g{};
    init_game(hold_g, Profile{}, 1);
    start_run(hold_g);
    hold_g.spawn_timer = 999.0f;

    float min_hold_y = hold_g.car_y;
    bool saw_bar_increase = false;
    for (int i = 0; i < 90; ++i) {
        update_game(hold_g, InputState{i == 0, true}, FIXED_DT);
        min_hold_y = std::min(min_hold_y, hold_g.car_y);
        if (hold_g.jump_bar_ratio > 0.9f) {
            saw_bar_increase = true;
        }
    }
    assert(saw_bar_increase);
    assert(min_hold_y < min_short_y - 50.0f);
    assert(min_hold_y < BILLBOARD_Y_HIGH + BILLBOARD_H);
    assert(min_hold_y >= MAX_AIR_Y - 0.1f);
    assert(min_hold_y + CAR_H - PLAYER_HITBOX_INSET > BILLBOARD_Y_HIGH);
}

void test_multiplier_and_income() {
    GameState g{};
    init_game(g, Profile{0, 0}, 42);
    start_run(g);
    g.spawn_timer = 999.0f;

    for (int i = 0; i < 60 * 60; ++i) {
        update_game(g, InputState{}, FIXED_DT);
        g.spawn_timer = 999.0f;
    }
    assert(std::abs(g.multiplier - 1.90) < 0.02);
    // Integral of 10 * (1 + 0.015t) from 0..60 is 10 * (60 + 27) = 870.
    assert(g.profile.money >= 865 && g.profile.money <= 875);

    for (int i = 0; i < 60 * 540; ++i) {
        update_game(g, InputState{}, FIXED_DT);
        g.spawn_timer = 999.0f;
    }
    assert(std::abs(g.multiplier - 10.0) < 0.05);
}

void test_random_car_collision_and_invuln() {
    GameState g{};
    init_game(g, Profile{200, 0}, 7);
    start_run(g);
    g.spawn_timer = 999.0f;

    g.hazards.push_back(Hazard{HazardType::RandomCar, Rect{CAR_X, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}});
    g.hazards.push_back(Hazard{HazardType::RandomCar, Rect{CAR_X, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}});

    update_game(g, InputState{}, FIXED_DT);
    assert(g.health == STARTING_HEALTH - RANDOM_CAR_HP_DAMAGE);
    assert(g.profile.money == 0); // Clamped at zero.
    assert(g.invuln_timer > 0.0f);

    // Second overlapping car during invulnerability must not deal immediate double damage.
    update_game(g, InputState{}, FIXED_DT);
    assert(g.health == STARTING_HEALTH - RANDOM_CAR_HP_DAMAGE);
}

void test_billboard_collision() {
    GameState g{};
    init_game(g, Profile{STARTING_MONEY, 0}, 9);
    start_run(g);
    g.spawn_timer = 999.0f;
    g.car_y = BILLBOARD_Y_HIGH + 20.0f;
    g.on_ground = false;

    const std::int64_t money_before = g.profile.money;
    g.hazards.push_back(Hazard{HazardType::Billboard, Rect{CAR_X, BILLBOARD_Y_HIGH, BILLBOARD_W, BILLBOARD_H}});
    update_game(g, InputState{}, FIXED_DT);

    assert(g.health == STARTING_HEALTH - BILLBOARD_HP_DAMAGE);
    assert(g.profile.money == money_before);
}

void test_breakdown_chests_and_restart() {
    std::mt19937 rng(99);
    const ChestReward bronze = roll_chest_reward(10.0, rng);
    assert(bronze.tier_name == "Bronze Chest" && bronze.money >= 1000 && bronze.money <= 2000);
    const ChestReward silver = roll_chest_reward(60.0, rng);
    assert(silver.tier_name == "Silver Chest" && silver.money >= 2000 && silver.money <= 4000);
    const ChestReward gold = roll_chest_reward(120.0, rng);
    assert(gold.tier_name == "Gold Chest" && gold.money >= 4000 && gold.money <= 7000);
    const ChestReward neon = roll_chest_reward(240.0, rng);
    assert(neon.tier_name == "Neon 2060 Chest" && neon.money >= 7000 && neon.money <= 12000);

    GameState g{};
    init_game(g, Profile{1000, 0}, 55);
    start_run(g);
    g.health = 10;
    g.score = 1234.0;
    g.elapsed_sec = 45.0;
    g.hazards.push_back(Hazard{HazardType::Billboard, Rect{CAR_X, BILLBOARD_Y_HIGH, BILLBOARD_W, BILLBOARD_H}});
    g.car_y = BILLBOARD_Y_HIGH + 10.0f;
    g.on_ground = false;

    update_game(g, InputState{}, FIXED_DT);
    assert(g.phase == GamePhase::Broken);
    assert(g.health == 0);
    assert(g.last_chest.tier_name == "Silver Chest");
    assert(g.profile.money == 1000 + g.last_chest.money);
    assert(g.profile.best_score == 1234);

    const std::int64_t saved_money = g.profile.money;
    start_run(g);
    assert(g.phase == GamePhase::Running);
    assert(g.health == STARTING_HEALTH);
    assert(g.score == 0.0);
    assert(g.speed == START_SPEED);
    assert(g.hazards.empty());
    assert(g.profile.money == saved_money);
}

void test_currency_formatting() {
    assert(format_currency(0) == "0");
    assert(format_currency(850) == "850");
    assert(format_currency(1000) == "1K");
    assert(format_currency(1500) == "1.5K");
    assert(format_currency(20000) == "20K");
}

void test_profile_persistence() {
    const std::string missing_path = "tmp_missing_aerohop_test.dat";
    const std::string test_path = "tmp_aerohop_test.dat";
    std::error_code ec;
    std::filesystem::remove(missing_path, ec);
    std::filesystem::remove(test_path, ec);

    const Profile defaults = load_profile(missing_path);
    assert(defaults.money == STARTING_MONEY);
    assert(defaults.best_score == 0);
    assert(!defaults.has_double_jump);
    assert(defaults.jump_level == 0);
    assert(!defaults.music_muted);
    assert(!defaults.sfx_muted);
    assert(defaults.age == 0);
    assert(defaults.armor_level == 0);
    assert(!defaults.has_revive_token);
    assert(defaults.revive_purchases == 0);
    assert(!defaults.temp_double_jump);
    assert(defaults.engine_level == 0);
    assert(!defaults.has_nitro_pack);

    const Profile saved{24500, 9876, true, 4, true, false, 20, 2, true, 3, true, 3, true};
    assert(save_profile(test_path, saved));
    const Profile loaded = load_profile(test_path);
    assert(loaded.money == 24500);
    assert(loaded.best_score == 9876);
    assert(loaded.has_double_jump);
    assert(loaded.jump_level == 4);
    assert(loaded.music_muted);
    assert(!loaded.sfx_muted);
    assert(loaded.age == 20);
    assert(loaded.armor_level == 2);
    assert(loaded.has_revive_token);
    assert(loaded.revive_purchases == 3);
    assert(loaded.temp_double_jump);
    assert(loaded.engine_level == 3);
    assert(loaded.has_nitro_pack);

    const Profile saved_sfx_only{1200, 100, false, 0, false, true, 0};
    assert(save_profile(test_path, saved_sfx_only));
    const Profile loaded_sfx_only = load_profile(test_path);
    assert(!loaded_sfx_only.has_double_jump);
    assert(loaded_sfx_only.jump_level == 0);
    assert(!loaded_sfx_only.music_muted);
    assert(loaded_sfx_only.sfx_muted);
    assert(loaded_sfx_only.age == 0);

    // Backward compatibility: older save file without new keys defaults safely.
    {
        std::ofstream legacy(test_path, std::ios::trunc);
        legacy << "money=4200\nbest_score=500\n";
    }
    const Profile legacy_loaded = load_profile(test_path);
    assert(legacy_loaded.money == 4200);
    assert(legacy_loaded.best_score == 500);
    assert(!legacy_loaded.has_double_jump);
    assert(legacy_loaded.jump_level == 0);
    assert(!legacy_loaded.music_muted);
    assert(!legacy_loaded.sfx_muted);
    assert(legacy_loaded.age == 0);

    // Legacy muted=1 migrates to both music_muted and sfx_muted.
    {
        std::ofstream legacy_mute(test_path, std::ios::trunc);
        legacy_mute << "money=2000\nbest_score=50\nmuted=1\n";
    }
    const Profile migrated = load_profile(test_path);
    assert(migrated.music_muted);
    assert(migrated.sfx_muted);

    // Corrupted / out-of-range values fall back safely to defaults.
    {
        std::ofstream bad(test_path, std::ios::trunc);
        bad << "money=-500\nbest_score=notanumber\ndouble_jump=maybe\njump_level=99\nmusic_muted=abc\nsfx_muted=xyz\nage=999\narmor_level=9\nrevive_token=maybe\nrevive_purchases=-5\ntemp_double_jump=huh\nengine_level=99\nnitro_pack=wat\n";
    }
    const Profile recovered = load_profile(test_path);
    assert(recovered.money == STARTING_MONEY);
    assert(recovered.best_score == 0);
    assert(!recovered.has_double_jump);
    assert(recovered.jump_level == 0);
    assert(!recovered.music_muted);
    assert(!recovered.sfx_muted);
    assert(recovered.age == 0);
    assert(recovered.armor_level == 0);
    assert(!recovered.has_revive_token);
    assert(recovered.revive_purchases == 0);
    assert(!recovered.temp_double_jump);
    assert(recovered.engine_level == 0);
    assert(!recovered.has_nitro_pack);

    {
        std::ofstream bad_age(test_path, std::ios::trunc);
        bad_age << "money=1500\nbest_score=10\nage=-3\n";
    }
    assert(load_profile(test_path).age == 0);

    std::filesystem::remove(test_path, ec);
}

void test_combo_and_convoy_spawns() {
    // Billboard height starts forgivingly high and drops toward BILLBOARD_Y_LOW at high score.
    assert(current_billboard_y(0.0) == BILLBOARD_Y_HIGH);
    assert(current_billboard_y(BILLBOARD_DROP_START_SCORE) == BILLBOARD_Y_HIGH);
    assert(current_billboard_y(BILLBOARD_DROP_FULL_SCORE) == BILLBOARD_Y_LOW);
    const float mid_y = current_billboard_y((BILLBOARD_DROP_START_SCORE + BILLBOARD_DROP_FULL_SCORE) * 0.5);
    assert(mid_y > BILLBOARD_Y_HIGH && mid_y < BILLBOARD_Y_LOW);

    // Verify relative speeds: overtake car < static billboard < oncoming car.
    GameState spd{};
    init_game(spd, Profile{}, 101);
    start_run(spd);
    spd.spawn_timer = 999.0f;
    spd.hazards.push_back(Hazard{HazardType::RandomCar, Rect{700.0f, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}, false, 0, false});
    spd.hazards.push_back(Hazard{HazardType::Billboard, Rect{700.0f, BILLBOARD_Y_HIGH, BILLBOARD_W, BILLBOARD_H}, false, 0, false});
    spd.hazards.push_back(Hazard{HazardType::RandomCar, Rect{700.0f, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}, false, 0, true});
    const float oncoming_before = spd.hazards[0].bounds.x;
    const float board_before = spd.hazards[1].bounds.x;
    const float overtake_before = spd.hazards[2].bounds.x;
    update_game(spd, InputState{}, FIXED_DT);
    const float oncoming_delta = oncoming_before - spd.hazards[0].bounds.x;
    const float board_delta = board_before - spd.hazards[1].bounds.x;
    const float overtake_delta = overtake_before - spd.hazards[2].bounds.x;
    assert(oncoming_delta > board_delta + 1.0f);
    assert(board_delta > overtake_delta + 1.0f);

    // Verify both traffic directions, combo convergence at CAR_X, and convoy spawning over a live run.
    GameState g{};
    init_game(g, Profile{}, 2026);
    start_run(g);

    bool saw_combo_convergence = false;
    bool saw_convoy = false;
    bool saw_oncoming = false;
    bool saw_overtake = false;
    bool seen_styles[NPC_VEHICLE_STYLES] = {};

    for (int i = 0; i < 60 * 90 && !(saw_combo_convergence && saw_convoy && saw_oncoming && saw_overtake); ++i) {
        g.invuln_timer = 1.0f; // Keep the car running while sampling spawns.
        update_game(g, InputState{}, FIXED_DT);

        for (std::size_t a = 0; a < g.hazards.size(); ++a) {
            if (g.hazards[a].type == HazardType::RandomCar) {
                if (g.hazards[a].style >= 0 && g.hazards[a].style < NPC_VEHICLE_STYLES) {
                    seen_styles[g.hazards[a].style] = true;
                }
                if (g.hazards[a].same_direction) {
                    saw_overtake = true;
                } else {
                    saw_oncoming = true;
                }
            }
            for (std::size_t b = a + 1; b < g.hazards.size(); ++b) {
                const Hazard& ha = g.hazards[a];
                const Hazard& hb = g.hazards[b];
                const bool horiz_overlap = ha.bounds.x < hb.bounds.x + hb.bounds.w &&
                                           ha.bounds.x + ha.bounds.w > hb.bounds.x;
                const bool near_player = ha.bounds.x < CAR_X + CAR_W + 120.0f &&
                                         ha.bounds.x + ha.bounds.w > CAR_X - 120.0f;
                if (ha.type != hb.type && horiz_overlap && near_player) {
                    saw_combo_convergence = true;
                }
                if (ha.type == HazardType::RandomCar && hb.type == HazardType::RandomCar) {
                    const float max_w = std::max(ha.bounds.w, hb.bounds.w);
                    const float dist = std::abs(ha.bounds.x - hb.bounds.x);
                    if (dist < max_w + CONVOY_CAR_GAP + 2.0f) {
                        assert(!horiz_overlap); // Convoy cars must never overlap.
                        saw_convoy = true;
                    }
                }
            }
        }
    }

    int distinct_styles = 0;
    for (bool s : seen_styles) {
        if (s) {
            ++distinct_styles;
        }
    }
    assert(distinct_styles >= 3);
    assert(saw_combo_convergence);
    assert(saw_convoy);
    assert(saw_oncoming);
    assert(saw_overtake);
}

void test_double_jump_shop_and_physics() {
    // Shop purchase validation.
    Profile poor{1000, 0, false};
    assert(!buy_double_jump(poor));
    assert(!poor.has_double_jump);
    assert(poor.money == 1000);

    Profile buyer{DOUBLE_JUMP_PRICE, 0, false};
    assert(buy_double_jump(buyer));
    assert(buyer.has_double_jump);
    assert(buyer.money == 0);
    assert(!buy_double_jump(buyer)); // Cannot buy twice.

    // Without upgrade, mid-air jump input is ignored.
    GameState no_dj{};
    init_game(no_dj, Profile{1000, 0, false}, 11);
    start_run(no_dj);
    no_dj.spawn_timer = 999.0f;
    update_game(no_dj, InputState{true, false}, FIXED_DT);
    for (int i = 0; i < 18; ++i) {
        update_game(no_dj, InputState{false, false}, FIXED_DT);
    }
    const float vy_before = no_dj.car_vy;
    update_game(no_dj, InputState{true, false}, FIXED_DT);
    assert(no_dj.car_vy > vy_before); // Gravity continued pulling downward.

    // With upgrade, mid-air jump boosts upward once, blocks triple jump, and resets on landing.
    GameState dj{};
    init_game(dj, Profile{0, 0, true}, 11);
    start_run(dj);
    dj.spawn_timer = 999.0f;
    update_game(dj, InputState{true, false}, FIXED_DT);
    for (int i = 0; i < 18; ++i) {
        update_game(dj, InputState{false, false}, FIXED_DT);
    }
    assert(!dj.on_ground && !dj.double_jump_used);
    update_game(dj, InputState{true, false}, FIXED_DT);
    assert(dj.double_jump_used);
    assert(dj.car_vy < -300.0f);

    // Attempt triple jump immediately — must not reset upward velocity again.
    const float after_dj_vy = dj.car_vy;
    update_game(dj, InputState{true, false}, FIXED_DT);
    assert(dj.car_vy > after_dj_vy);

    // Run until landing and confirm double_jump_used resets.
    for (int i = 0; i < 120 && !dj.on_ground; ++i) {
        update_game(dj, InputState{false, false}, FIXED_DT);
    }
    assert(dj.on_ground);
    assert(!dj.double_jump_used);
}

void test_jump_upgrade_shop_and_balance() {
    assert(jump_upgrade_price(0) == 20000);
    assert(jump_upgrade_price(1) == 40000);
    assert(jump_upgrade_price(2) == 80000);
    assert(jump_upgrade_price(3) == 160000);
    assert(jump_upgrade_price(4) == 200000);
    assert(jump_upgrade_price(5) == 0);

    Profile poor{19999, 0, false, 0};
    assert(!buy_jump_upgrade(poor));
    assert(poor.jump_level == 0);
    assert(poor.money == 19999);

    // Purchase all 5 levels (total 500000) and verify level 6 is blocked.
    Profile buyer{500000, 0, false, 0};
    for (int lvl = 0; lvl < MAX_JUMP_LEVEL; ++lvl) {
        assert(buy_jump_upgrade(buyer));
        assert(buyer.jump_level == lvl + 1);
    }
    assert(buyer.money == 0);
    assert(!buy_jump_upgrade(buyer));

    // Ascent cap sits slightly above BILLBOARD_Y_HIGH while hitbox bottom cannot vault over.
    assert(MAX_AIR_Y < BILLBOARD_Y_HIGH);

    // Lv 5 short tap must clear even a tall van (46 px) and stay beneath low billboards (303).
    GameState short_lv5{};
    init_game(short_lv5, Profile{0, 0, false, MAX_JUMP_LEVEL}, 5);
    start_run(short_lv5);
    short_lv5.spawn_timer = 999.0f;
    float min_short_lv5 = short_lv5.car_y;
    for (int i = 0; i < 80; ++i) {
        update_game(short_lv5, InputState{i == 0, false}, FIXED_DT);
        min_short_lv5 = std::min(min_short_lv5, short_lv5.car_y);
    }
    assert((ROAD_Y - CAR_H) - min_short_lv5 > 48.0f);
    assert(min_short_lv5 > BILLBOARD_Y_LOW + BILLBOARD_H);

    // Nerfed airborne leap speed surge & punchier km/h telemetry check (1.20x at Lv 5).
    GameState air_chk{};
    init_game(air_chk, Profile{0, 0, false, MAX_JUMP_LEVEL}, 5);
    assert(player_visual_x(air_chk) == SALOON_PARKED_X);
    start_run(air_chk);
    assert(air_chk.road_scroll == 0.0f);
    assert(air_chk.rollout_timer == SALOON_ROLLOUT_SEC);
    air_chk.spawn_timer = 999.0f;
    const float ground_spd = current_move_speed(air_chk);
    assert(std::abs(current_speed_kmh(air_chk) - 115.2f) < 0.2f);
    for (int i = 0; i < 60; ++i) {
        update_game(air_chk, InputState{}, FIXED_DT);
        air_chk.spawn_timer = 999.0f;
    }
    assert(air_chk.rollout_timer == 0.0f);
    assert(player_visual_x(air_chk) == CAR_X);
    assert(air_chk.distance_m > 31.5 && air_chk.distance_m < 33.5);
    assert(format_distance(0.0) == "0 m");
    assert(format_distance(450.4) == "450 m");
    assert(format_distance(1250.0) == "1.25 km");

    update_game(air_chk, InputState{true, true}, FIXED_DT);
    assert(!air_chk.on_ground);
    for (int i = 0; i < 18; ++i) {
        update_game(air_chk, InputState{false, true}, FIXED_DT);
        air_chk.spawn_timer = 999.0f;
    }
    assert(!air_chk.on_ground);
    assert(current_move_speed(air_chk) > ground_spd * 1.15f);
    assert(current_move_speed(air_chk) < ground_spd * 1.25f);

    // Full hold at Lv 5 leaps noticeably further forward than Lv 0,
    // still collides with high billboards, and never vaults over them.
    auto simulate_full_hold = [](int level, bool use_dj_at_apex, float& out_min_y, float& out_dist) {
        GameState g{};
        init_game(g, Profile{0, 0, use_dj_at_apex, level}, 5);
        start_run(g);
        g.spawn_timer = 999.0f;
        out_min_y = g.car_y;
        out_dist = 0.0f;
        bool dj_fired = false;
        bool left_ground = false;
        float start_scroll = g.road_scroll;
        for (int i = 0; i < 160; ++i) {
            const bool fire_dj = use_dj_at_apex && !dj_fired && i == 24;
            if (fire_dj) {
                dj_fired = true;
            }
            update_game(g, InputState{i == 0 || fire_dj, true}, FIXED_DT);
            out_min_y = std::min(out_min_y, g.car_y);
            if (!g.on_ground) {
                left_ground = true;
            } else if (left_ground) {
                out_dist = g.road_scroll - start_scroll;
                break;
            }
        }
    };

    float min_y_lv0 = 0.0f, min_y_lv5 = 0.0f, min_y_dj = 0.0f;
    float dist_lv0 = 0.0f, dist_lv5 = 0.0f, dist_dj = 0.0f;
    simulate_full_hold(0, false, min_y_lv0, dist_lv0);
    simulate_full_hold(MAX_JUMP_LEVEL, false, min_y_lv5, dist_lv5);
    simulate_full_hold(MAX_JUMP_LEVEL, true, min_y_dj, dist_dj);

    assert(min_y_lv5 < min_y_lv0 - 30.0f);
    assert(min_y_lv5 < BILLBOARD_Y_HIGH + BILLBOARD_H);
    assert(min_y_lv5 >= MAX_AIR_Y - 0.1f);
    assert(min_y_lv5 + CAR_H - PLAYER_HITBOX_INSET > BILLBOARD_Y_HIGH);
    assert(dist_lv5 > dist_lv0 * 1.20f);
    assert(dist_lv5 < dist_lv0 * 1.55f);

    // Even Lv 5 + Double Jump cannot exceed MAX_AIR_Y or vault over billboards.
    assert(min_y_dj >= MAX_AIR_Y - 0.1f);
    assert(min_y_dj + CAR_H - PLAYER_HITBOX_INSET > BILLBOARD_Y_HIGH);

    // Base Level 0 player must clear an oncoming 2-van convoy at START_SPEED
    // and a same-direction 2-van convoy once game speed reaches MIN_SAME_DIR_CONVOY_SPEED.
    auto check_convoy_clear = [](bool same_dir, double start_elapsed) {
        GameState convoy{};
        init_game(convoy, Profile{0, 0, false, 0}, 5);
        start_run(convoy);
        convoy.elapsed_sec = start_elapsed;
        convoy.speed = std::min(MAX_SPEED, START_SPEED + static_cast<float>(start_elapsed) * SPEED_ACCEL);
        convoy.spawn_timer = 999.0f;
        float van_w = 0.0f, van_h = 0.0f;
        npc_dimensions_for_style(1, van_w, van_h);
        const float lead_x = CAR_X + CAR_W + 58.0f;
        convoy.hazards.push_back(Hazard{HazardType::RandomCar, Rect{lead_x, ROAD_Y - van_h, van_w, van_h}, false, 0, same_dir, 1});
        convoy.hazards.push_back(Hazard{HazardType::RandomCar, Rect{lead_x + van_w + CONVOY_CAR_GAP, ROAD_Y - van_h, van_w, van_h}, false, 1, same_dir, 1});
        bool left_ground_c = false;
        bool landed_c = false;
        for (int i = 0; i < 160; ++i) {
            update_game(convoy, InputState{i == 0, true}, FIXED_DT);
            if (!convoy.on_ground) {
                left_ground_c = true;
            } else if (left_ground_c) {
                landed_c = true;
                break;
            }
        }
        assert(landed_c);
        assert(convoy.health == STARTING_HEALTH);
    };
    check_convoy_clear(false, 0.0);
    check_convoy_clear(true, static_cast<double>((MIN_SAME_DIR_CONVOY_SPEED - START_SPEED) / SPEED_ACCEL) + 1.0);
}

void test_run_events() {
    GameState g{};
    init_game(g, Profile{STARTING_MONEY, 0, true, 0, false}, 321);
    start_run(g);
    g.spawn_timer = 999.0f;

    // Ground jump event fires on press tick and clears next tick.
    update_game(g, InputState{true, false}, FIXED_DT);
    assert(g.events.jumped);
    assert(!g.events.double_jumped);
    assert(!g.events.landed);
    update_game(g, InputState{false, false}, FIXED_DT);
    assert(!g.events.jumped);

    // Double jump event fires once mid-air.
    update_game(g, InputState{true, false}, FIXED_DT);
    assert(g.events.double_jumped);
    assert(!g.events.jumped);
    update_game(g, InputState{false, false}, FIXED_DT);
    assert(!g.events.double_jumped);

    // Landing event captures positive downward impact velocity and resets on the next tick.
    bool saw_land = false;
    for (int i = 0; i < 160; ++i) {
        update_game(g, InputState{false, false}, FIXED_DT);
        if (g.events.landed) {
            saw_land = true;
            assert(g.events.land_impact_vy > 0.0f);
            update_game(g, InputState{false, false}, FIXED_DT);
            assert(!g.events.landed);
            break;
        }
    }
    assert(saw_land);

    // Random car collision event.
    g.hazards.push_back(Hazard{HazardType::RandomCar, Rect{CAR_X, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}});
    update_game(g, InputState{}, FIXED_DT);
    assert(g.events.hit_car);
    assert(!g.events.hit_billboard);
    assert(!g.events.car_broken);
    update_game(g, InputState{}, FIXED_DT);
    assert(!g.events.hit_car);

    // Billboard collision & car_broken event.
    g.invuln_timer = 0.0f;
    g.health = 20;
    g.car_y = BILLBOARD_Y_HIGH + 10.0f;
    g.on_ground = false;
    g.hazards.clear();
    g.hazards.push_back(Hazard{HazardType::Billboard, Rect{CAR_X, BILLBOARD_Y_HIGH, BILLBOARD_W, BILLBOARD_H}});
    update_game(g, InputState{}, FIXED_DT);
    assert(g.events.hit_billboard);
    assert(!g.events.hit_car);
    assert(g.events.car_broken);
    assert(g.phase == GamePhase::Broken);

    update_game(g, InputState{}, FIXED_DT);
    assert(!g.events.hit_billboard);
    assert(!g.events.car_broken);
}

void test_chest_wheelspin() {
    assert(WHEEL_REVIVE_CHANCE <= 0.01);
    assert(WHEEL_TEMP_DJ_CHANCE <= 0.10);

    std::mt19937 rng(777);
    const Profile fresh{1000, 0, false, 0, false, false, 20, 0, false, 0, false};
    const double times[4] = {10.0, 60.0, 120.0, 240.0};
    for (double t : times) {
        const ChestReward reward = roll_chest_reward(t, rng);
        const ChestWheel wheel = build_chest_wheel(t, reward, fresh, rng);
        assert(static_cast<int>(wheel.slots.size()) == WHEEL_SLOT_COUNT);
        assert(wheel.winner_index == WHEEL_WINNER_INDEX);
        assert(wheel.slots[static_cast<std::size_t>(wheel.winner_index)].money == reward.money);
        assert(wheel.slots[static_cast<std::size_t>(wheel.winner_index)].kind == reward.kind);
        for (const WheelSlot& s : wheel.slots) {
            if (s.kind == WheelRewardKind::Money) {
                assert(s.money >= wheel.min_reward && s.money <= wheel.max_reward);
            }
        }
    }

    // Verify drop probabilities across 10,000 rolls on a fresh profile.
    int revive_drops = 0;
    int temp_dj_drops = 0;
    for (int i = 0; i < 10000; ++i) {
        const ChestReward r = roll_chest_reward_for_profile(60.0, fresh, rng);
        if (r.kind == WheelRewardKind::ReviveToken) {
            ++revive_drops;
        } else if (r.kind == WheelRewardKind::TempDoubleJump) {
            ++temp_dj_drops;
        }
    }
    assert(revive_drops >= 40 && revive_drops <= 150);
    assert(temp_dj_drops >= 600 && temp_dj_drops <= 1000);

    // Owned permanent Double Jump & Revive Token convert rare drops into bonus cash.
    const Profile maxed_perks{1000, 0, true, 0, false, false, 20, 0, true, 0, false};
    int bonus_drops = 0;
    for (int i = 0; i < 2000; ++i) {
        const ChestReward r = roll_chest_reward_for_profile(60.0, maxed_perks, rng);
        assert(r.kind != WheelRewardKind::TempDoubleJump);
        assert(r.kind != WheelRewardKind::ReviveToken);
        if (r.kind == WheelRewardKind::BonusMoney) {
            assert(r.money >= 2000 + DJ_OWNED_BONUS_MIN);
            assert(r.money <= 4000 + REVIVE_OWNED_BONUS_MAX);
            ++bonus_drops;
        }
    }
    assert(bonus_drops > 50);

    // 1-run temporary Double Jump lifecycle.
    GameState g{};
    Profile tmp_dj = fresh;
    tmp_dj.temp_double_jump = true;
    init_game(g, tmp_dj, 88);
    start_run(g);
    assert(has_active_double_jump(g));
    assert(!g.profile.temp_double_jump); // Consumed on run start.
    g.spawn_timer = 999.0f;
    update_game(g, InputState{true, false}, FIXED_DT);
    update_game(g, InputState{false, false}, FIXED_DT);
    update_game(g, InputState{true, false}, FIXED_DT);
    assert(g.events.double_jumped);

    // Second run no longer has temporary Double Jump.
    start_run(g);
    assert(!has_active_double_jump(g));

    g.elapsed_sec = 45.0;
    finish_run(g);
    assert(static_cast<int>(g.last_wheel.slots.size()) == WHEEL_SLOT_COUNT);
    assert(g.last_wheel.slots[static_cast<std::size_t>(g.last_wheel.winner_index)].money == g.last_chest.money);
    assert(g.last_wheel.slots[static_cast<std::size_t>(g.last_wheel.winner_index)].kind == g.last_chest.kind);
}

void test_armor_and_revive_shop() {
    assert(max_health_for_armor(0) == 100);
    assert(max_health_for_armor(1) == 133);
    assert(max_health_for_armor(2) == 166);
    assert(max_health_for_armor(3) == 200);

    assert(armor_upgrade_price(0) == 40000);
    assert(armor_upgrade_price(1) == 80000);
    assert(armor_upgrade_price(2) == 120000);
    assert(armor_upgrade_price(3) == 0);

    // Purchase all 3 armor levels (240000 total) and block level 4.
    Profile arm{240000, 0};
    assert(buy_armor_upgrade(arm) && arm.armor_level == 1);
    assert(buy_armor_upgrade(arm) && arm.armor_level == 2);
    assert(buy_armor_upgrade(arm) && arm.armor_level == 3);
    assert(arm.money == 0);
    assert(!buy_armor_upgrade(arm));

    // Revive token pricing & max-1 inventory rule.
    assert(revive_token_price(0) == 50000);
    assert(revive_token_price(1) == 60000);
    assert(revive_token_price(2) == 70000);
    assert(revive_token_price(15) == 200000);
    assert(revive_token_price(16) == 200000);
    assert(revive_token_price(100) == 200000);

    Profile rev{120000, 0, false, 0, false, false, 20, 3, false, 0};
    assert(buy_revive_token(rev));
    assert(rev.has_revive_token);
    assert(rev.revive_purchases == 1);
    assert(rev.money == 70000);
    assert(!buy_revive_token(rev)); // Max 1 in inventory!
    assert(rev.money == 70000);

    // Verify fatal hit consumes token, restores full 200 HP, keeps Running, and grants invuln.
    GameState g{};
    init_game(g, rev, 123);
    start_run(g);
    assert(g.health == 200);
    g.spawn_timer = 999.0f;
    g.health = 20;
    g.hazards.push_back(Hazard{HazardType::RandomCar, Rect{CAR_X, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}});
    update_game(g, InputState{}, FIXED_DT);

    assert(g.phase == GamePhase::Running);
    assert(g.events.revived);
    assert(!g.events.car_broken);
    assert(!g.profile.has_revive_token);
    assert(g.health == 200);
    assert(g.invuln_timer >= REVIVE_INVULN_DURATION - 0.05f);

    // Next token costs 60000 (+10K escalation); RandomCar collision also subtracted 300 penalty.
    assert(revive_token_price(g.profile.revive_purchases) == 60000);
    assert(buy_revive_token(g.profile));
    assert(g.profile.money == 70000 - RANDOM_CAR_MONEY_PENALTY - 60000);
    assert(g.profile.revive_purchases == 2);

    // Second fatal hit without token breaks the car normally.
    g.profile.has_revive_token = false;
    g.invuln_timer = 0.0f;
    g.health = 10;
    g.hazards.clear();
    g.hazards.push_back(Hazard{HazardType::RandomCar, Rect{CAR_X, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}});
    update_game(g, InputState{}, FIXED_DT);
    assert(g.phase == GamePhase::Broken);
    assert(g.events.car_broken);
}

void test_nitro_and_engine_tuning() {
    // Engine Tuning prices & multipliers.
    assert(engine_upgrade_price(0) == 60000);
    assert(engine_upgrade_price(1) == 110000);
    assert(engine_upgrade_price(2) == 180000);
    assert(engine_upgrade_price(3) == 270000);
    assert(engine_upgrade_price(4) == 400000);
    assert(engine_upgrade_price(5) == 0);
    assert(std::abs(engine_speed_mult(0) - 1.00f) < 0.001f);
    assert(std::abs(engine_speed_mult(5) - 1.30f) < 0.001f);
    assert(std::abs(engine_score_mult(0) - 1.00) < 0.001);
    assert(std::abs(engine_score_mult(5) - 2.25) < 0.001);
    assert(std::abs(engine_income_mult(0) - 1.00) < 0.001);
    assert(std::abs(engine_income_mult(5) - 1.50) < 0.001);

    // Purchase all 5 engine levels (1,020,000 total) and block level 6.
    Profile eng{1020000, 0};
    for (int lv = 0; lv < MAX_ENGINE_LEVEL; ++lv) {
        assert(buy_engine_upgrade(eng));
        assert(eng.engine_level == lv + 1);
    }
    assert(eng.money == 0);
    assert(!buy_engine_upgrade(eng));

    // Compare score/income/speed vs Lv 0 over 2 seconds.
    GameState g0{}, g5{};
    init_game(g0, Profile{0, 0}, 19);
    init_game(g5, eng, 19);
    start_run(g0);
    start_run(g5);
    g0.spawn_timer = 999.0f;
    g5.spawn_timer = 999.0f;
    assert(g5.speed > g0.speed * 1.29f);
    for (int i = 0; i < 120; ++i) {
        update_game(g0, InputState{}, FIXED_DT);
        update_game(g5, InputState{}, FIXED_DT);
    }
    assert(g5.score > g0.score * 2.20);
    assert(g5.profile.money > g0.profile.money);

    // Nitro Boost pack purchase, 1-pack limit, 5 charges per run, speed/score/shield.
    Profile np{NITRO_PRICE, 0};
    assert(buy_nitro_pack(np));
    assert(np.has_nitro_pack);
    assert(np.money == 0);
    assert(!buy_nitro_pack(np));

    GameState gn{};
    init_game(gn, np, 33);
    start_run(gn);
    assert(gn.nitro_charges == NITRO_CHARGES_PER_PACK);
    assert(!gn.profile.has_nitro_pack);
    gn.spawn_timer = 999.0f;

    const float base_spd = current_move_speed(gn);
    update_game(gn, InputState{false, false, true}, FIXED_DT);
    assert(gn.events.nitro_activated);
    assert(gn.nitro_charges == NITRO_CHARGES_PER_PACK - 1);
    assert(gn.nitro_timer > 0.0f);
    for (int i = 0; i < 18; ++i) {
        update_game(gn, InputState{}, FIXED_DT);
        gn.spawn_timer = 999.0f;
    }
    assert(current_move_speed(gn) > base_spd * 1.35f);

    // Regression: jumping during active Nitro (even at Lv 5 Jump Suspension) must not stack speed multipliers.
    gn.profile.jump_level = MAX_JUMP_LEVEL;
    update_game(gn, InputState{true, false}, FIXED_DT);
    assert(!gn.on_ground);
    assert(gn.speed_boost_mult <= NITRO_SPEED_MULT + 0.01f);
    for (int i = 0; i < 45; ++i) {
        update_game(gn, InputState{}, FIXED_DT);
        gn.spawn_timer = 999.0f;
        assert(gn.speed_boost_mult <= NITRO_SPEED_MULT + 0.01f);
    }
    assert(gn.on_ground);

    // Regression: Nitro expiry eases speed down smoothly instead of snapping in one frame.
    while (gn.nitro_timer > FIXED_DT) {
        update_game(gn, InputState{}, FIXED_DT);
        gn.spawn_timer = 999.0f;
    }
    const float kmh_before_expiry = current_speed_kmh(gn);
    update_game(gn, InputState{}, FIXED_DT);
    assert(gn.nitro_timer == 0.0f);
    const float kmh_drop = kmh_before_expiry - current_speed_kmh(gn);
    assert(kmh_drop < 12.0f);
    for (int i = 0; i < 90; ++i) {
        update_game(gn, InputState{}, FIXED_DT);
        gn.spawn_timer = 999.0f;
    }
    assert(gn.on_ground);
    assert(gn.speed_boost_mult < 1.02f);

    // Shield blocks collision during active nitro.
    gn.profile.jump_level = 0;
    update_game(gn, InputState{false, false, true}, FIXED_DT);
    assert(gn.events.nitro_activated);
    gn.hazards.push_back(Hazard{HazardType::RandomCar, Rect{CAR_X, ROAD_Y - RANDOM_CAR_H, RANDOM_CAR_W, RANDOM_CAR_H}});
    update_game(gn, InputState{}, FIXED_DT);
    assert(gn.health == STARTING_HEALTH);

    // Burn remaining 3 charges and verify 6th press does nothing.
    for (int c = 0; c < 3; ++c) {
        gn.nitro_timer = 0.0f;
        update_game(gn, InputState{false, false, true}, FIXED_DT);
        assert(gn.events.nitro_activated);
    }
    assert(gn.nitro_charges == 0);
    gn.nitro_timer = 0.0f;
    update_game(gn, InputState{false, false, true}, FIXED_DT);
    assert(!gn.events.nitro_activated);

    // Next run has 0 nitro charges.
    start_run(gn);
    assert(gn.nitro_charges == 0);
}

void test_auto_buy_consumables() {
    // Independent persistence check.
    const std::string tmp_save = "test_autobuy_tmp.dat";
    Profile p{};
    p.money = 200000;
    p.auto_buy_revive = true;
    p.auto_buy_nitro = false;
    assert(save_profile(tmp_save, p));
    const Profile loaded_r = load_profile(tmp_save);
    assert(loaded_r.auto_buy_revive);
    assert(!loaded_r.auto_buy_nitro);

    p.auto_buy_revive = false;
    p.auto_buy_nitro = true;
    assert(save_profile(tmp_save, p));
    const Profile loaded_n = load_profile(tmp_save);
    assert(!loaded_n.auto_buy_revive);
    assert(loaded_n.auto_buy_nitro);
    {
        std::ofstream tmp_out(tmp_save + ".tmp", std::ios::trunc);
        tmp_out << "stale=1\n";
    }
    assert(delete_profile_file(tmp_save));
    const Profile after_del = load_profile(tmp_save);
    assert(needs_age_prompt(after_del));
    assert(after_del.money == STARTING_MONEY);

    // Legacy combined key migration check.
    const std::string legacy_save = "test_autobuy_legacy.dat";
    {
        std::ofstream out(legacy_save, std::ios::trunc);
        out << "money=150000\nauto_buy_consumables=1\n";
    }
    const Profile migrated = load_profile(legacy_save);
    assert(migrated.auto_buy_revive);
    assert(migrated.auto_buy_nitro);
    std::remove(legacy_save.c_str());

    // Both off: start_run buys nothing.
    GameState g_off{};
    Profile p_off{};
    p_off.money = 200000;
    init_game(g_off, p_off, 10);
    start_run(g_off);
    assert(g_off.profile.money == 200000);
    assert(!g_off.profile.has_revive_token);
    assert(g_off.nitro_charges == 0);

    // Only Revive auto-buy enabled.
    GameState g_rev{};
    init_game(g_rev, loaded_r, 11);
    start_run(g_rev);
    assert(g_rev.profile.money == 150000);
    assert(g_rev.profile.has_revive_token);
    assert(g_rev.profile.revive_purchases == 1);
    assert(g_rev.nitro_charges == 0);

    // Only Nitro auto-buy enabled.
    GameState g_nit{};
    init_game(g_nit, loaded_n, 12);
    start_run(g_nit);
    assert(g_nit.profile.money == 100000);
    assert(!g_nit.profile.has_revive_token);
    assert(g_nit.nitro_charges == NITRO_CHARGES_PER_PACK);
    assert(!g_nit.profile.has_nitro_pack);

    // Both on with 200000: buys both Revive (50000) + Nitro (100000).
    GameState g_both{};
    Profile p_both{};
    p_both.money = 200000;
    p_both.auto_buy_revive = true;
    p_both.auto_buy_nitro = true;
    init_game(g_both, p_both, 13);
    start_run(g_both);
    assert(g_both.profile.money == 50000);
    assert(g_both.profile.has_revive_token);
    assert(g_both.profile.revive_purchases == 1);
    assert(g_both.nitro_charges == NITRO_CHARGES_PER_PACK);
    assert(!g_both.profile.has_nitro_pack);

    // Both on when Revive already owned (120000): skips Revive, buys only Nitro (100000).
    g_both.profile.money = 120000;
    start_run(g_both);
    assert(g_both.profile.money == 20000);
    assert(g_both.profile.has_revive_token);
    assert(g_both.profile.revive_purchases == 1);
    assert(g_both.nitro_charges == NITRO_CHARGES_PER_PACK);

    // Both on with 70000 and no Revive (Revive #2 costs 60000, Nitro 100000): buys Revive only.
    g_both.profile.has_revive_token = false;
    g_both.profile.money = 70000;
    start_run(g_both);
    assert(g_both.profile.money == 10000);
    assert(g_both.profile.has_revive_token);
    assert(g_both.profile.revive_purchases == 2);
    assert(g_both.nitro_charges == 0);

    // Both on with 5000 and no Revive: buys neither.
    g_both.profile.has_revive_token = false;
    g_both.profile.money = 5000;
    start_run(g_both);
    assert(g_both.profile.money == 5000);
    assert(!g_both.profile.has_revive_token);
    assert(g_both.nitro_charges == 0);
}

void test_procedural_audio_synth() {
    const int count = static_cast<int>(SfxId::Count);
    assert(count == 17);

    for (int i = 0; i < count; ++i) {
        const auto id = static_cast<SfxId>(i);
        const PcmBuffer pcm = synth_sfx(id);
        assert(pcm.sample_rate == AUDIO_SAMPLE_RATE);
        assert(pcm.samples.size() >= 1500);

        double sum = 0.0;
        double sum_sq = 0.0;
        int peak = 0;
        for (std::int16_t s : pcm.samples) {
            const int v = static_cast<int>(s);
            sum += static_cast<double>(v);
            sum_sq += static_cast<double>(v) * static_cast<double>(v);
            peak = std::max(peak, std::abs(v));
        }

        const double n = static_cast<double>(pcm.samples.size());
        const double mean = sum / n;
        const double rms = std::sqrt(sum_sq / n);

        assert(rms > 500.0);
        assert(peak >= 4000 && peak <= 32500);
        assert(std::abs(mean) < 1500.0);

        if (is_looping_sfx(id)) {
            const int boundary_diff = std::abs(static_cast<int>(pcm.samples.front()) -
                                               static_cast<int>(pcm.samples.back()));
            assert(boundary_diff < 2500);
        }

        if (id == SfxId::DoubleJump) {
            const std::size_t attack_window = std::min<std::size_t>(pcm.samples.size(), 661); // 15 ms at 44.1 kHz.
            int attack_peak = 0;
            for (std::size_t j = 0; j < attack_window; ++j) {
                attack_peak = std::max(attack_peak, std::abs(static_cast<int>(pcm.samples[j])));
            }
            assert(attack_peak >= static_cast<int>(static_cast<double>(peak) * 0.55));
        }
    }
}

} // namespace

int main() {
    test_initial_state();
    test_jump_heights();
    test_multiplier_and_income();
    test_random_car_collision_and_invuln();
    test_billboard_collision();
    test_breakdown_chests_and_restart();
    test_currency_formatting();
    test_profile_persistence();
    test_combo_and_convoy_spawns();
    test_double_jump_shop_and_physics();
    test_jump_upgrade_shop_and_balance();
    test_run_events();
    test_chest_wheelspin();
    test_armor_and_revive_shop();
    test_nitro_and_engine_tuning();
    test_auto_buy_consumables();
    test_procedural_audio_synth();
    std::cout << "All 17 AeroHop 2060 tests passed.\n";
    return 0;
}
