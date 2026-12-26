#pragma once

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace aerohop {

// Virtual 16:9 canvas coordinates scaled to fit desktop windows and phone screens.
inline constexpr float VIRTUAL_W = 960.0f;
inline constexpr float VIRTUAL_H = 540.0f;
inline constexpr float ROAD_Y = 430.0f;
inline constexpr float CEILING_Y = 72.0f;

inline constexpr float CAR_X = 150.0f;
inline constexpr float SALOON_PARKED_X = 82.0f;
inline constexpr float SALOON_ROLLOUT_SEC = 0.85f;
inline constexpr float CAR_W = 84.0f;
inline constexpr float CAR_H = 38.0f;

// Jump physics: tightened base arc so unupgraded jumps feel crisp and earned.
inline constexpr float JUMP_INITIAL_VEL = -472.0f;
inline constexpr float DOUBLE_JUMP_VEL = -380.0f;
inline constexpr float DOUBLE_JUMP_HOLD_START_RATIO = 0.55f;
inline constexpr float MAX_JUMP_HOLD_SEC = 0.42f;
inline constexpr float HOLD_GRAVITY = 520.0f;
inline constexpr float GRAVITY = 1650.0f;
inline constexpr float FALL_GRAVITY = 1760.0f;

// Smooth kinematic ascent cap: car_y >= MAX_AIR_Y (28 px above BILLBOARD_Y_HIGH,
// while the car hitbox bottom stays at >= 196 > 192 so billboards cannot be vaulted).
inline constexpr float MAX_AIR_Y = 164.0f;
inline constexpr float BASE_GLIDE_APEX_Y = 216.0f;
inline constexpr float GLIDE_APEX_STEP_Y = 7.5f;

// Moderate airborne forward leap surge (scales gently with jump_level).
inline constexpr float AIR_SPEED_MULT_BASE = 1.09f;
inline constexpr float AIR_SPEED_MULT_PER_LEVEL = 0.024f;

// 5-stage jump suspension upgrade: controlled distance & hang-time gain.
inline constexpr int MAX_JUMP_LEVEL = 5;
inline constexpr float JUMP_VEL_PER_LEVEL = 3.0f;
inline constexpr float JUMP_HOLD_SEC_PER_LEVEL = 0.048f;
inline constexpr float JUMP_HOLD_GRAV_PER_LEVEL = 16.0f;
inline constexpr float JUMP_FALL_GRAV_PER_LEVEL = 65.0f;

// Telemetry scale: 320 px/s = 32 m/s = 115 km/h; 920 px/s = 331 km/h.
inline constexpr float PIXELS_PER_METRE = 10.0f;

inline constexpr int NPC_VEHICLE_STYLES = 4; // 0=Sedan, 1=Van, 2=Sportster, 3=Pickup
inline constexpr int NPC_COLOUR_COUNT = 6;

inline constexpr float START_SPEED = 320.0f;
inline constexpr float MAX_SPEED = 920.0f;
inline constexpr float SPEED_ACCEL = 4.5f;
inline constexpr float BOOST_RAMP_UP_RATE = 9.0f;
inline constexpr float BOOST_RAMP_DOWN_RATE = 3.8f;
inline constexpr float TRAFFIC_EXTRA_SPEED = 115.0f;
inline constexpr float TRAFFIC_OVERTAKE_SPEED = 65.0f;
inline constexpr float MIN_OVERTAKE_REL_SPEED = 120.0f;
inline constexpr float MIN_SAME_DIR_CONVOY_SPEED = 440.0f;

// Core numbers from aerohop-2060-design-summary.md.
inline constexpr int STARTING_HEALTH = 100;
inline constexpr std::int64_t STARTING_MONEY = 1000;
inline constexpr double BASE_INCOME_PER_SEC = 10.0;
inline constexpr double MULTIPLIER_PER_SEC = 0.015;
inline constexpr double SCORE_PER_SEC_BASE = 25.0;

inline constexpr float RANDOM_CAR_W = 78.0f;
inline constexpr float RANDOM_CAR_H = 38.0f;
inline constexpr float CONVOY_CAR_GAP = 16.0f;
inline constexpr int RANDOM_CAR_HP_DAMAGE = 34;
inline constexpr std::int64_t RANDOM_CAR_MONEY_PENALTY = 300;
inline constexpr std::int64_t DOUBLE_JUMP_PRICE = 50000;
inline constexpr int MAX_ARMOR_LEVEL = 3;
inline constexpr int ARMOR_HP_PER_LEVEL = 33;
inline constexpr int MAX_ARMOR_HEALTH = 200;
inline constexpr std::int64_t REVIVE_BASE_PRICE = 50000;
inline constexpr std::int64_t REVIVE_PRICE_STEP = 10000;
inline constexpr std::int64_t REVIVE_MAX_PRICE = 200000;
inline constexpr float REVIVE_INVULN_DURATION = 1.80f;

inline constexpr std::int64_t NITRO_PRICE = 100000;
inline constexpr int NITRO_CHARGES_PER_PACK = 5;
inline constexpr float NITRO_DURATION = 2.60f;
inline constexpr float NITRO_SPEED_MULT = 1.42f;
inline constexpr double NITRO_SCORE_MULT = 2.0;

inline constexpr int MAX_ENGINE_LEVEL = 5;
inline constexpr float ENGINE_SPEED_PER_LEVEL = 0.06f;
inline constexpr double ENGINE_SCORE_PER_LEVEL = 0.25;
inline constexpr double ENGINE_INCOME_PER_LEVEL = 0.10;

inline constexpr float BILLBOARD_Y_HIGH = 192.0f; // Forgiving default height (122 px gap above car roof).
inline constexpr float BILLBOARD_Y_LOW = 225.0f;  // Tight height (89 px gap) for high score & future Hard Mode.
inline constexpr double BILLBOARD_DROP_START_SCORE = 1500.0;
inline constexpr double BILLBOARD_DROP_FULL_SCORE = 5000.0;
inline constexpr float BILLBOARD_W = 110.0f;
inline constexpr float BILLBOARD_H = 78.0f;
inline constexpr int BILLBOARD_HP_DAMAGE = 49;

inline constexpr float INVULN_DURATION = 0.75f;
inline constexpr float HIT_FLASH_DURATION = 0.25f;
inline constexpr float PLAYER_HITBOX_INSET = 6.0f;

inline constexpr float START_BTN_X = 230.0f;
inline constexpr float START_BTN_Y = 340.0f;
inline constexpr float START_BTN_W = 236.0f;
inline constexpr float START_BTN_H = 72.0f;

inline constexpr float SHOP_BTN_X = 494.0f;
inline constexpr float SHOP_BTN_Y = 340.0f;
inline constexpr float SHOP_BTN_W = 236.0f;
inline constexpr float SHOP_BTN_H = 72.0f;

inline constexpr float BUY_BTN_X = 796.0f;
inline constexpr float BUY_BTN_Y = 101.0f;
inline constexpr float BUY_BTN_W = 136.0f;
inline constexpr float BUY_BTN_H = 34.0f;

inline constexpr float JUMP_BUY_BTN_X = 796.0f;
inline constexpr float JUMP_BUY_BTN_Y = 168.0f;
inline constexpr float JUMP_BUY_BTN_W = 136.0f;
inline constexpr float JUMP_BUY_BTN_H = 34.0f;

inline constexpr float ARMOR_BUY_BTN_X = 796.0f;
inline constexpr float ARMOR_BUY_BTN_Y = 235.0f;
inline constexpr float ARMOR_BUY_BTN_W = 136.0f;
inline constexpr float ARMOR_BUY_BTN_H = 34.0f;

inline constexpr float ENGINE_BUY_BTN_X = 796.0f;
inline constexpr float ENGINE_BUY_BTN_Y = 302.0f;
inline constexpr float ENGINE_BUY_BTN_W = 136.0f;
inline constexpr float ENGINE_BUY_BTN_H = 34.0f;

inline constexpr float REVIVE_BUY_BTN_X = 796.0f;
inline constexpr float REVIVE_BUY_BTN_Y = 369.0f;
inline constexpr float REVIVE_BUY_BTN_W = 136.0f;
inline constexpr float REVIVE_BUY_BTN_H = 34.0f;

inline constexpr float NITRO_BUY_BTN_X = 796.0f;
inline constexpr float NITRO_BUY_BTN_Y = 436.0f;
inline constexpr float NITRO_BUY_BTN_W = 136.0f;
inline constexpr float NITRO_BUY_BTN_H = 34.0f;

inline constexpr float BACK_BTN_X = 528.0f;
inline constexpr float BACK_BTN_Y = 484.0f;
inline constexpr float BACK_BTN_W = 414.0f;
inline constexpr float BACK_BTN_H = 42.0f;

// Row 2 under START/SHOP (total span x = 230..730, three 158 px buttons with 13 px gaps).
inline constexpr float AUTO_REVIVE_BTN_X = 230.0f;
inline constexpr float AUTO_REVIVE_BTN_Y = 428.0f;
inline constexpr float AUTO_REVIVE_BTN_W = 158.0f;
inline constexpr float AUTO_REVIVE_BTN_H = 52.0f;

inline constexpr float AUTO_NITRO_BTN_X = 401.0f;
inline constexpr float AUTO_NITRO_BTN_Y = 428.0f;
inline constexpr float AUTO_NITRO_BTN_W = 158.0f;
inline constexpr float AUTO_NITRO_BTN_H = 52.0f;

inline constexpr float SETTINGS_BTN_X = 572.0f;
inline constexpr float SETTINGS_BTN_Y = 428.0f;
inline constexpr float SETTINGS_BTN_W = 158.0f;
inline constexpr float SETTINGS_BTN_H = 52.0f;

// Shop left-floor row aligned with BACK TO ROAD (total span x = 38..476, two 212 px buttons with 14 px gap).
inline constexpr float SHOP_AUTO_REVIVE_BTN_X = 38.0f;
inline constexpr float SHOP_AUTO_REVIVE_BTN_Y = 484.0f;
inline constexpr float SHOP_AUTO_REVIVE_BTN_W = 212.0f;
inline constexpr float SHOP_AUTO_REVIVE_BTN_H = 42.0f;

inline constexpr float SHOP_AUTO_NITRO_BTN_X = 264.0f;
inline constexpr float SHOP_AUTO_NITRO_BTN_Y = 484.0f;
inline constexpr float SHOP_AUTO_NITRO_BTN_W = 212.0f;
inline constexpr float SHOP_AUTO_NITRO_BTN_H = 42.0f;

inline constexpr int MIN_PLAYER_AGE = 1;
inline constexpr int MAX_PLAYER_AGE = 120;
inline constexpr int WHEEL_SLOT_COUNT = 44;
inline constexpr int WHEEL_WINNER_INDEX = 38;
inline constexpr double WHEEL_REVIVE_CHANCE = 0.01;
inline constexpr double WHEEL_TEMP_DJ_CHANCE = 0.08;
inline constexpr std::int64_t DJ_OWNED_BONUS_MIN = 5000;
inline constexpr std::int64_t DJ_OWNED_BONUS_MAX = 10000;
inline constexpr std::int64_t REVIVE_OWNED_BONUS_MIN = 10000;
inline constexpr std::int64_t REVIVE_OWNED_BONUS_MAX = 15000;

enum class GamePhase {
    AgePrompt,
    SaloonStart,
    Shop,
    Settings,
    Running,
    Broken
};

enum class HazardType {
    RandomCar,
    Billboard
};

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
};

struct Hazard {
    HazardType type = HazardType::RandomCar;
    Rect bounds{};
    bool hit = false;
    int label_index = 0;
    bool same_direction = false; // True when driving right (slower than player to overtake).
    int style = 0;               // NPC vehicle silhouette (0..NPC_VEHICLE_STYLES-1).
};

enum class WheelRewardKind {
    Money,
    TempDoubleJump,
    ReviveToken,
    BonusMoney
};

struct WheelSlot {
    WheelRewardKind kind = WheelRewardKind::Money;
    std::int64_t money = 0;
};

struct ChestReward {
    std::string tier_name;
    std::int64_t money = 0;
    WheelRewardKind kind = WheelRewardKind::Money;
};

struct ChestWheel {
    std::vector<WheelSlot> slots;
    int winner_index = WHEEL_WINNER_INDEX;
    std::int64_t min_reward = 1000;
    std::int64_t max_reward = 2000;
};

struct Profile {
    std::int64_t money = STARTING_MONEY;
    std::int64_t best_score = 0;
    bool has_double_jump = false;
    int jump_level = 0;
    bool music_muted = false;
    bool sfx_muted = false;
    int age = 0;
    int armor_level = 0;
    bool has_revive_token = false;
    int revive_purchases = 0;
    bool temp_double_jump = false;
    int engine_level = 0;
    bool has_nitro_pack = false;
    bool auto_buy_revive = false;
    bool auto_buy_nitro = false;
};

struct RunEvents {
    bool jumped = false;
    bool double_jumped = false;
    bool landed = false;
    float land_impact_vy = 0.0f;
    bool hit_car = false;
    bool hit_billboard = false;
    bool car_broken = false;
    bool revived = false;
    bool nitro_activated = false;
};

struct InputState {
    bool jump_pressed = false;
    bool jump_held = false;
    bool nitro_pressed = false;
};

struct GameState {
    GamePhase phase = GamePhase::SaloonStart;
    Profile profile{};
    int health = STARTING_HEALTH;
    double elapsed_sec = 0.0;
    double score = 0.0;
    double multiplier = 1.0;
    double income_remainder = 0.0;
    float speed = START_SPEED;
    float speed_boost_mult = 1.0f;
    float road_scroll = 0.0f;
    float rollout_timer = 0.0f;
    double distance_m = 0.0;
    float car_y = ROAD_Y - CAR_H;
    float car_vy = 0.0f;
    bool on_ground = true;
    bool holding_jump = false;
    bool double_jump_used = false;
    bool run_has_double_jump = false;
    int nitro_charges = 0;
    float nitro_timer = 0.0f;
    float jump_hold_time = 0.0f;
    float jump_bar_ratio = 0.0f;
    float invuln_timer = 0.0f;
    float hit_flash_timer = 0.0f;
    float spawn_timer = 1.2f;
    std::vector<Hazard> hazards;
    ChestReward last_chest{};
    ChestWheel last_wheel{};
    RunEvents events{};
    std::mt19937 rng{2060};
};

bool rects_overlap(Rect a, Rect b);
Rect player_hitbox(const GameState& g);
float player_visual_x(const GameState& g);
float current_billboard_y(double score);
float hazard_move_speed(const GameState& g, const Hazard& h);

float jump_initial_vel(int jump_level);
float jump_max_hold_sec(int jump_level);
float jump_hold_gravity(int jump_level);
float jump_fall_gravity(int jump_level);
float jump_glide_apex_y(int jump_level);
float jump_air_speed_mult(int jump_level);
float current_move_speed(const GameState& g);
float current_speed_kmh(const GameState& g);
std::string format_distance(double metres);
void npc_dimensions_for_style(int style, float& out_w, float& out_h);

void init_game(GameState& g, const Profile& profile, std::uint32_t seed = 2060);
void start_run(GameState& g);
void update_game(GameState& g, const InputState& input, float dt);
bool has_active_double_jump(const GameState& g);
ChestReward roll_chest_reward(double elapsed_sec, std::mt19937& rng);
ChestReward roll_chest_reward_for_profile(double elapsed_sec, const Profile& profile, std::mt19937& rng);
ChestWheel build_chest_wheel(double elapsed_sec, const ChestReward& winning_reward,
                             const Profile& profile, std::mt19937& rng);
void finish_run(GameState& g);
bool needs_age_prompt(const Profile& profile);
bool set_player_age(Profile& profile, int age);
bool buy_double_jump(Profile& profile);
std::int64_t jump_upgrade_price(int current_level);
bool buy_jump_upgrade(Profile& profile);
int max_health_for_armor(int armor_level);
std::int64_t armor_upgrade_price(int current_level);
bool buy_armor_upgrade(Profile& profile);
std::int64_t revive_token_price(int purchases);
bool buy_revive_token(Profile& profile);
float engine_speed_mult(int engine_level);
double engine_score_mult(int engine_level);
double engine_income_mult(int engine_level);
std::int64_t engine_upgrade_price(int current_level);
bool buy_engine_upgrade(Profile& profile);
bool buy_nitro_pack(Profile& profile);

std::string format_currency(std::int64_t amount);
Profile load_profile(const std::string& path);
bool save_profile(const std::string& path, const Profile& profile);
bool delete_profile_file(const std::string& path);

} // namespace aerohop
