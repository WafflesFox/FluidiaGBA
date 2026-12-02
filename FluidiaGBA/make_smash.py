#!/usr/bin/env python3
from pathlib import Path
import sys


def patch_file(path_str: str, replacements: list[tuple[str, str]]) -> None:
    p = Path(path_str)
    raw = p.read_bytes()
    nl = "\r\n" if b"\r\n" in raw else "\n"
    text = raw.decode("utf-8").replace("\r\n", "\n")

    for old, new in replacements:
        c = text.count(old)
        if c != 1:
            raise RuntimeError(f"[{path_str}] Expected 1 match, got {c} for:\n{old[:180]}")
        text = text.replace(old, new, 1)

    p.write_bytes(text.replace("\n", nl).encode("utf-8"))
    print(f"[OK] {path_str}")


def main() -> int:
    # 1. battle_draw_fighter.h: fix spin_left_half overwrite + Enemy Ally HUD y offset
    patch_file("include/battle_draw_fighter.h", [
        (
            """                bool spin_left_half = false;
                bool rod_stab = false;
                int rod_rot = 0;
                const int hstep = har_slash_step(move->anim, f.move_frame, spin_left_half);
                const int pstep = dain_pan_step(move->anim, f.move_frame, spin_left_half);
                const int rstep = (!f.no_katana) ? rodgey_katana_step(move->anim, f.move_frame, rod_stab, spin_left_half, rod_rot) : -1;
                if(hstep >= 0)
                {
                    wanted_sword = &bn::sprite_items::harueslice_sword;
                    sword_left = (move->anim == ANIM_HAR_SPIN) ? spin_left_half : (f.facing < 0);
                    sword_idx = hstep;
                    blue_idx = 2 - hstep;
                }
                else if(pstep >= 0)
                {
                    wanted_sword = &bn::sprite_items::fryingpant;
                    sword_left = (move->anim == ANIM_DAIN_SPIN || move->anim == ANIM_DAIN_DSMASH) ? spin_left_half : (f.facing < 0);
                    sword_idx = pstep;
                }
                else if(rstep >= 0)
                {
                    wanted_sword = &bn::sprite_items::katana;
                    sword_left = (move->anim == ANIM_RODGEY_K_DSMASH) ? spin_left_half : (f.facing < 0);
                    sword_idx = rod_stab ? rodgey_sword_stab[rstep] : rodgey_sword_swing[rstep];
                    sword_rot = rod_rot;
                }""",
            """                bool h_left = false;
                bool p_left = false;
                bool r_left = false;
                bool rod_stab = false;
                int rod_rot = 0;
                const int hstep = har_slash_step(move->anim, f.move_frame, h_left);
                const int pstep = (hstep < 0) ? dain_pan_step(move->anim, f.move_frame, p_left) : -1;
                const int rstep = (hstep < 0 && pstep < 0 && !f.no_katana) ? rodgey_katana_step(move->anim, f.move_frame, rod_stab, r_left, rod_rot) : -1;
                if(hstep >= 0)
                {
                    wanted_sword = &bn::sprite_items::harueslice_sword;
                    sword_left = (move->anim == ANIM_HAR_SPIN) ? h_left : (f.facing < 0);
                    sword_idx = hstep;
                    blue_idx = 2 - hstep;
                }
                else if(pstep >= 0)
                {
                    wanted_sword = &bn::sprite_items::fryingpant;
                    sword_left = (move->anim == ANIM_DAIN_SPIN || move->anim == ANIM_DAIN_DSMASH) ? p_left : (f.facing < 0);
                    sword_idx = pstep;
                }
                else if(rstep >= 0)
                {
                    wanted_sword = &bn::sprite_items::katana;
                    sword_left = (move->anim == ANIM_RODGEY_K_DSMASH) ? r_left : (f.facing < 0);
                    sword_idx = rod_stab ? rodgey_sword_stab[rstep] : rodgey_sword_swing[rstep];
                    sword_rot = rod_rot;
                }""",
        ),
        (
            "                if(v.on_right) { text.set_right_alignment(); text.generate(72, -58, number, v.hp_text); }",
            "                if(v.on_right) { text.set_right_alignment(); text.generate(72, -58 + v.hud_dy, number, v.hp_text); }",
        ),
        (
            "                if(v.on_right) { text.set_right_alignment(); text.generate(112, -46, buf, v.craft_text); }",
            "                if(v.on_right) { text.set_right_alignment(); text.generate(112, -46 + v.hud_dy, buf, v.craft_text); }",
        ),
    ])

    # 2. battle_view.h: Enemy Ally name row offset
    patch_file("include/battle_view.h", [
        (
            "            else if(opponent) { text.set_right_alignment(); text.generate(112, -72, label, name); }",
            "            else if(opponent) { text.set_right_alignment(); text.generate(112, -72 + hud_dy, label, name); }",
        ),
    ])

    # 3. battle_logic.h: MAX_FIGHTERS = 6 (0=P1, 1=E1, 2=P1 Ally, 3=E2 Ally, 4=T0 Clone, 5=T1 Clone)
    patch_file("include/battle_logic.h", [
        (
            "    constexpr int MAX_FIGHTERS = 5;",
            "    constexpr int MAX_FIGHTERS = 6;",
        ),
        (
            "        void start(const StageGeom& geometry, const FighterStats& player, const FighterStats& enemy, unsigned seed,\n"
            "                   const FighterStats* partner = nullptr)",
            "        void start(const StageGeom& geometry, const FighterStats& player, const FighterStats& enemy, unsigned seed,\n"
            "                   const FighterStats* partner = nullptr, const FighterStats* enemy_partner = nullptr)",
        ),
        (
            """            count = partner ? 3 : 2;""",
            """            count = (partner || enemy_partner) ? 4 : 2;""",
        ),
        (
            """            const int player_x = geometry.spawn_player > 0 ? geometry.spawn_player : geometry.length * 3 / 10;
            const FighterStats* stats[3] = { &player, &enemy, partner };
            const int spawn[3] =
            {
                player_x,
                geometry.spawn_enemy > 0 ? geometry.spawn_enemy : geometry.length * 7 / 10,
                player_x - PARTNER_SPACING >= BODY_MARGIN ? player_x - PARTNER_SPACING : player_x + PARTNER_SPACING,
            };

            for(int i = 0; i < MAX_FIGHTERS; ++i) { f[i] = Fighter(); }
            for(int i = 0; i < count; ++i)
            {
                f[i].active = true;""",
            """            const int player_x = geometry.spawn_player > 0 ? geometry.spawn_player : geometry.length * 3 / 10;
            const int enemy_x = geometry.spawn_enemy > 0 ? geometry.spawn_enemy : geometry.length * 7 / 10;
            const FighterStats* stats[4] = { &player, &enemy, partner, enemy_partner };
            const int spawn[4] =
            {
                player_x,
                enemy_x,
                player_x - PARTNER_SPACING >= BODY_MARGIN ? player_x - PARTNER_SPACING : player_x + PARTNER_SPACING,
                enemy_x + PARTNER_SPACING <= geometry.length - BODY_MARGIN ? enemy_x + PARTNER_SPACING : enemy_x - PARTNER_SPACING,
            };

            for(int i = 0; i < MAX_FIGHTERS; ++i) { f[i] = Fighter(); }
            for(int i = 0; i < 4; ++i)
            {
                if(!stats[i]) { continue; }
                f[i].active = true;""",
        ),
        (
            "        static int team_of(int i) { return (i == 1 || i == 4) ? 1 : 0; }",
            "        static int team_of(int i) { return (i == 1 || i == 3 || i == 5) ? 1 : 0; }",
        ),
        (
            "                    const int cl_slot = (team_of(self) == 0) ? 3 : 4;",
            "                    const int cl_slot = (team_of(self) == 0) ? 4 : 5;",
        ),
        (
            "                        !f[team_of(self) == 0 ? 3 : 4].active && adx > 95 && random_below(1000) < 12)",
            "                        !f[team_of(self) == 0 ? 4 : 5].active && adx > 95 && random_below(1000) < 12)",
        ),
        (
            """        void spawn_water_clone(int owner)
        {
            const int team = team_of(owner);
            const int slot = (team == 0) ? 3 : 4;""",
            """        void spawn_water_clone(int owner)
        {
            const int team = team_of(owner);
            const int slot = (team == 0) ? 4 : 5;""",
        ),
        (
            "            if(slot < 3 || slot >= MAX_FIGHTERS || src < 0 || src >= 3 || !f[src].active || !f[src].stats) { return; }",
            "            if(slot < 4 || slot >= MAX_FIGHTERS || src < 0 || src >= 4 || !f[src].active || !f[src].stats) { return; }",
        ),
        (
            """        void spawn_har_clone(int owner)
        {
            const int team = team_of(owner);
            const int slot = (team == 0) ? 3 : 4;""",
            """        void spawn_har_clone(int owner)
        {
            const int team = team_of(owner);
            const int slot = (team == 0) ? 4 : 5;""",
        ),
        (
            "            fs_combo_clone = (team_of(atk_idx) == 0) ? 3 : 4;",
            "            fs_combo_clone = (team_of(atk_idx) == 0) ? 4 : 5;",
        ),
    ])

    # 4. battle.h: enemy_partner support + music_mood update
    patch_file("include/battle.h", [
        (
            """            else if(!_net && _fight.count >= 3 && _fight.f[2].active && !_fight.f[2].is_clone && _fight.f[2].hp > 0)
            {
                const Fighter& mate = _fight.f[2];
                losing = (mate.hp * 100) < (mate.stats->max_hp * 30);
            }""",
            """            else if(!_net && _fight.f[2].active && !_fight.f[2].is_clone && _fight.f[2].hp > 0)
            {
                const Fighter& mate = _fight.f[2];
                losing = (mate.hp * 100) < (mate.stats->max_hp * 30);
            }""",
        ),
        (
            """        void start(const FighterDef& player, const FighterDef& enemy, const StageDef& stage,
                   bn::ivector<bn::sprite_ptr>& covering_blocks, bn::sprite_text_generator& text, unsigned seed,
                   const FighterDef* partner = nullptr, const Buff& buff = Buff(),
                   const bn::sprite_item* bystander = nullptr, bool debug_mode = false, net::LinkSession* net_session = nullptr, int net_local_idx = -1, const FighterDef* waffle_ref = nullptr)
        {
            (void)text;
            _stage = &stage;
            _player = &player;
            _enemy = &enemy;
            _partner = partner;""",
            """        void start(const FighterDef& player, const FighterDef& enemy, const StageDef& stage,
                   bn::ivector<bn::sprite_ptr>& covering_blocks, bn::sprite_text_generator& text, unsigned seed,
                   const FighterDef* partner = nullptr, const Buff& buff = Buff(),
                   const bn::sprite_item* bystander = nullptr, bool debug_mode = false, net::LinkSession* net_session = nullptr, int net_local_idx = -1, const FighterDef* waffle_ref = nullptr,
                   const FighterDef* enemy_partner = nullptr)
        {
            (void)text;
            _stage = &stage;
            _player = &player;
            _enemy = &enemy;
            _partner = partner;
            _enemy_partner = enemy_partner;""",
        ),
        (
            """            _player_stats = with_buff(player.stats, buff);         // (kept in this object: the fight only points at it)
            _enemy_stats = enemy.stats;
            if(partner && !_net) { _enemy_stats.max_hp *= 2; }     // 2v1 fairness: challenged NPC gets 2x HP""",
            """            _player_stats = with_buff(player.stats, buff);         // (kept in this object: the fight only points at it)
            _enemy_stats = enemy.stats;
            if(enemy_partner) { _enemy_partner_stats = enemy_partner->stats; }
            if(partner && !enemy_partner && !_net) { _enemy_stats.max_hp *= 2; }     // 2v1 fairness: challenged NPC gets 2x HP""",
        ),
        (
            "            _fight.start(stage.geom, _player_stats, _enemy_stats, seed, partner ? &partner->stats : nullptr);",
            "            _fight.start(stage.geom, _player_stats, _enemy_stats, seed, partner ? &partner->stats : nullptr, enemy_partner ? &_enemy_partner_stats : nullptr);",
        ),
        (
            """        const FighterDef* _partner = nullptr;
        const FighterDef* _waffle_def = nullptr;
        FighterStats _player_stats = {};                // the player's stats WITH the buff on top
        FighterStats _enemy_stats = {};                 // enemy's stats (doubled HP in 2v1 battles)""",
            """        const FighterDef* _partner = nullptr;
        const FighterDef* _enemy_partner = nullptr;
        const FighterDef* _waffle_def = nullptr;
        FighterStats _player_stats = {};                // the player's stats WITH the buff on top
        FighterStats _enemy_stats = {};                 // enemy's stats (doubled HP in 2v1 battles)
        FighterStats _enemy_partner_stats = {};""",
        ),
    ])

    # 5. battle_scene.h: _views[3] & fighter_def(3)
    patch_file("include/battle_scene.h", [
        (
            "            if(_partner) { _views[2] = FighterView(*_partner, false, _partner->name, text, true, _use_tint ? 2 : 0); }",
            "            if(_partner) { _views[2] = FighterView(*_partner, false, _partner->name, text, true, _use_tint ? 2 : 0); }\n"
            "            if(_enemy_partner) { _views[3] = FighterView(*_enemy_partner, true, _enemy_partner->name, text, true, _use_tint ? 1 : 0); }",
        ),
        (
            """        const FighterDef* fighter_def(int idx) const
        {
            if(idx == 1) { return _enemy; }
            if(idx == 2 && _partner) { return _partner; }
            return _player;
        }""",
            """        const FighterDef* fighter_def(int idx) const
        {
            if(idx == 1) { return _enemy; }
            if(idx == 2 && _partner) { return _partner; }
            if(idx == 3 && _enemy_partner) { return _enemy_partner; }
            return _player;
        }""",
        ),
    ])

    # 6. battle_draw.h: clones moved to slots 4..5
    patch_file("include/battle_draw.h", [
        (
            "                            const int owner_def = (b.owner >= 3 && _fight.f[b.owner].clone_of >= 0) ? _fight.f[b.owner].clone_of : b.owner;",
            "                            const int owner_def = (b.owner >= 4 && _fight.f[b.owner].clone_of >= 0) ? _fight.f[b.owner].clone_of : b.owner;",
        ),
        (
            "            for(int i = 3; i < MAX_FIGHTERS; ++i)",
            "            for(int i = 4; i < MAX_FIGHTERS; ++i)",
        ),
    ])

    # 7. battle_fs_waffle_meal.h: clones moved to slots 4..5
    patch_file("include/battle_fs_waffle_meal.h", [
        (
            "            const int vic_def_idx = (_fs_victim >= 3 && _fight.f[_fs_victim].clone_of >= 0) ? _fight.f[_fs_victim].clone_of : _fs_victim;",
            "            const int vic_def_idx = (_fs_victim >= 4 && _fight.f[_fs_victim].clone_of >= 0) ? _fight.f[_fs_victim].clone_of : _fs_victim;",
        ),
        (
            """            if(_fs_victim >= 3) { _fs_vic_pal->set_fade(bn::color(4, 22, 31), 0.55); }
            else if(_fs_victim == 2) { _fs_vic_pal->set_fade(bn::color(6, 12, 31), 0.35); }""",
            """            if(_fs_victim >= 4) { _fs_vic_pal->set_fade(bn::color(4, 22, 31), 0.55); }
            else if(_fs_victim == 2) { _fs_vic_pal->set_fade(bn::color(6, 12, 31), 0.35); }""",
        ),
        (
            "            const int vic_def_idx = (_fs_victim >= 3 && _fight.f[_fs_victim].clone_of >= 0) ? _fight.f[_fs_victim].clone_of : _fs_victim;",
            "            const int vic_def_idx = (_fs_victim >= 4 && _fight.f[_fs_victim].clone_of >= 0) ? _fight.f[_fs_victim].clone_of : _fs_victim;",
        ),
    ])

    # 8. battle_debug.h: CTRL / target works with active fighters 0..3
    patch_file("include/battle_debug.h", [
        (
            """            else if(_dbg_cursor == 2 && (lr != 0 || ap))
            {
                _fight.debug_ai_target = 1 - _fight.debug_ai_target;
                _fight.debug_cd = 0;""",
            """            else if(_dbg_cursor == 2 && (lr != 0 || ap))
            {
                for(int k = 0; k < 4; ++k)
                {
                    _fight.debug_ai_target = (_fight.debug_ai_target + (lr != 0 ? lr : 1) + 4) % 4;
                    if(_fight.f[_fight.debug_ai_target].active) { break; }
                }
                _fight.debug_cd = 0;""",
        ),
    ])

    # 9. battle_update.h: fix multiplayer slow-mo & check active fighters 0..3
    patch_file("include/battle_update.h", [
        (
            """                    Input in[MAX_FIGHTERS] = {};
                    bool stepped = true;               // false on a frame where the sim did not advance (waiting for the peer)
                    if(_net)
                    {
                        net::Lockstep& ls = _net->ls;
                        ls.schedule(read_player_held());
                        bn::link::send(ls.next_packet());
                        for(int i = 0; i < 4 && _net->poll(); ++i) {}

                        unsigned held[2];
                        unsigned before[2];
                        if(ls.try_step(_local_idx, held, before))
                        {
                            in[0] = expand_held(held[0], before[0]);        // player 0 = host's fighter on BOTH consoles
                            in[1] = expand_held(held[1], before[1]);
                            for(int i = 2; i < MAX_FIGHTERS; ++i)
                            {
                                if(_fight.f[i].active) { in[i] = _fight.think(i); }
                            }
                            _fight.step(in);

                            if(ls.is_checkpoint())
                            {
                                bn::link::send((net::PKT_BTL_HASH << 12) | ls.record_hash(_fight.state_hash()));
                            }
                        }
                        else
                        {
                            stepped = false;
                            if(ls.timed_out())
                            {
                                // the peer is gone (cable pulled / console off): leave through the result screen
                                _result = -1;
                                _phase = PH_RESULT;
                                _timer = RESULT_FRAMES;
                            }
                        }

                        if(ls.desync && !_desync_shown)
                        {
                            _desync_shown = true;
                            show_banner(text, "DESYNC");
                            _banner_timer = 240;
                        }
                    }
                    else if(_fs_hit_slow > 0)
                    {
                        if(_fs_hit_slow % FS_HIT_SLOW_RATE == 0)
                        {
                            _fight.fs_hit_slow = true;
                            _fight.step(in);
                        }
                        else { stepped = false; }
                    }""",
            """                    Input in[MAX_FIGHTERS] = {};
                    bool stepped = true;               // false on a frame where the sim did not advance (waiting for the peer)
                    if(_fs_hit_slow > 0)
                    {
                        if(_net) { pump_net(); }
                        if(_fs_hit_slow % FS_HIT_SLOW_RATE == 0)
                        {
                            _fight.fs_hit_slow = true;
                            _fight.step(in);
                        }
                        else { stepped = false; }
                    }
                    else if(_net)
                    {
                        net::Lockstep& ls = _net->ls;
                        ls.schedule(read_player_held());
                        bn::link::send(ls.next_packet());
                        for(int i = 0; i < 4 && _net->poll(); ++i) {}

                        unsigned held[2];
                        unsigned before[2];
                        if(ls.try_step(_local_idx, held, before))
                        {
                            in[0] = expand_held(held[0], before[0]);        // player 0 = host's fighter on BOTH consoles
                            in[1] = expand_held(held[1], before[1]);
                            for(int i = 2; i < MAX_FIGHTERS; ++i)
                            {
                                if(_fight.f[i].active) { in[i] = _fight.think(i); }
                            }
                            _fight.step(in);

                            if(ls.is_checkpoint())
                            {
                                bn::link::send((net::PKT_BTL_HASH << 12) | ls.record_hash(_fight.state_hash()));
                            }
                        }
                        else
                        {
                            stepped = false;
                            if(ls.timed_out())
                            {
                                // the peer is gone (cable pulled / console off): leave through the result screen
                                _result = -1;
                                _phase = PH_RESULT;
                                _timer = RESULT_FRAMES;
                            }
                        }

                        if(ls.desync && !_desync_shown)
                        {
                            _desync_shown = true;
                            show_banner(text, "DESYNC");
                            _banner_timer = 240;
                        }
                    }""",
        ),
        (
            "                            for(int i = 0; i < _fight.count; ++i)\n"
            "                            {\n"
            "                                if(_fight.f[i].stats->final_smash_move != nullptr && _fight.f[i].smash >= SMASH_MAX && _fight.f[i].state != ST_KO)",
            "                            for(int i = 0; i < 4; ++i)\n"
            "                            {\n"
            "                                if(_fight.f[i].active && _fight.f[i].stats->final_smash_move != nullptr && _fight.f[i].smash >= SMASH_MAX && _fight.f[i].state != ST_KO)",
        ),
        (
            "                        _fs_hit_slow = _net ? 1 : FS_HIT_SLOW_FRAMES;",
            "                        _fs_hit_slow = FS_HIT_SLOW_FRAMES;",
        ),
    ])

    # 10. game_fighters.h: add &rodgey_fighter to playable_fighters[] if missing
    gf_path = Path("include/game_fighters.h")
    gf_raw = gf_path.read_bytes()
    gf_nl = "\r\n" if b"\r\n" in gf_raw else "\n"
    gf_txt = gf_raw.decode("utf-8").replace("\r\n", "\n")
    idx_pf = gf_txt.find("playable_fighters[]")
    if idx_pf >= 0 and "&rodgey_fighter" not in gf_txt[idx_pf:]:
        gf_txt = gf_txt[:idx_pf] + gf_txt[idx_pf:].replace(
            "&dain_fighter,",
            "&dain_fighter,\n        &rodgey_fighter,",
            1,
        )
        gf_path.write_bytes(gf_txt.replace("\n", gf_nl).encode("utf-8"))
        print("[OK] include/game_fighters.h (added &rodgey_fighter to playable_fighters)")
    else:
        print("[SKIP] include/game_fighters.h (playable_fighters already includes &rodgey_fighter)")

    # 11. phone.h: add Debug Battle App (only visible when debug_enabled == true)
    patch_file("include/phone.h", [
        (
            '#include "bn_sprite_items_icon_settings.h"',
            '#include "bn_sprite_items_icon_settings.h"\n#include "bn_sprite_items_hit_spark.h"',
        ),
        (
            "    enum App { APP_HOME, APP_CALC, APP_FLAPPY, APP_LOG, APP_STOPWATCH, APP_SETTINGS, APP_CLOCK };\n\n"
            "    constexpr int APP_COUNT = 6;\n"
            "    constexpr int APP_IDS[APP_COUNT] = { APP_CALC, APP_FLAPPY, APP_LOG, APP_STOPWATCH, APP_SETTINGS, APP_CLOCK };\n"
            '    constexpr const char* APP_NAMES[APP_COUNT] = { "Calc", "Bird", "Log", "Timer", "Opts", "Clock" };\n\n'
            "    inline int home_x(int i) { return (i % 3 - 1) * 68; }\n"
            "    inline int home_y(int i) { return -20 + (i / 3) * 50; }",
            """    enum App { APP_HOME, APP_CALC, APP_FLAPPY, APP_LOG, APP_STOPWATCH, APP_SETTINGS, APP_CLOCK, APP_DEBUG_BTL };

    struct DebugBattleConfig
    {
        const char* const* fighter_names = nullptr;
        int fighter_count = 0;
        const char* const* stage_names = nullptr;
        int stage_count = 0;
    };

    struct DebugBattleLaunch
    {
        bool requested = false;
        int p1 = 0;
        int p1_ally = -1;
        int foe1 = 1;
        int foe2 = -1;
        int stage = 0;
    };

    constexpr int BASE_APP_COUNT = 6;
    constexpr int DEBUG_APP_COUNT = 7;
    constexpr int APP_IDS[DEBUG_APP_COUNT] = { APP_CALC, APP_FLAPPY, APP_LOG, APP_STOPWATCH, APP_SETTINGS, APP_CLOCK, APP_DEBUG_BTL };
    constexpr const char* APP_NAMES[DEBUG_APP_COUNT] = { "Calc", "Bird", "Log", "Timer", "Opts", "Clock", "Fight" };

    inline int home_x(int i, bool debug_on)
    {
        if(!debug_on) { return (i % 3 - 1) * 68; }
        if(i < 4)     { return -84 + i * 56; }
        return -56 + (i - 4) * 56;
    }
    inline int home_y(int i, bool debug_on)
    {
        if(!debug_on) { return -20 + (i / 3) * 50; }
        return i < 4 ? -20 : 30;
    }""",
        ),
        (
            """        void open(bn::sprite_text_generator& text, bool debug_mode = false, GameClock* game_clock = nullptr)
        {
            is_open = true;
            debug_enabled = debug_mode;
            clock = game_clock;
            shown_clock_min = -1;
            if(!debug_enabled && settings_sel >= 3) { settings_sel = 0; }
            text.set_bg_priority(0);
            text.set_center_alignment();
            go_home(text);
        }

        void update(bn::sprite_text_generator& text)
        {
            ++ticks;
            update_wallpaper();
            switch(app)
            {
                case APP_CALC:      update_calc(text);      break;
                case APP_FLAPPY:    update_flappy(text);    break;
                case APP_LOG:       update_log(text);       break;
                case APP_STOPWATCH: update_stopwatch(text); break;
                case APP_SETTINGS:  update_settings(text);  break;
                case APP_CLOCK:     update_clock(text);     break;
                default:            update_home(text);      break;
            }
        }""",
            """        bool consume_battle_launch(DebugBattleLaunch& out)
        {
            if(!btl_launch.requested) { return false; }
            out = btl_launch;
            btl_launch.requested = false;
            return true;
        }

        void open(bn::sprite_text_generator& text, bool debug_mode = false, GameClock* game_clock = nullptr,
                  const DebugBattleConfig* battle_cfg = nullptr)
        {
            is_open = true;
            debug_enabled = debug_mode;
            clock = game_clock;
            dbg_btl_cfg = battle_cfg;
            btl_launch.requested = false;
            shown_clock_min = -1;
            if(!debug_enabled)
            {
                if(settings_sel >= 3) { settings_sel = 0; }
                if(home_sel >= BASE_APP_COUNT) { home_sel = 0; }
            }
            text.set_bg_priority(0);
            text.set_center_alignment();
            go_home(text);
        }

        void update(bn::sprite_text_generator& text)
        {
            ++ticks;
            update_wallpaper();
            switch(app)
            {
                case APP_CALC:      update_calc(text);      break;
                case APP_FLAPPY:    update_flappy(text);    break;
                case APP_LOG:       update_log(text);       break;
                case APP_STOPWATCH: update_stopwatch(text); break;
                case APP_SETTINGS:  update_settings(text);  break;
                case APP_CLOCK:     update_clock(text);     break;
                case APP_DEBUG_BTL: update_debug_btl(text); break;
                default:            update_home(text);      break;
            }
        }""",
        ),
        (
            """        bn::vector<bn::sprite_ptr, 48> ui;
        bn::vector<bn::sprite_ptr, 96> display;""",
            """        bn::vector<bn::sprite_ptr, 80> ui;
        bn::vector<bn::sprite_ptr, 96> display;""",
        ),
        (
            """        GameClock* clock = nullptr;
        int shown_clock_min = -1;""",
            """        GameClock* clock = nullptr;
        const DebugBattleConfig* dbg_btl_cfg = nullptr;
        DebugBattleLaunch btl_launch;
        int dbg_btl_row = 0;
        int shown_clock_min = -1;""",
        ),
        (
            """            for(int i = 0; i < APP_COUNT; ++i)
            {
                bn::sprite_ptr icon = (APP_IDS[i] == APP_SETTINGS)
                    ? bn::sprite_items::icon_settings.create_sprite(bn::fixed(home_x(i)), bn::fixed(home_y(i)))
                    : bn::sprite_items::phone_icons.create_sprite(bn::fixed(home_x(i)), bn::fixed(home_y(i)),
                                                                  APP_IDS[i] == APP_CLOCK ? 3 : i);
                icon.set_bg_priority(0);
                icon.set_z_order(0);
                ui.push_back(icon);
                text.generate(home_x(i), home_y(i) + 24, APP_NAMES[i], ui);
            }
            style_text_sprites(ui);
            place_cursor(home_x(home_sel), home_y(home_sel) + 24);
            refresh_home_clock(text);""",
            """            const int cnt = debug_enabled ? DEBUG_APP_COUNT : BASE_APP_COUNT;
            for(int i = 0; i < cnt; ++i)
            {
                const int hx = home_x(i, debug_enabled);
                const int hy = home_y(i, debug_enabled);
                bn::sprite_ptr icon = (APP_IDS[i] == APP_SETTINGS)
                    ? bn::sprite_items::icon_settings.create_sprite(bn::fixed(hx), bn::fixed(hy))
                    : (APP_IDS[i] == APP_DEBUG_BTL)
                        ? bn::sprite_items::hit_spark.create_sprite(bn::fixed(hx), bn::fixed(hy), 1)
                        : bn::sprite_items::phone_icons.create_sprite(bn::fixed(hx), bn::fixed(hy),
                                                                      APP_IDS[i] == APP_CLOCK ? 3 : i);
                icon.set_bg_priority(0);
                icon.set_z_order(0);
                ui.push_back(icon);
                text.generate(hx, hy + 24, APP_NAMES[i], ui);
            }
            style_text_sprites(ui);
            place_cursor(home_x(home_sel, debug_enabled), home_y(home_sel, debug_enabled) + 24);
            refresh_home_clock(text);""",
        ),
        (
            """                case APP_CLOCK:      open_clock(text);      break;
                default:                                    break;
            }
        }

        void update_home(bn::sprite_text_generator& text)
        {
            if(clock && clock->minutes != shown_clock_min) { refresh_home_clock(text); }

            int next = home_sel;
            if(bn::keypad::left_pressed() && home_sel % 3 > 0)                                   { next = home_sel - 1; }
            else if(bn::keypad::right_pressed() && home_sel % 3 < 2 && home_sel + 1 < APP_COUNT) { next = home_sel + 1; }
            else if(bn::keypad::up_pressed() && home_sel >= 3)                                   { next = home_sel - 3; }
            else if(bn::keypad::down_pressed() && home_sel + 3 < APP_COUNT)                      { next = home_sel + 3; }

            if(next != home_sel)
            {
                home_sel = next;
                place_cursor(home_x(home_sel), home_y(home_sel) + 24);
            }

            if(bn::keypad::a_pressed())                                 { open_app(APP_IDS[home_sel], text); }
            else if(bn::keypad::b_pressed() || bn::keypad::l_pressed()) { close(); }
        }""",
            """                case APP_CLOCK:      open_clock(text);      break;
                case APP_DEBUG_BTL:  open_debug_btl(text);  break;
                default:                                    break;
            }
        }

        void update_home(bn::sprite_text_generator& text)
        {
            if(clock && clock->minutes != shown_clock_min) { refresh_home_clock(text); }

            const int cnt = debug_enabled ? DEBUG_APP_COUNT : BASE_APP_COUNT;
            int next = home_sel;
            if(!debug_enabled)
            {
                if(bn::keypad::left_pressed() && home_sel % 3 > 0)                                      { next = home_sel - 1; }
                else if(bn::keypad::right_pressed() && home_sel % 3 < 2 && home_sel + 1 < cnt)         { next = home_sel + 1; }
                else if(bn::keypad::up_pressed() && home_sel >= 3)                                      { next = home_sel - 3; }
                else if(bn::keypad::down_pressed() && home_sel + 3 < cnt)                               { next = home_sel + 3; }
            }
            else
            {
                const bool r0 = home_sel < 4;
                if(bn::keypad::left_pressed() && (r0 ? home_sel > 0 : home_sel > 4))                     { next = home_sel - 1; }
                else if(bn::keypad::right_pressed() && (r0 ? home_sel < 3 : home_sel < cnt - 1))        { next = home_sel + 1; }
                else if(bn::keypad::up_pressed() && !r0)                                                { next = home_sel - 4; }
                else if(bn::keypad::down_pressed() && r0)                                               { next = (home_sel + 4 < cnt) ? home_sel + 4 : cnt - 1; }
            }

            if(next != home_sel)
            {
                home_sel = next;
                place_cursor(home_x(home_sel, debug_enabled), home_y(home_sel, debug_enabled) + 24);
            }

            if(bn::keypad::a_pressed())                                 { open_app(APP_IDS[home_sel], text); }
            else if(bn::keypad::b_pressed() || bn::keypad::l_pressed()) { close(); }
        }""",
        ),
        (
            "        // ---------------------------------------------------------------- CHANGELOG",
            """        // ---------------------------------------------------------------- DEBUG BATTLE

        void open_debug_btl(bn::sprite_text_generator& text)
        {
            app = APP_DEBUG_BTL;
            clear_screen();
            dbg_btl_row = 0;
            if(dbg_btl_cfg && dbg_btl_cfg->fighter_count > 0)
            {
                const int fc = dbg_btl_cfg->fighter_count;
                if(btl_launch.p1 >= fc)      { btl_launch.p1 = 0; }
                if(btl_launch.foe1 >= fc)    { btl_launch.foe1 = fc > 1 ? 1 : 0; }
                if(btl_launch.p1_ally >= fc) { btl_launch.p1_ally = -1; }
                if(btl_launch.foe2 >= fc)    { btl_launch.foe2 = -1; }
            }
            if(dbg_btl_cfg && dbg_btl_cfg->stage_count > 0 && btl_launch.stage >= dbg_btl_cfg->stage_count)
            {
                btl_launch.stage = 0;
            }
            text.generate(SCREEN_CX, -62, "DEBUG BATTLE", ui);
            text.set_left_alignment();
            text.generate(-104, -38, "YOU:", ui);
            text.generate(-104, -20, "ALLY:", ui);
            text.generate(-104,  -2, "FOE:", ui);
            text.generate(-104,  16, "FOE2:", ui);
            text.generate(-104,  34, "STAGE:", ui);
            text.set_center_alignment();
            text.generate(SCREEN_CX, 66, "L/R:SET  START:GO  B:BACK", ui);
            style_text_sprites(ui);
            refresh_debug_btl(text);
        }

        void refresh_debug_btl(bn::sprite_text_generator& text)
        {
            display.clear();
            const int fc = dbg_btl_cfg ? dbg_btl_cfg->fighter_count : 0;
            const int sc = dbg_btl_cfg ? dbg_btl_cfg->stage_count : 0;
            auto fname = [&](int idx) -> const char*
            {
                if(idx < 0 || !dbg_btl_cfg || idx >= fc) { return "NONE"; }
                return dbg_btl_cfg->fighter_names[idx];
            };
            auto sname = [&](int idx) -> const char*
            {
                if(!dbg_btl_cfg || idx < 0 || idx >= sc) { return "Stage"; }
                return dbg_btl_cfg->stage_names[idx];
            };
            static constexpr int ys[6] = { -38, -20, -2, 16, 34, 52 };
            text.set_right_alignment();
            text.generate(104, ys[0], fname(btl_launch.p1), display);
            text.generate(104, ys[1], fname(btl_launch.p1_ally), display);
            text.generate(104, ys[2], fname(btl_launch.foe1), display);
            text.generate(104, ys[3], fname(btl_launch.foe2), display);
            text.generate(104, ys[4], sname(btl_launch.stage), display);
            text.set_center_alignment();
            text.generate(SCREEN_CX, ys[5], "START BATTLE!", display);
            style_text_sprites(display);
            place_cursor(dbg_btl_row == 5 ? SCREEN_CX : 52, ys[dbg_btl_row]);
        }

        void update_debug_btl(bn::sprite_text_generator& text)
        {
            if(bn::keypad::b_pressed()) { go_home(text); return; }
            if(bn::keypad::up_pressed())
            {
                dbg_btl_row = (dbg_btl_row + 5) % 6;
                refresh_debug_btl(text);
                return;
            }
            if(bn::keypad::down_pressed())
            {
                dbg_btl_row = (dbg_btl_row + 1) % 6;
                refresh_debug_btl(text);
                return;
            }
            if(bn::keypad::start_pressed() || (dbg_btl_row == 5 && bn::keypad::a_pressed()))
            {
                btl_launch.requested = true;
                close();
                return;
            }
            const int dir = (bn::keypad::right_pressed() || bn::keypad::a_pressed()) ? 1 : (bn::keypad::left_pressed() ? -1 : 0);
            if(dir != 0 && dbg_btl_cfg)
            {
                const int fc = dbg_btl_cfg->fighter_count;
                const int sc = dbg_btl_cfg->stage_count;
                auto step_opt = [dir](int cur, int total, bool allow_none) -> int
                {
                    if(total <= 0) { return allow_none ? -1 : 0; }
                    if(!allow_none) { return (cur + dir + total) % total; }
                    int shifted = (cur + 1 + dir + (total + 1)) % (total + 1);
                    return shifted - 1;
                };
                if(dbg_btl_row == 0)      { btl_launch.p1 = step_opt(btl_launch.p1, fc, false); }
                else if(dbg_btl_row == 1) { btl_launch.p1_ally = step_opt(btl_launch.p1_ally, fc, true); }
                else if(dbg_btl_row == 2) { btl_launch.foe1 = step_opt(btl_launch.foe1, fc, false); }
                else if(dbg_btl_row == 3) { btl_launch.foe2 = step_opt(btl_launch.foe2, fc, true); }
                else if(dbg_btl_row == 4) { btl_launch.stage = step_opt(btl_launch.stage, sc, false); }
                refresh_debug_btl(text);
            }
        }

        // ---------------------------------------------------------------- CHANGELOG""",
        ),
    ])

    # 12. game_play.h: wire DebugBattleConfig + launch custom battle on phone close
    patch_file("include/game_play.h", [
        (
            """            else if(phone_ui.active())
            {
                phone_ui.update(text);
                if(!phone_ui.active())
                {
                    music.update();
                    bn::core::update();
                    ow_fx.setup(current_map);""",
            """            else if(phone_ui.active())
            {
                phone_ui.update(text);
                if(!phone_ui.active())
                {
                    phone::DebugBattleLaunch dbg_req;
                    if(phone_ui.consume_battle_launch(dbg_req))
                    {
                        music.update();
                        bn::core::update();
                        make_blocks(blocks);
                        move_blocks(blocks, RIGHT, 0);
                        active_btl_map = dbg_req.stage;
                        play_battle_music(music, dbg_req.stage);
                        battle_ui.set_options(phone_ui.settings().battle_3d, phone_ui.settings().battle_tint,
                                              map_night_affected(dbg_req.stage) ? current_tod() : 0);
                        const battle::FighterDef* p1_ally = (dbg_req.p1_ally >= 0 && dbg_req.p1_ally < playable_count) ? playable_fighters[dbg_req.p1_ally] : nullptr;
                        const battle::FighterDef* foe2    = (dbg_req.foe2 >= 0 && dbg_req.foe2 < playable_count) ? playable_fighters[dbg_req.foe2] : nullptr;
                        battle_ui.start(*playable_fighters[dbg_req.p1], *playable_fighters[dbg_req.foe1],
                                        map_stage(dbg_req.stage), blocks, text, unsigned(random_int(60000) + 1),
                                        p1_ally, battle::Buff(), nullptr, debug_mode, nullptr, -1, &waffle_fighter, foe2);
                        continue;
                    }
                    music.update();
                    bn::core::update();
                    ow_fx.setup(current_map);""",
        ),
        (
            "                phone_ui.open(text, debug_mode, &clock);",
            """                static const char* dbg_f_names[playable_count];
                static const char* dbg_s_names[MAP_COUNT];
                for(int i = 0; i < playable_count; ++i) { dbg_f_names[i] = playable_fighters[i]->name; }
                for(int i = 0; i < MAP_COUNT; ++i)      { dbg_s_names[i] = map_name(i); }
                static phone::DebugBattleConfig dbg_btl_cfg;
                dbg_btl_cfg.fighter_names = dbg_f_names;
                dbg_btl_cfg.fighter_count = playable_count;
                dbg_btl_cfg.stage_names = dbg_s_names;
                dbg_btl_cfg.stage_count = MAP_COUNT;
                phone_ui.open(text, debug_mode, &clock, &dbg_btl_cfg);""",
        ),
    ])

    print("All updates applied successfully!")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"[ERROR] {exc}", file=sys.stderr)
        sys.exit(1)
