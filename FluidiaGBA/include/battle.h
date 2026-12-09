#ifndef BATTLE_H
#define BATTLE_H

// ================================================================================================
// THE BATTLE SCREEN:
//
//   A = normal attacks: A (jab), A + direction on the ground (smashes), A in the air (aerials, + direction)
//   B = special attacks: B (water gun), B + left/right (aqua jet), B + up (aqua jet up), B + down (fox thief)
//   R = jump (press again in the air for a double jump)
//   LEFT / RIGHT = move  DOWN (held) = drop through a platform / fall faster
//   L (hold) = shield: a big defense boost that slowly fades the longer you hold it
//
//   The moves themselves are data in battle_moves.h. The rules are in battle_logic.h.
//
//   battle_ui.start(...)   when the screen is covered by the black blocks
//   battle_ui.update(...)  every frame while battle_ui.active()
//   battle_ui.release_blocks(blocks) when it finishes (the screen is covered again)
//
//   FILE MAP (battle.h used to be one giant file):
//     battle_types.h          FighterDef, StageDef, ParallaxLayer, EV_... flags
//     battle_anim.h           frame numbers + attack animations + projectile art (pick_frame...)
//     battle_helpers.h        format_int + reading the buttons
//     battle_view.h           FighterView (the sprites of one fighter)
//     battle.h                class Battle: the public API, the constants and all the data members
//     battle_update/scene/debug/fs_*/draw*.h  the member functions of class Battle, grouped by job. They are #included
//                             INSIDE the class body below, so they are not stand-alone headers.
//
//
// ================================================================================================

#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_optional.h"
#include "bn_regular_bg_item.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_item.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_text_generator.h"
#include "bn_vector.h"
#include "bn_bg_palettes.h"
#include "bn_sprite_palettes.h"

#include "bn_sprite_items_black_block.h"
#include "bn_sprite_items_water_shot.h"
#include "bn_sprite_items_battle_floor.h"
#include "bn_sprite_items_battle_platform.h"
#include "bn_sprite_items_hp_bar.h"
#include "bn_sprite_items_shield.h"
#include "bn_sprite_items_explosion.h"
#include "bn_sprite_items_aqua_jet.h"
#include "bn_sprite_items_swipe.h"
#include "bn_sprite_items_hit_spark.h"
#include "bn_sprite_items_junk.h"
#include "bn_sprite_tiles_ptr.h"
#include "bn_tile.h"
#include "bn_bpp_mode.h"
#include "bn_compression_type.h"
#include "bn_sprite_items_mc_props.h"
#include "bn_sprite_items_mc_rides.h"
#include "bn_sprite_items_harueslice_sword.h"
#include "bn_sprite_items_fryingpant.h"
#include "bn_sprite_items_dain_props.h"
#include "bn_sprite_items_katana.h"
#include "bn_sprite_items_sonic_slash.h"
#include "bn_sprite_items_blue_slash.h"
#include "bn_regular_bg_items_blue_dim_bg.h"
#include "bn_regular_bg_position_hbe_ptr.h"
#include "bn_regular_bg_items_minecraft_fs_bg.h"
#include "bn_regular_bg_items_kitchen_fs_bg.h"

#include "bn_display.h"
#include "bn_affine_bg_item.h"
#include "bn_affine_bg_ptr.h"
#include "bn_rect_window.h"
#include "bn_rect_window_boundaries_hbe_ptr.h"
#include "bn_window.h"
#include "bn_affine_bg_pa_register_hbe_ptr.h"
#include "bn_affine_bg_dx_register_hbe_ptr.h"
#include "bn_affine_bg_dy_register_hbe_ptr.h"
#include "bn_sprite_double_size_mode.h"
#include "bn_regular_bg_items_fs_bg.h"
#include "bn_regular_bg_items_ring_bg.h"
#include "bn_regular_bg_items_gym_lights_bg.h"
#include "bn_sprite_items_fire_beam.h"
#include "bn_sprite_items_fire_aura.h"
#include "bn_sprite_items_fire_impact.h"
#include "bn_sprite_items_ow_light_glow.h"

#include "battle_logic.h"
#include "net_link.h"
#include "battle_types.h"
#include "battle_anim.h"
#include "battle_helpers.h"
#include "battle_view.h"
#include "battle_replay.h"


namespace battle
{
    // ============================================================================================
    // THE BATTLE
    // ============================================================================================

    namespace detail
    {
        BN_DATA_EWRAM int16_t floor_pa_buf[bn::display::height()] = {};
        BN_DATA_EWRAM int floor_dx_buf[bn::display::height()] = {};
        BN_DATA_EWRAM int floor_dy_buf[bn::display::height()] = {};
        BN_DATA_EWRAM bn::fixed df_bg_buf[3][bn::display::height()];                       // the defeat cutscene: strips of the stage sliding away
        BN_DATA_EWRAM bn::pair<bn::fixed, bn::fixed> df_win_buf[bn::display::height()];
        BN_DATA_EWRAM bn::fixed fs_slice_x_buf[bn::display::height()];
        BN_DATA_EWRAM bn::fixed fs_slice_y_buf[bn::display::height()];
    }

    #include "battle_script.h"

    class Battle
    {
    public:
        // ---- scripted fights (battle_script.h): call before start(). nullptr = a normal fight ----
        void set_script(BattleScript* script) { _script = script; _sctx = ScriptCtx(); _dlg_open = false; _script_started = false; }
        void set_fs_locked(bool locked) { _fs_locked = locked; }
        // the defeat cutscene (battle_defeat.h): who beat the player + what they say on the GAME OVER screen. line = nullptr switches it off.
        void set_defeat_cinematic(const char* who, const char* line) { _defeat_cine = line != nullptr; _defeat_who = who; _defeat_line = line; _defeat_yes = false; }
        bool defeat_cinematic() const { return _defeat_cine; }
        bool defeat_retry() const { return _defeat_yes; }       // after a lost fight: the player chose "Yes, try again" 
        unsigned events = 0;                       // EV_... flags of the frame that just ran

        bool active() const { return _phase != PH_OFF; }

        // +1 = the player won, -1 = the player lost (read it after active() turns false)
        int result() const { return _result; }
        bool in_result() const
        {
            return _phase == PH_RESULT || _phase == PH_CLOSING || _phase == PH_DEFEAT ||
                   _phase == PH_HL_WIPE_IN || _phase == PH_HL_PREP ||
                   _phase == PH_HL_WIPE_OUT || _phase == PH_SAVE_PROMPT;
        }
        bool in_replay() const { return _replay_mode != RP_NONE; }

        // 0 = normal, 1 = winning (enemy < 30% HP), 2 = losing (player < 30% HP)
        int music_mood() const
        {
            const int me_idx = _net ? _local_idx : ((_debug_enabled && _fight.debug_ai_target == 0) ? 1 : 0);
            // const int enemy_idx = _fight.non_clone_foe_of(me_idx);
            const Fighter& me = _fight.f[me_idx];
            // const Fighter& foe = _fight.f[enemy_idx];

            bool losing = false;
            if(me.active && me.hp > 0)
            {
                losing = (me.hp * 100) < (me.stats->max_hp * 30);
            }
            else if(!_net && _fight.f[2].active && !_fight.f[2].is_clone && _fight.f[2].hp > 0)
            {
                const Fighter& mate = _fight.f[2];
                losing = (mate.hp * 100) < (mate.stats->max_hp * 30);
            }

            if(losing) { return 2; }
            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                const Fighter& foe = _fight.f[i];
                if(foe.active && !foe.is_clone &&
                _fight.team_of(i) != _fight.team_of(me_idx) &&
                foe.hp > 0 && (foe.hp * 100) < (foe.stats->max_hp * 30))
                {
                    return 1;
                }
            }
            return 0;
        }
        void set_cpu_skill(int skill) { _fight.debug_ai_skill = skill; _rec_cpu_skill = skill; }
        void set_replay_catalog(const FighterDef* const* fighters, int f_count, const StageDef* const* stages, int s_count)
        {
            _cat_fighters = fighters; _cat_fighter_count = f_count;
            _cat_stages = stages; _cat_stage_count = s_count;
        }
        bool start_replay(int slot, bool highlight_only, bn::ivector<bn::sprite_ptr>& covering_blocks,
                          bn::sprite_text_generator& text, const FighterDef* waffle_ref = nullptr)
        {
            (void)text;
            if(!load_replay_slot(slot, _rep_rec.data)) { return false; }
            const ReplayHeader& h = _rep_rec.data.header;
            if(!_cat_fighters || !_cat_stages || h.p1_idx < 0 || h.p1_idx >= _cat_fighter_count ||
               h.foe_idx < 0 || h.foe_idx >= _cat_fighter_count || h.stage_idx < 0 || h.stage_idx >= _cat_stage_count)
            {
                return false;
            }
            const FighterDef* p1_d = _cat_fighters[h.p1_idx];
            const FighterDef* f1_d = _cat_fighters[h.foe_idx];
            const FighterDef* al_d = (h.partner_idx >= 0 && h.partner_idx < _cat_fighter_count) ? _cat_fighters[h.partner_idx] : nullptr;
            const FighterDef* f2_d = (h.foe2_idx >= 0 && h.foe2_idx < _cat_fighter_count) ? _cat_fighters[h.foe2_idx] : nullptr;
            const StageDef& st_d = *_cat_stages[h.stage_idx];
            _stage = &st_d; _player = p1_d; _enemy = f1_d; _partner = al_d; _enemy_partner = f2_d;
            _bystander_item = nullptr;
            _waffle_def = waffle_ref ? waffle_ref : p1_d;
            _net = nullptr; _local_idx = 0; _debug_enabled = false;
            _tod = h.tod;
            init_net_sync_buffers();
            Buff b; b.phys_pct = h.buff_phys; b.magic_pct = h.buff_magic; b.speed_pct = h.buff_speed; b.jump_pct = h.buff_jump; b.defense = h.buff_def;
            _player_stats = with_buff(p1_d->stats, b);
            _enemy_stats = f1_d->stats;
            if(f2_d) { _enemy_partner_stats = f2_d->stats; }
            if(al_d && !f2_d && h.net_mode == 0) { _enemy_stats.max_hp *= 2; }
            _result = 0; events = 0; _fs_hit_slow = 0;
            for(bn::sprite_ptr& block : covering_blocks) { _blocks.push_back(block); }
            covering_blocks.clear();
            _wipe = 0; move_blocks();
            _fight.start(st_d.geom, _player_stats, _enemy_stats, h.seed,
                         al_d ? &al_d->stats : nullptr, f2_d ? &_enemy_partner_stats : nullptr);
            _fight.waffle_ref_stats = _waffle_def ? &_waffle_def->stats : nullptr;
            _fight.net_client = false;
            _fight.defer_combo = (h.net_mode == 0);
            _fight.debug_ai_skill = h.cpu_skill;
            _rep_play.reset();
            _rep_ctrl = (h.ctrl_idx == 1) ? 1 : 0;
            _rep_prev_h[0] = h.init_h0;
            _rep_prev_h[1] = 0;
            _replay_mode = RP_PLAY_SAVED;
            _hl_only_saved = highlight_only;
            _hl_frames_left = highlight_only ? int(h.highlight_frames) : -1;
            if(highlight_only && h.highlight_start > 0)
            {
                fast_forward_replay(h.highlight_start);
            }
            _phase = PH_SETUP;
            return true;
        }
        void set_options(bool use_3d, bool use_tint, int tod = 0) { _use_3d = use_3d; _use_tint = use_tint; _tod = tod; }
        void start(const FighterDef& player, const FighterDef& enemy, const StageDef& stage,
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
            _enemy_partner = enemy_partner;
            _bystander_item = bystander;
            _waffle_def = waffle_ref ? waffle_ref : &player;
            _net = net_session;
            _local_idx = (_net && net_local_idx >= 0) ? net_local_idx : 0;
            _debug_enabled = _net ? false : debug_mode;
            init_net_sync_buffers();
            _by_rng = (seed * 2246822519u) | 1u;
            _player_stats = with_buff(player.stats, buff);         // (kept in this object: the fight only points at it)
            _enemy_stats = enemy.stats;
            if(enemy_partner) { _enemy_partner_stats = enemy_partner->stats; }
            if(partner && !enemy_partner && !_net) { _enemy_stats.max_hp *= 2; }     // 2v1 fairness: challenged NPC gets 2x HP
            _result = 0;
            events = 0;
            _fs_hit_slow = 0;

            for(bn::sprite_ptr& block : covering_blocks) { _blocks.push_back(block); }
            covering_blocks.clear();
            _wipe = 0;
            move_blocks();

            _fight.start(stage.geom, _player_stats, _enemy_stats, seed, partner ? &partner->stats : nullptr, enemy_partner ? &_enemy_partner_stats : nullptr);
            _fight.waffle_ref_stats = _waffle_def ? &_waffle_def->stats : nullptr;
            _fight.net_client = false;      // lockstep: every console simulates everything, identically
            _fight.defer_combo = (_net == nullptr);     // offline fights only
            _replay_mode = RP_NONE;
            _hl_only_saved = false;
            _hl_frames_left = -1;
            _debug_ended_early = false;
            _rep_prev_h[0] = _rep_prev_h[1] = 0;
            _rec_cpu_skill = -1;
            auto find_f = [&](const FighterDef* fd) -> int
            {
                if(!fd || !_cat_fighters) { return -1; }
                for(int k = 0; k < _cat_fighter_count; ++k) { if(_cat_fighters[k] == fd) { return k; } }
                return -1;
            };
            auto find_s = [&](const StageDef* sd) -> int
            {
                if(!sd || !_cat_stages) { return -1; }
                for(int k = 0; k < _cat_stage_count; ++k) { if(_cat_stages[k] == sd) { return k; } }
                return -1;
            };
            _rep_rec.begin(find_f(&player), find_f(&enemy), find_f(partner), find_f(enemy_partner),
                           find_s(&stage), seed, _net ? 2 : 0, _net ? 1 : 0, _rec_cpu_skill, _tod,
                           buff.phys_pct, buff.magic_pct, buff.speed_pct, buff.jump_pct, buff.defense);

            // The stage itself is built on the NEXT frame (see PH_SETUP): the overworld was just thrown away, and
            // video memory is much happier if the new pictures are loaded a frame later instead of in the same one. YAY :3
            _phase = PH_SETUP;
        }

        #include "battle_update.h"

        // When active() turned false the screen is still covered. Take the blocks back to slide them away.
        void release_blocks(bn::ivector<bn::sprite_ptr>& out)
        {
            for(bn::sprite_ptr& block : _blocks) { out.push_back(block); }
            _blocks.clear();
        }

    private:
        enum Phase { PH_OFF, PH_SCRIPT_END, PH_DEFEAT, PH_SETUP, PH_OPENING, PH_READY, PH_FIGHT, PH_FS_ENTER, PH_FS_CUTSCENE, PH_FS_EXIT, PH_RESULT, PH_CLOSING, PH_DEBUG_MENU, PH_NET_SYNC, PH_HL_WIPE_IN, PH_HL_PREP, PH_HL_OPEN, PH_HL_WIPE_OUT, PH_SAVE_PROMPT };
        enum ReplayMode { RP_NONE = 0, RP_PLAY_HIGHLIGHT, RP_PLAY_SAVED };

        // ================================================================================
        // FINAL SMASH TABLE: add new finishers here, then add a case in build_fs_scene()
        // and update_fs_cutscene() below!
        // ================================================================================
        struct FinalSmashDef { int damage, kb_x, kb_y, stun, heal, def_bonus, def_frames; };

        static const FinalSmashDef& final_smash_def(int id)
        {
            static constexpr FinalSmashDef waffle_fire = { 50, fp(8.5), fp(-5.5), 45, 0, 0, 0 };
            static constexpr FinalSmashDef filip_drop  = { 65, fp(7.5), fp(-7.0), 48, 0, 0, 0 };
            static constexpr FinalSmashDef umb_cart    = { 56, fp(8.0), fp(-6.0), 48, 0, 0, 0 };
            static constexpr FinalSmashDef waffle_meal = { 0,  0,       0,        0,  MEAL_HEAL, MEAL_DEF_BONUS, MEAL_DEF_FRAMES };
            static constexpr FinalSmashDef har_slice   = { 65, fp(9.0), fp(-6.5), 50, 0, 0, 0 };
            static constexpr FinalSmashDef dain_fs       = { 48, fp(8.8), fp(-6.2), 48, 0, 0, 0 };
            static constexpr FinalSmashDef rodgey_katana = { 62, fp(9.0), fp(-6.2), 50, 0, 0, 0 };
            static constexpr FinalSmashDef rodgey_fight  = { 60, fp(8.8), fp(-6.0), 48, 0, 0, 0 };
            switch(id)
            {
                case FS_HARUE_SLICE:     return har_slice;
                case FS_FILIP_DROP:      return filip_drop;
                case FS_UMB_MINECART:    return umb_cart;
                case FS_WAFFLE_MEAL:     return waffle_meal;
                case FS_DAIN_CLONE_BEAT: return dain_fs;
                case FS_RODGEY_KATANA:   return rodgey_katana;
                case FS_RODGEY_FIGHT:    return rodgey_fight;
                default: return waffle_fire;
            }
        }

        static constexpr int FLOOR_TILES = 5;
        static constexpr int NET_DELAY = 3;           // 5 x 64 pixels: always enough to cover the screen while scrolling
        static constexpr int WIPE_SPEED = 10;           // same as the overworld transition
        static constexpr int WIPE_DISTANCE = 248;
        static constexpr int FLOOR_DEPTH = 64;     // was 40
        static constexpr int FLOOR_ROWS = 32;      // unchanged
        static constexpr int FLOOR_FOCAL = 100;    // was 60

        static constexpr int RESULT_FRAMES = 200;       // how long the result screen lasts
        static constexpr int KO_FLASH = 12;             // the white flash fades out over this many frames
        static constexpr int KO_FREEZE = 10;            // the world is frozen for this many frames after the knockout
        static constexpr int KO_SLOW_END = 70;          // slow motion until this frame...
        static constexpr int KO_SLOW_RATE = 3;          // ...where the world only moves every 3rd frame
        static constexpr int KO_BANNER = 40;            // the frame GAME! appears on
        static constexpr int FS_HIT_SLOW_FRAMES = 120;  // 120 frames = 2 seconds
        static constexpr int FS_HIT_SLOW_RATE = 6;

        struct Piece
        {
            bn::sprite_ptr sprite;
            int wx;                                     // where it is on the stage (its middle)
            int wy;
        };

        
        #include "battle_scene.h"

        #include "battle_debug.h"

        #include "battle_fs_core.h"

        #include "battle_fs_harue.h"

        #include "battle_fs_waffle_meal.h"

        #include "battle_fs_umbreon.h"

        #include "battle_fs_filip.h"

        #include "battle_fs_waffle.h"

        #include "battle_fs_dain.h"

        #include "battle_fs_rodgey.h"

        #include "battle_draw.h"

        #include "battle_draw_fighter.h"

        #include "battle_impact.h"


        // ---------------------------------------------------------------------------- data

        int _phase = PH_OFF;
        int _timer = 0;
        int _banner_timer = 0;
        int _result = 0;
        bn::fixed _wipe = 0;
        bn::fixed _cam_x = 0;
        bn::fixed _shake = 0;

        const StageDef* _stage = nullptr;
        BattleScript* _script = nullptr;
        ScriptCtx _sctx;
        bool _script_started = false;
        bool _fs_locked = false;
        bool _dlg_open = false;
        unsigned _script_prev_held = 0;
        bn::vector<bn::sprite_ptr, 4> _dlg_box;
        bn::vector<bn::sprite_ptr, 72> _dlg_text;
        bn::vector<bn::sprite_ptr, 56> _float_text;
        int _float_timer = 0;
        int _dlg_page = 0, _dlg_pages = 1, _dlg_lines = 0;
        bool _defeat_cine = false, _defeat_yes = false;
        const char* _defeat_who = nullptr;
        const char* _defeat_line = nullptr;
        int _df_t = 0, _df_stage = 0, _df_choice = 0, _df_reveal = 0, _df_tick = 0, _df_total = 0, _df_lines = 0;
        int _df_start[4] = {}, _df_len[4] = {};
        char _df_name[24] = {};
        bn::optional<bn::color> _df_saved_color;     // the backdrop colour before the void (put back when the cutscene ends)
        bn::vector<bn::sprite_ptr, 12> _df_crack;
        bn::vector<bn::sprite_ptr, 12> _df_title;
        bn::fixed _df_title_x[12] = {};
        bn::vector<bn::sprite_ptr, 110> _df_text;
        bn::vector<bn::sprite_ptr, 2> _df_cursor;
        int8_t _df_cmap[128] = {};                       // for the typed-out line: which sprite is letter n
        bool _df_cmap_ok = false;
        bn::optional<bn::regular_bg_position_hbe_ptr> _df_bg_hbe[3];
        bn::optional<bn::rect_window_boundaries_hbe_ptr> _df_win_hbe;
        struct DmgNum { bn::vector<bn::sprite_ptr, 5> spr; int life = 0; bn::fixed vy = 0; };
        DmgNum _dnums[4];
        int _dnum_prev[MAX_FIGHTERS] = {};
        bool _dnum_ready = false;
        int _dnum_seq = 0;
        bn::optional<bn::sprite_palette_ptr> _dnum_pal;
        bool _dlg_pause = false;
        int _dlg_reveal = 0, _dlg_tick = 0, _dlg_hold = 0;
        unsigned _act_prev[MAX_FIGHTERS] = {};
        int _dlg_start[12] = {}, _dlg_len[12] = {};
        #include "battle_script_run.h"
        #include "battle_defeat.h"
        #include "battle_numbers.h"
        const FighterDef* _player = nullptr;
        const FighterDef* _enemy = nullptr;
        const FighterDef* _partner = nullptr;
        const FighterDef* _enemy_partner = nullptr;
        const FighterDef* _waffle_def = nullptr;
        FighterStats _player_stats = {};                // the player's stats WITH the buff on top
        FighterStats _enemy_stats = {};                 // enemy's stats (doubled HP in 2v1 battles)
        FighterStats _enemy_partner_stats = {};
        Fight _fight;

        bn::optional<bn::regular_bg_ptr> _bgs[3];
        bn::optional<bn::affine_bg_ptr> _floor_bg;
        bn::optional<bn::affine_bg_pa_register_hbe_ptr> _floor_pa_hbe;
        bn::optional<bn::affine_bg_dx_register_hbe_ptr> _floor_dx_hbe;
        bn::optional<bn::affine_bg_dy_register_hbe_ptr> _floor_dy_hbe;
        bn::vector<bn::sprite_ptr, FLOOR_TILES> _floor;
        bn::vector<Piece, 24> _pieces;
        bn::vector<bn::sprite_ptr, 8> _label[MAX_PROJECTILES];      // the letters of a shot that is shown as text
        bn::vector<bn::fixed, 8> _label_dx[MAX_PROJECTILES];        // where each letter sits relative to the middle of the shot
        int _label_id[MAX_PROJECTILES] = {};                        // which shot the letters belong to (set to -1 when a battle starts)
        const bn::sprite_item* _bystander_item = nullptr;   // a follower that can't fight (see start())
        bn::optional<bn::sprite_ptr> _bystander;
        int _by_x16 = 0, _by_dir = DIR_DOWN, _by_timer = 0, _by_step = 0, _by_anim = 0, _by_shown = -1;
        bool _by_walking = false;
        unsigned _by_rng = 1;
        bn::optional<FighterView> _views[MAX_FIGHTERS]; // 0 = P1, 1 = P2/foe, 2 = partner, 3..4 = water clones
        bn::optional<bn::sprite_ptr> _proj[MAX_PROJECTILES];
        int _proj_id[MAX_PROJECTILES] = {};
        bn::optional<bn::sprite_ptr> _fx[MAX_EFFECTS];
        int _fx_kind[MAX_EFFECTS] = {};
        bn::vector<bn::sprite_ptr, 12> _blocks;
        bn::vector<bn::sprite_ptr, 12> _banner;

        int _fs_id = FS_NONE;
        int _fs_attacker = 0;
        int _fs_victim = 1;
        int _fs_timer = 0;
        int _fs_cam_x = 0;
        int _fs_flash = 0;
        bn::optional<bn::regular_bg_ptr> _fs_bg;
        bn::optional<bn::regular_bg_position_hbe_ptr> _fs_slice_hbe_x;
        bn::optional<bn::regular_bg_position_hbe_ptr> _fs_slice_hbe_y;
        bn::optional<bn::regular_bg_ptr> _ko_bg;
        bool _ko_overlay_hidden = false;
        bn::optional<bn::sprite_ptr> _fs_atk;
        bn::optional<bn::sprite_ptr> _fs_vic;
        bn::optional<bn::sprite_ptr> _fs_vic_bot;
        bn::optional<bn::sprite_tiles_ptr> _fs_vic_top_tiles;
        bn::optional<bn::sprite_tiles_ptr> _fs_vic_bot_tiles;
        bn::optional<bn::sprite_affine_mat_ptr> _fs_atk_mat;
        bn::optional<bn::sprite_affine_mat_ptr> _fs_vic_mat;
        bn::optional<bn::sprite_affine_mat_ptr> _fs_beam_mat;
        bn::optional<bn::sprite_palette_ptr> _fs_atk_pal;
        bn::optional<bn::sprite_palette_ptr> _fs_vic_pal;
        bn::optional<bn::sprite_ptr> _fs_aura[2];
        bn::optional<bn::sprite_ptr> _fs_beam[5];
        bn::optional<bn::sprite_ptr> _fs_spark;
        bn::optional<bn::sprite_ptr> _fs_impact;
        bn::vector<bn::sprite_ptr, 12> _fs_banner;
        bool _debug_enabled = false;
        bool _use_3d = true;
        bool _use_tint = true;
        int _tod = 0;
        int _floor_stretch = 1;
        int _dbg_cursor = 0;
        bn::vector<bn::sprite_ptr, 6> _dbg_box;
        bn::vector<bn::sprite_ptr, 64> _dbg_text;
        bn::optional<bn::sprite_ptr> _table_sprites[MAX_FIGHTERS];
        bn::optional<bn::sprite_ptr> _chg_back;
        bn::optional<bn::sprite_ptr> _chg_fill;
        bn::optional<bn::sprite_affine_mat_ptr> _chg_mat;
        bn::optional<bn::sprite_palette_ptr> _rim_pal;      // shared colour of the rim light (made at dusk / night only)
        bn::optional<bn::sprite_ptr> _block_sprites[MAX_BLOCKS];
        bool _block_is_stove[MAX_BLOCKS] = {};
        bn::optional<bn::sprite_ptr> _fs_cart;
        bn::optional<bn::sprite_affine_mat_ptr> _fs_cart_mat;
        bn::optional<bn::sprite_ptr> _katana_sprites[MAX_FIGHTERS];
        bn::optional<bn::sprite_affine_mat_ptr> _katana_mats[MAX_FIGHTERS];
        bn::optional<bn::sprite_ptr> _freeze_aura[2];
        net::LinkSession* _net = nullptr;
        int _local_idx = 0;
        int _net_frame = 0;
        int _fs_hit_slow = 0;
        int _net_sync_ticks = 0;
        int _net_ev_send = 0;
        int _net_ev_pkt = 0;
        int _net_fs_seq = 0;
        bool _desync_shown = false;
        bool _net_clone_prev[2] = {};
        int _net_clone_burst[2] = {};
        const FighterDef* const* _cat_fighters = nullptr;
        int _cat_fighter_count = 0;
        const StageDef* const* _cat_stages = nullptr;
        int _cat_stage_count = 0;
        ReplayRecorder _rep_rec;
        ReplayPlayer _rep_play;
        int _replay_mode = RP_NONE;
        bool _hl_only_saved = false;
        int _hl_frames_left = -1;
        bool _debug_ended_early = false;
        int _rec_cpu_skill = -1;
        unsigned _rep_prev_h[2] = {};
        int _rep_ctrl = 0;                  // which fighter the recorded buttons belong to (changes with debug CTRL)
        int _impact_timer = 0;
        bool _impact_live = false;
        int _save_step = 0;
        int _save_cursor = 0;
        bn::vector<bn::sprite_ptr, 96> _save_text;

        void fast_forward_replay(uint32_t target_frame)
        {
            const ReplayHeader& h = _rep_rec.data.header;
            _fight.start(_stage->geom, _player_stats, _enemy_stats, h.seed,
                         _partner ? &_partner->stats : nullptr,
                         _enemy_partner ? &_enemy_partner_stats : nullptr);
            _fight.waffle_ref_stats = _waffle_def ? &_waffle_def->stats : nullptr;
            _fight.net_client = false;
            _fight.defer_combo = (h.net_mode == 0);
            _fight.debug_ai_skill = h.cpu_skill;
            _rep_play.reset();
            _rep_ctrl = (h.ctrl_idx == 1) ? 1 : 0;
            _rep_prev_h[0] = h.init_h0;
            _rep_prev_h[1] = 0;

            while(_rep_play.frame < target_frame)
            {
                _rep_play.apply_events(_rep_rec.data, [this](const DbgEvent& e){ apply_replay_debug_event(e); });
                uint16_t p0 = 0, p1 = 0;
                if(!_rep_play.next(_rep_rec.data, p0, p1)) { break; }
                Input in[MAX_FIGHTERS] = {};
                if(h.net_mode != 0)
                {
                    in[0] = expand_held(p0, _rep_prev_h[0]);
                    in[1] = expand_held(p1, _rep_prev_h[1]);
                    _rep_prev_h[0] = p0;
                    _rep_prev_h[1] = p1;
                }
                else
                {
                    const int ctrl = _rep_ctrl;
                    in[ctrl] = expand_held(p0, _rep_prev_h[0]);
                    _rep_prev_h[0] = p0;
                    for(int i = 0; i < MAX_FIGHTERS; ++i)
                    {
                        if(i != ctrl && _fight.f[i].active) { in[i] = _fight.think(i); }
                    }
                }
                _fight.step(in);

                if(_fight.pending_combo_atk >= 0 || _fight.pending_final_smash >= 0)
                {
                    const int atk = (_fight.pending_combo_atk >= 0) ? _fight.pending_combo_atk : _fight.pending_final_smash;
                    const int vic = (_fight.pending_combo_atk >= 0) ? _fight.pending_combo_vic : (_fight.pending_final_smash_victim >= 0 ? _fight.pending_final_smash_victim : _fight.foe_of(atk));
                    const int fid = _fight.pending_final_smash_id;
                    const bool is_combo = (_fight.pending_combo_atk >= 0);
                    _fight.pending_combo_atk = -1;
                    _fight.pending_combo_vic = -1;
                    _fight.pending_final_smash = -1;
                    _fight.pending_final_smash_victim = -1;
                    _fight.pending_final_smash_id = FS_NONE;

                    const int slow_steps = (FS_HIT_SLOW_FRAMES - 1) / FS_HIT_SLOW_RATE;
                    for(int s = 0; s < slow_steps; ++s)
                    {
                        Input empty_in[MAX_FIGHTERS] = {};
                        _fight.fs_hit_slow = true;
                        _fight.step(empty_in);
                    }
                    _fight.fs_hit_slow = false;
                    if(is_combo)
                    {
                        _fight.begin_in_stage_fs(atk, vic);
                    }
                    else
                    {
                        const FinalSmashDef& fs = final_smash_def(fid);
                        _fight.apply_final_smash_hit(atk, vic, fs.damage, fs.kb_x, fs.kb_y, fs.stun, fs.heal, fs.def_bonus, fs.def_frames);
                    }
                }
            }
        }

        void draw_save_prompt(bn::sprite_text_generator& text)
        {
            _save_text.clear();
            text.set_center_alignment();
            if(_save_step == 0)
            {
                text.generate(0, -30, "SAVE REPLAY?", _save_text);
                text.generate(0, -2,  _save_cursor == 0 ? "> YES <" : "  YES  ", _save_text);
                text.generate(0, 18,  _save_cursor == 1 ? "> NO <"  : "  NO   ", _save_text);
                text.generate(0, 52,  "A:CONFIRM   B:SKIP", _save_text);
            }
            else if(_save_step == 1)
            {
                text.generate(0, -48, "CHOOSE REPLAY SLOT", _save_text);
                text.set_left_alignment();
                for(int sl = 0; sl < REPLAY_SLOT_COUNT; ++sl)
                {
                    ReplayHeader hdr;
                    char buf[32];
                    int pos = 0;
                    buf[pos++] = (sl == _save_cursor) ? '>' : ' ';
                    buf[pos++] = char('1' + sl);
                    buf[pos++] = ':';
                    buf[pos++] = ' ';
                    if(load_replay_header(sl, hdr) && _cat_fighters &&
                       hdr.p1_idx >= 0 && hdr.p1_idx < _cat_fighter_count &&
                       hdr.foe_idx >= 0 && hdr.foe_idx < _cat_fighter_count)
                    {
                        const char* n1 = _cat_fighters[hdr.p1_idx]->name;
                        const char* n2 = _cat_fighters[hdr.foe_idx]->name;
                        for(int k = 0; n1[k] && pos < 13; ++k) { buf[pos++] = n1[k]; }
                        const char* vs = " vs ";
                        for(int k = 0; vs[k] && pos < 20; ++k) { buf[pos++] = vs[k]; }
                        for(int k = 0; n2[k] && pos < 30; ++k) { buf[pos++] = n2[k]; }
                    }
                    else
                    {
                        const char* em = "EMPTY";
                        for(int k = 0; em[k]; ++k) { buf[pos++] = em[k]; }
                    }
                    buf[pos] = 0;
                    text.generate(-96, -16 + sl * 20, buf, _save_text);
                }
                text.set_center_alignment();
                text.generate(0, 54, "A:SAVE   B:BACK", _save_text);
            }
            else
            {
                text.generate(0, 0, "REPLAY SAVED!", _save_text);
            }
            for(bn::sprite_ptr& sp : _save_text) { sp.set_bg_priority(0); sp.set_z_order(-32005); }
        }

        // Link battles, on frames where the sim is not running: keep talking to the peer
        void pump_net()
        {
            bn::link::send(_net->ls.next_packet(true));
            for(int i = 0; i < 4 && _net->poll(); ++i) {}
        }

        void init_net_sync_buffers()
        {
            _desync_shown = false;
            _net_frame = 0;
            _net_ev_send = 0;
            _net_ev_pkt = 0;
            _net_fs_seq = 0;
            if(_net) { _net->reset_battle_sync(); }
        }
    };
}

#endif
