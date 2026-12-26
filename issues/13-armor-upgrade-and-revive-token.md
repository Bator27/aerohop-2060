# Issue #13: Chassis Armor Upgrade and Revive Token

| Field | Value |
| --- | --- |
| ID | OP2060-13 |
| Type | Feature |
| Priority | High |
| Milestone | v1.0 |
| Assignee | Zádori-Fekete Dávid |
| Labels | `feature`, `shop`, `balance`, `gameplay` |
| Status | Done |

## Summary

Add two high-value late-game upgrades to the Pit & Service Shop: a 3-stage **Chassis Armor** upgrade raising max health up to `200 HP`, and a single-slot **Revive Token** that automatically saves the player from one fatal crash with full health and brief invulnerability.

## Acceptance Criteria

- [x] **Chassis Armor** has 3 levels priced at `40K`, `80K`, and `120K`, giving `+33 HP` per upgrade and reaching `200 HP` at level 3 (`100 -> 133 -> 166 -> 200 HP`).
- [x] **Revive Token** starts at `50K`, increases by `+10K` after each purchase up to a `200K` cap (`50K`, `60K`, ..., `200K`), and is capped at `1` in inventory (`has_revive_token`).
- [x] On a fatal hit while holding a Revive Token, the token is consumed immediately, full HP is restored, `REVIVE_INVULN_DURATION` (`1.80s`) is granted, `save.dat` is updated, and the run continues seamlessly.
- [x] All three new profile fields (`armor_level`, `revive_token`, `revive_purchases`) persist in `save.dat` with safe defaults and corruption fallbacks.
- [x] Shop terminal fits all 4 upgrade cards cleanly alongside `BACK TO ROAD`; HUD shows `HP / max_hp` and a `REVIVE x1` indicator pill when held.
- [x] Workshop hero car displays reinforced side-skirt and bumper armour plating once upgraded (cyan/titanium at Lv 1–2, gold-trimmed at Lv 3 MAX).

## Technical Notes

- Files: `src/game.hpp`, `src/game.cpp`, `src/main.cpp`, `tests/test_game.cpp`.
- New helpers: `max_health_for_armor`, `armor_upgrade_price`, `buy_armor_upgrade`, `revive_token_price`, `buy_revive_token`.
- Rebalanced shop prices included: Double Jump `50K`, Jump Suspension `20K / 40K / 80K / 160K / 200K`.
- Rare wheelspin prizes: **Revive Token** (`1%` chance, or `+10K–15K` bonus cash if already holding one) and **1-Run Temporary Double Jump** (`8%` chance, persisted in `save.dat` as `temp_double_jump`, or `+5K–10K` bonus cash if permanent Double Jump is already owned).

## Definition of Done

- [x] Unit tests verify armor HP curve, prices, max-1 revive inventory rule, fatal crash interception, `+10K` escalation, and save persistence.
- [x] `mingw32-make test` and `mingw32-make` build cleanly with zero warnings or errors.
