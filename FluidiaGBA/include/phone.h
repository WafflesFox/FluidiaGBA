#ifndef PHONE_H
#define PHONE_H

// ================================================================================================
// THE PHONE (FULLSCREEN): draws and reads buttons. Rules live in phone_logic.h.
// Uses regular BG wallpaper layers instead of body sprites so sprite palettes stay lean.
// ================================================================================================

#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_text_generator.h"
#include "bn_vector.h"

#include "bn_regular_bg_items_layer_2_mountains.h"
#include "bn_regular_bg_items_layer_3_hills.h"
#include "bn_regular_bg_items_layer_4_forest.h"

#include "bn_sprite_items_phone_icons.h"
#include "bn_sprite_items_phone_cursor.h"
#include "bn_sprite_items_phone_fill.h"
#include "bn_sprite_items_flappy_bird.h"
#include "bn_sprite_items_flappy_pipe.h"
#include "bn_sprite_items_icon_settings.h"
#include "bn_sprite_items_hit_spark.h"

#include "phone_logic.h"
#include "changelog.h"
#include "battle_replay.h"

namespace phone
{
    // ---- fullscreen coordinates: 240 x 160 centered at (0, 0), y goes DOWN ----
    constexpr int SCREEN_L   = -112;
    constexpr int SCREEN_R   = 112;
    constexpr int SCREEN_CX  = 0;

    // ---- the calculator keypad ----
    constexpr int KEY_ROWS = 5;
    constexpr int KEY_COLS = 4;
    constexpr char KEYS[KEY_ROWS][KEY_COLS] =
    {
        { 'C', '<', 'N', '/' },
        { '7', '8', '9', '*' },
        { '4', '5', '6', '-' },
        { '1', '2', '3', '+' },
        { '0', 'Z', '.', '=' },
    };

    inline const char* key_label(char k)
    {
        static char single[2] = { 0, 0 };
        if(k == 'N') { return "+/-"; }
        if(k == 'Z') { return "00"; }
        single[0] = k;
        return single;
    }

    inline int key_x(int col) { return -60 + col * 40; }
    inline int key_y(int row) { return -14 + row * 20; }

    // ---- the changelog ----
    constexpr int LOG_WIDTH = 28;
    constexpr int LOG_LINES = 6;
    constexpr int LOG_MAX   = 64;

    enum App { APP_HOME, APP_CALC, APP_FLAPPY, APP_LOG, APP_STOPWATCH, APP_SETTINGS, APP_CLOCK, APP_REPLAYS, APP_DEBUG_BTL };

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

    struct ReplayLaunch
    {
        bool requested = false;
        int slot = 0;
        bool highlight_only = false;
    };

    constexpr int BASE_APP_COUNT = 7;
    constexpr int DEBUG_APP_COUNT = 8;
    constexpr int APP_IDS[DEBUG_APP_COUNT] = { APP_CALC, APP_FLAPPY, APP_LOG, APP_STOPWATCH, APP_SETTINGS, APP_CLOCK, APP_REPLAYS, APP_DEBUG_BTL };
    constexpr const char* APP_NAMES[DEBUG_APP_COUNT] = { "Calc", "Bird", "Log", "Timer", "Opts", "Clock", "Replay", "Fight" };

    inline int home_x(int i, bool debug_on)
    {
        if(i < 4)     { return -84 + i * 56; }
        if(!debug_on) { return -56 + (i - 4) * 56; }
        return -84 + (i - 4) * 56;
    }
    inline int home_y(int i, bool debug_on)
    {
        (void)debug_on;
        return i < 4 ? -20 : 30;
    }

    class Phone
    {
    public:
        bool active() const { return is_open; }
        const Options& settings() const { return options; }

        bool consume_battle_launch(DebugBattleLaunch& out)
        {
            if(!btl_launch.requested) { return false; }
            out = btl_launch;
            btl_launch.requested = false;
            return true;
        }

        bool consume_replay_launch(ReplayLaunch& out)
        {
            if(!rep_launch.requested) { return false; }
            out = rep_launch;
            rep_launch.requested = false;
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
            rep_launch.requested = false;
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
                case APP_REPLAYS:   update_replays(text);   break;
                case APP_DEBUG_BTL: update_debug_btl(text); break;
                default:            update_home(text);      break;
            }
        }

    private:
        bool is_open = false;
        bool debug_enabled = false;
        int app = APP_HOME;
        unsigned ticks = 0;

        bn::optional<bn::regular_bg_ptr> bg_mountains;
        bn::optional<bn::regular_bg_ptr> bg_hills;
        bn::optional<bn::regular_bg_ptr> bg_forest;
        bn::fixed wall_cam = 0;
        bn::fixed wall_step = 0.2;

        bn::vector<bn::sprite_ptr, 96> ui;
        bn::vector<bn::sprite_ptr, 96> display;
        bn::optional<bn::sprite_ptr> cursor;

        int home_sel = 0;

        Calculator calc;
        int calc_row = 2;
        int calc_col = 1;

        Stopwatch stopwatch;
        Options options;
        GameClock* clock = nullptr;
        const DebugBattleConfig* dbg_btl_cfg = nullptr;
        DebugBattleLaunch btl_launch;
        int dbg_btl_row = 0;
        ReplayLaunch rep_launch;
        int rep_slot = 0;
        int rep_act = 0;
        int shown_clock_min = -1;
        int settings_sel = 0;
        int shown_tenths = -1;

        bn::vector<TextLine, LOG_MAX> log_lines;
        int log_scroll = 0;

        FlappyBird bird;
        bn::vector<bn::sprite_ptr, 12> fill;
        bn::vector<bn::sprite_ptr, 18> pipes;
        bn::optional<bn::sprite_ptr> bird_sprite;
        int bird_frame = -1;
        int shown_score = -1;
        int shown_state = -1;

        // ---------------------------------------------------------------- shared helpers

        void make_wallpaper()
        {
            if(!bg_mountains)
            {
                bg_mountains = bn::regular_bg_items::layer_2_mountains.create_bg(0, 0);
                bg_mountains->set_priority(3);
            }
            if(!bg_hills)
            {
                bg_hills = bn::regular_bg_items::layer_3_hills.create_bg(0, 0);
                bg_hills->set_priority(2);
            }
            if(!bg_forest)
            {
                bg_forest = bn::regular_bg_items::layer_4_forest.create_bg(0, 0);
                bg_forest->set_priority(1);
            }
            bn::bg_palettes::set_fade(bn::color(2, 4, 12), bn::fixed(0.55));
        }

        void clear_wallpaper()
        {
            bg_forest.reset();
            bg_hills.reset();
            bg_mountains.reset();
            bn::bg_palettes::set_fade(bn::color(0, 0, 0), 0);
        }

        void update_wallpaper()
        {
            if(!bg_mountains) { return; }
            wall_cam += wall_step;
            if(wall_cam > 48 || wall_cam < -48) { wall_step = -wall_step; }
            bg_mountains->set_x(-wall_cam * bn::fixed(0.25));
            if(bg_hills)  { bg_hills->set_x(-wall_cam * bn::fixed(0.5)); }
            if(bg_forest) { bg_forest->set_x(-wall_cam); }
        }

        void style_text_sprites(bn::ivector<bn::sprite_ptr>& vec)
        {
            for(bn::sprite_ptr& sp : vec)
            {
                sp.set_bg_priority(0);
                sp.set_z_order(-4);
            }
        }

        void clear_screen()
        {
            ui.clear();
            display.clear();
            cursor.reset();
        }

        void clear_flappy()
        {
            fill.clear();
            pipes.clear();
            bird_sprite.reset();
        }

        void place_cursor(int x, int y)
        {
            if(!cursor)
            {
                cursor = bn::sprite_items::phone_cursor.create_sprite(bn::fixed(x), bn::fixed(y));
                cursor->set_bg_priority(0);
                cursor->set_z_order(-1);
            }
            else
            {
                cursor->set_position(bn::fixed(x), bn::fixed(y));
                cursor->set_visible(true);
            }
        }

        void close()
        {
            is_open = false;
            clear_screen();
            clear_flappy();
            clear_wallpaper();
        }

        // ---------------------------------------------------------------- HOME

        void go_home(bn::sprite_text_generator& text)
        {
            app = APP_HOME;
            clear_flappy();
            clear_screen();
            make_wallpaper();

            text.set_left_alignment();
            text.generate(SCREEN_L + 4, -64, "PHONE", ui);
            text.set_center_alignment();
            text.generate(SCREEN_CX, 70, "A:OPEN   B/L:EXIT", ui);

            const int cnt = debug_enabled ? DEBUG_APP_COUNT : BASE_APP_COUNT;
            for(int i = 0; i < cnt; ++i)
            {
                const int hx = home_x(i, debug_enabled);
                const int hy = home_y(i, debug_enabled);
                bn::sprite_ptr icon = (APP_IDS[i] == APP_SETTINGS)
                    ? bn::sprite_items::icon_settings.create_sprite(bn::fixed(hx), bn::fixed(hy))
                    : (APP_IDS[i] == APP_DEBUG_BTL)
                        ? bn::sprite_items::hit_spark.create_sprite(bn::fixed(hx), bn::fixed(hy), 1)
                        : bn::sprite_items::phone_icons.create_sprite(bn::fixed(hx), bn::fixed(hy),
                                                                      (APP_IDS[i] == APP_CLOCK || APP_IDS[i] == APP_REPLAYS) ? 3 : i);
                icon.set_bg_priority(0);
                icon.set_z_order(0);
                ui.push_back(icon);
                text.generate(hx, hy + 24, APP_NAMES[i], ui);
            }
            style_text_sprites(ui);
            place_cursor(home_x(home_sel, debug_enabled), home_y(home_sel, debug_enabled) + 24);
            refresh_home_clock(text);
        }

        void refresh_home_clock(bn::sprite_text_generator& text)
        {
            display.clear();
            if(!clock) { return; }
            shown_clock_min = clock->minutes;
            char buf[16];
            clock->format_12h(buf);
            text.set_right_alignment();
            text.generate(SCREEN_R - 4, -64, buf, display);
            text.set_center_alignment();
            style_text_sprites(display);
        }

        void open_app(int id, bn::sprite_text_generator& text)
        {
            switch(id)
            {
                case APP_CALC:       open_calc(text);       break;
                case APP_FLAPPY:     open_flappy(text);     break;
                case APP_LOG:        open_log(text);        break;
                case APP_STOPWATCH:  open_stopwatch(text);  break;
                case APP_SETTINGS:   open_settings(text);   break;
                case APP_CLOCK:      open_clock(text);      break;
                case APP_REPLAYS:    open_replays(text);    break;
                case APP_DEBUG_BTL:  open_debug_btl(text);  break;
                default:                                    break;
            }
        }

        void update_home(bn::sprite_text_generator& text)
        {
            if(clock && clock->minutes != shown_clock_min) { refresh_home_clock(text); }

            const int cnt = debug_enabled ? DEBUG_APP_COUNT : BASE_APP_COUNT;
            int next = home_sel;
            const bool r0 = home_sel < 4;
            if(bn::keypad::left_pressed() && (r0 ? home_sel > 0 : home_sel > 4))                     { next = home_sel - 1; }
            else if(bn::keypad::right_pressed() && (r0 ? home_sel < 3 : home_sel < cnt - 1))        { next = home_sel + 1; }
            else if(bn::keypad::up_pressed() && !r0)                                                { next = home_sel - 4; }
            else if(bn::keypad::down_pressed() && r0)                                               { next = (home_sel + 4 < cnt) ? home_sel + 4 : cnt - 1; }

            if(next != home_sel)
            {
                home_sel = next;
                place_cursor(home_x(home_sel, debug_enabled), home_y(home_sel, debug_enabled) + 24);
            }

            if(bn::keypad::a_pressed())                                 { open_app(APP_IDS[home_sel], text); }
            else if(bn::keypad::b_pressed() || bn::keypad::l_pressed()) { close(); }
        }

        // ---------------------------------------------------------------- CALCULATOR

        void open_calc(bn::sprite_text_generator& text)
        {
            app = APP_CALC;
            clear_screen();
            calc.clear();

            text.set_left_alignment();
            text.generate(-80, -60, "CALC", ui);
            text.set_center_alignment();
            for(int r = 0; r < KEY_ROWS; ++r)
            {
                for(int c = 0; c < KEY_COLS; ++c)
                {
                    text.generate(key_x(c), key_y(r), key_label(KEYS[r][c]), ui);
                }
            }
            style_text_sprites(ui);
            place_cursor(key_x(calc_col), key_y(calc_row));
            refresh_calc(text);
        }

        void refresh_calc(bn::sprite_text_generator& text)
        {
            char small_line[20];
            char big_line[20];
            calc.op_line(small_line);
            calc.main_line(big_line);

            display.clear();
            text.set_right_alignment();
            text.generate(80, -60, small_line, display);
            text.generate(80, -40, big_line, display);
            text.set_center_alignment();
            style_text_sprites(display);
        }

        void update_calc(bn::sprite_text_generator& text)
        {
            bool moved = false;
            if(bn::keypad::left_pressed())       { calc_col = (calc_col + KEY_COLS - 1) % KEY_COLS; moved = true; }
            else if(bn::keypad::right_pressed()) { calc_col = (calc_col + 1) % KEY_COLS;            moved = true; }
            else if(bn::keypad::up_pressed())    { calc_row = (calc_row + KEY_ROWS - 1) % KEY_ROWS; moved = true; }
            else if(bn::keypad::down_pressed())  { calc_row = (calc_row + 1) % KEY_ROWS;            moved = true; }

            if(moved) { place_cursor(key_x(calc_col), key_y(calc_row)); }

            if(bn::keypad::a_pressed())
            {
                calc.press(KEYS[calc_row][calc_col]);
                refresh_calc(text);
            }
            else if(bn::keypad::b_pressed())
            {
                go_home(text);
            }
        }

        // ---------------------------------------------------------------- STOPWATCH

        void open_stopwatch(bn::sprite_text_generator& text)
        {
            app = APP_STOPWATCH;
            clear_screen();
            text.generate(SCREEN_CX, -58, "STOPWATCH", ui);
            text.generate(SCREEN_CX, 32, "A: START / STOP", ui);
            text.generate(SCREEN_CX, 52, "DOWN: RESET   B: BACK", ui);
            style_text_sprites(ui);
            refresh_stopwatch(text);
        }

        void refresh_stopwatch(bn::sprite_text_generator& text)
        {
            display.clear();
            char time_text[12];
            stopwatch.format(time_text);
            text.generate(SCREEN_CX, -10, time_text, display);
            style_text_sprites(display);
            shown_tenths = stopwatch.frames / 6;
        }

        void update_stopwatch(bn::sprite_text_generator& text)
        {
            stopwatch.update();
            if(bn::keypad::a_pressed())         { stopwatch.toggle(); }
            else if(bn::keypad::down_pressed()) { stopwatch.reset(); }
            else if(bn::keypad::b_pressed())    { go_home(text); return; }

            if(stopwatch.frames / 6 != shown_tenths) { refresh_stopwatch(text); }
        }

        // ---------------------------------------------------------------- CLOCK

        void open_clock(bn::sprite_text_generator& text)
        {
            app = APP_CLOCK;
            clear_screen();
            text.generate(SCREEN_CX, -58, "CLOCK", ui);
            text.generate(SCREEN_CX,  62, debug_enabled ? "L/R: +/-1 HR   B: BACK" : "B: BACK", ui);
            style_text_sprites(ui);
            shown_clock_min = -1;
            refresh_clock(text);
        }

        void refresh_clock(bn::sprite_text_generator& text)
        {
            display.clear();
            if(!clock)
            {
                text.generate(SCREEN_CX, 0, "--:--", display);
                style_text_sprites(display);
                return;
            }
            shown_clock_min = clock->minutes;

            char t12[12];
            char t24[8];
            clock->format_12h(t12);
            clock->format_24h(t24);

            text.generate(SCREEN_CX, -26, t12, display);
            text.generate(SCREEN_CX,  -6, t24, display);
            text.generate(SCREEN_CX,  18, clock->phase_name(), display);
            text.generate(SCREEN_CX,  36, clock->next_phase_label(), display);
            style_text_sprites(display);
        }

        void update_clock(bn::sprite_text_generator& text)
        {
            if(bn::keypad::b_pressed()) { go_home(text); return; }

            if(clock && debug_enabled)
            {
                if(bn::keypad::left_pressed())       { clock->add_hours(-1); }
                else if(bn::keypad::right_pressed()) { clock->add_hours(1); }
            }

            if(clock && clock->minutes != shown_clock_min) { refresh_clock(text); }
        }

        // ---------------------------------------------------------------- SETTINGS

        void open_settings(bn::sprite_text_generator& text)
        {
            app = APP_SETTINGS;
            clear_screen();
            if(!debug_enabled && settings_sel >= 3) { settings_sel = 0; }
            text.generate(SCREEN_CX, -60, debug_enabled ? "DEBUG SETTINGS" : "SETTINGS", ui);
            text.generate(SCREEN_CX,  64, "A: CHANGE   B: BACK", ui);

            text.set_left_alignment();
            if(debug_enabled)
            {
                text.generate(-96, -30, "3D BATTLE BG", ui);
                text.generate(-96,  -6, "P1 / P2 TINT", ui);
                text.generate(-96,  18, "RIM LIGHTING", ui);
                text.generate(-96,  42, "TIME OF DAY", ui);
            }
            else
            {
                text.generate(-96, -22, "3D BATTLE BG", ui);
                text.generate(-96,   8, "P1 / P2 TINT", ui);
                text.generate(-96,  38, "RIM LIGHTING", ui);
            }
            text.set_center_alignment();
            style_text_sprites(ui);
            refresh_settings(text);
        }

        void refresh_settings(bn::sprite_text_generator& text)
        {
            display.clear();
            if(debug_enabled)
            {
                static constexpr const char* tod_names[4] = { "AUTO", "DAY", "DUSK", "NIGHT" };
                static constexpr int row_y[4] = { -30, -6, 18, 42 };
                text.generate(68, row_y[0], options.battle_3d    ? "ON" : "OFF", display);
                text.generate(68, row_y[1], options.battle_tint  ? "ON" : "OFF", display);
                text.generate(68, row_y[2], options.rim_lighting ? "ON" : "OFF", display);
                text.generate(68, row_y[3], tod_names[options.time_override + 1], display);
                place_cursor(68, row_y[settings_sel]);
            }
            else
            {
                static constexpr int row_y[3] = { -22, 8, 38 };
                text.generate(68, row_y[0], options.battle_3d    ? "ON" : "OFF", display);
                text.generate(68, row_y[1], options.battle_tint  ? "ON" : "OFF", display);
                text.generate(68, row_y[2], options.rim_lighting ? "ON" : "OFF", display);
                place_cursor(68, row_y[settings_sel]);
            }
            style_text_sprites(display);
        }

        void update_settings(bn::sprite_text_generator& text)
        {
            const int rows = debug_enabled ? 4 : 3;
            if(bn::keypad::up_pressed())
            {
                settings_sel = (settings_sel + rows - 1) % rows;
                refresh_settings(text);
            }
            else if(bn::keypad::down_pressed())
            {
                settings_sel = (settings_sel + 1) % rows;
                refresh_settings(text);
            }
            else if(bn::keypad::a_pressed() || bn::keypad::left_pressed() || bn::keypad::right_pressed())
            {
                const int dir = bn::keypad::left_pressed() ? -1 : 1;
                if(settings_sel == 0)      { options.battle_3d    = !options.battle_3d; }
                else if(settings_sel == 1) { options.battle_tint  = !options.battle_tint; }
                else if(settings_sel == 2) { options.rim_lighting = !options.rim_lighting; }
                else                       { options.time_override = ((options.time_override + 1 + dir + 4) % 4) - 1; }
                refresh_settings(text);
            }
            else if(bn::keypad::b_pressed())
            {
                go_home(text);
            }
        }

        // ---------------------------------------------------------------- REPLAYS

        void open_replays(bn::sprite_text_generator& text)
        {
            app = APP_REPLAYS;
            clear_screen();
            rep_slot = 0;
            rep_act = 0;
            text.generate(SCREEN_CX, -62, "REPLAYS", ui);
            text.generate(SCREEN_CX,  66, "L/R:MODE  A:RUN  B:BACK", ui);
            style_text_sprites(ui);
            refresh_replays(text);
        }

        void refresh_replays(bn::sprite_text_generator& text)
        {
            display.clear();
            const int fc = dbg_btl_cfg ? dbg_btl_cfg->fighter_count : 0;
            bool any_valid = false;
            for(int sl = 0; sl < battle::REPLAY_SLOT_COUNT; ++sl)
            {
                battle::ReplayHeader hdr;
                char buf[34];
                int pos = 0;
                buf[pos++] = (sl == rep_slot) ? '>' : ' ';
                buf[pos++] = char('1' + sl);
                buf[pos++] = ':';
                buf[pos++] = ' ';
                const bool ok = battle::load_replay_header(sl, hdr) && dbg_btl_cfg &&
                                hdr.p1_idx >= 0 && hdr.p1_idx < fc &&
                                hdr.foe_idx >= 0 && hdr.foe_idx < fc;
                if(ok)
                {
                    if(sl == rep_slot) { any_valid = true; }
                    const char* n1 = dbg_btl_cfg->fighter_names[hdr.p1_idx];
                    const char* n2 = dbg_btl_cfg->fighter_names[hdr.foe_idx];
                    for(int k = 0; n1[k] && pos < 13; ++k) { buf[pos++] = n1[k]; }
                    const char* vs = " vs ";
                    for(int k = 0; vs[k] && pos < 19; ++k) { buf[pos++] = vs[k]; }
                    for(int k = 0; n2[k] && pos < 30; ++k) { buf[pos++] = n2[k]; }
                }
                else
                {
                    const char* em = "EMPTY";
                    for(int k = 0; em[k]; ++k) { buf[pos++] = em[k]; }
                }
                buf[pos] = 0;
                text.set_left_alignment();
                text.generate(-106, -30 + sl * 20, buf, display);
            }
            text.set_center_alignment();
            static constexpr const char* act_labels[3] = { "< FULL MATCH >", "< HIGHLIGHT >", "< DELETE >" };
            text.generate(SCREEN_CX, 38, any_valid ? act_labels[rep_act] : "NO REPLAY", display);
            style_text_sprites(display);
            place_cursor(0, -30 + rep_slot * 20);
            if(cursor) { cursor->set_visible(false); }
        }

        void update_replays(bn::sprite_text_generator& text)
        {
            if(bn::keypad::b_pressed()) { go_home(text); return; }
            if(bn::keypad::up_pressed())
            {
                rep_slot = (rep_slot + battle::REPLAY_SLOT_COUNT - 1) % battle::REPLAY_SLOT_COUNT;
                refresh_replays(text);
                return;
            }
            if(bn::keypad::down_pressed())
            {
                rep_slot = (rep_slot + 1) % battle::REPLAY_SLOT_COUNT;
                refresh_replays(text);
                return;
            }
            if(bn::keypad::left_pressed())
            {
                rep_act = (rep_act + 2) % 3;
                refresh_replays(text);
                return;
            }
            if(bn::keypad::right_pressed())
            {
                rep_act = (rep_act + 1) % 3;
                refresh_replays(text);
                return;
            }
            if(bn::keypad::a_pressed())
            {
                battle::ReplayHeader hdr;
                if(!battle::load_replay_header(rep_slot, hdr)) { return; }
                if(rep_act == 2)
                {
                    battle::erase_replay_slot(rep_slot);
                    refresh_replays(text);
                }
                else
                {
                    rep_launch.requested = true;
                    rep_launch.slot = rep_slot;
                    rep_launch.highlight_only = (rep_act == 1);
                    close();
                }
            }
        }

        // ---------------------------------------------------------------- DEBUG BATTLE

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

        // ---------------------------------------------------------------- CHANGELOG

        void open_log(bn::sprite_text_generator& text)
        {
            app = APP_LOG;
            clear_screen();

            log_lines.clear();
            for(int e = 0; e < changelog_count; ++e)
            {
                TextLine wrapped[8];
                const int n = wrap_text(changelog_entries[e], LOG_WIDTH, wrapped, 8);
                for(int i = 0; i < n && !log_lines.full(); ++i) { log_lines.push_back(wrapped[i]); }
                if(!log_lines.full())
                {
                    TextLine blank;
                    blank.text[0] = 0;
                    log_lines.push_back(blank);
                }
            }

            log_scroll = 0;
            text.generate(SCREEN_CX, -60, "CHANGELOG", ui);
            text.generate(SCREEN_CX,  64, "UP/DOWN: SCROLL   B: BACK", ui);
            style_text_sprites(ui);
            refresh_log(text);
        }

        int log_max_scroll() const
        {
            const int extra = log_lines.size() - LOG_LINES;
            return extra > 0 ? extra : 0;
        }

        void refresh_log(bn::sprite_text_generator& text)
        {
            display.clear();
            text.set_left_alignment();
            for(int i = 0; i < LOG_LINES; ++i)
            {
                const int index = log_scroll + i;
                if(index < log_lines.size() && log_lines[index].text[0] != 0)
                {
                    text.generate(SCREEN_L + 4, -38 + i * 16, log_lines[index].text, display);
                }
            }
            text.set_center_alignment();

            if(log_scroll > 0)                { text.generate(SCREEN_R - 4, -38, "^", display); }
            if(log_scroll < log_max_scroll()) { text.generate(SCREEN_R - 4,  42, "v", display); }
            style_text_sprites(display);
        }

        void update_log(bn::sprite_text_generator& text)
        {
            if(bn::keypad::up_pressed() && log_scroll > 0)
            {
                --log_scroll;
                refresh_log(text);
            }
            else if(bn::keypad::down_pressed() && log_scroll < log_max_scroll())
            {
                ++log_scroll;
                refresh_log(text);
            }
            else if(bn::keypad::b_pressed())
            {
                go_home(text);
            }
        }

        // ---------------------------------------------------------------- FLAPPY BIRD (full screen)

        void open_flappy(bn::sprite_text_generator& text)
        {
            app = APP_FLAPPY;
            clear_wallpaper();
            clear_screen();
            clear_flappy();

            for(int r = 0; r < 3; ++r)
            {
                for(int c = 0; c < 4; ++c)
                {
                    bn::sprite_ptr s = bn::sprite_items::phone_fill.create_sprite(bn::fixed(-96 + c * 64), bn::fixed(-64 + r * 64));
                    s.set_bg_priority(0);
                    s.set_z_order(10);
                    fill.push_back(s);
                }
            }

            for(int i = 0; i < FlappyBird::PIPES; ++i)
            {
                for(int k = 0; k < 6; ++k)
                {
                    int frame = 0;
                    if(k == 0) { frame = 1; }
                    if(k == 3) { frame = 2; }
                    bn::sprite_ptr s = bn::sprite_items::flappy_pipe.create_sprite(bn::fixed(0), bn::fixed(0), frame);
                    s.set_bg_priority(0);
                    s.set_z_order(0);
                    s.set_visible(false);
                    pipes.push_back(s);
                }
            }

            bird_sprite = bn::sprite_items::flappy_bird.create_sprite(bn::fixed(FlappyBird::BIRD_X), bn::fixed(0), 0);
            bird_sprite->set_bg_priority(0);
            bird_sprite->set_z_order(-1);
            bird_frame = 0;

            bird.reset(ticks + 1);
            shown_score = -1;
            shown_state = -1;
            refresh_flappy_text(text);
        }

        void refresh_flappy_text(bn::sprite_text_generator& text)
        {
            display.clear();
            shown_score = bird.score;
            shown_state = bird.state;

            char number[16];
            format_int(bird.score, number);
            text.generate(0, -66, number, display);

            if(bird.state == FlappyBird::READY)
            {
                text.generate(0, 30, "A: FLAP   B: EXIT", display);
            }
            else if(bird.state == FlappyBird::DEAD)
            {
                char best_line[24] = { 'B', 'E', 'S', 'T', ' ', 0 };
                format_int(bird.best, best_line + 5);
                text.generate(0, -16, "GAME OVER", display);
                text.generate(0, 4, best_line, display);
                text.generate(0, 30, "A: TRY AGAIN", display);
            }
            style_text_sprites(display);
        }

        void update_flappy(bn::sprite_text_generator& text)
        {
            if(bn::keypad::b_pressed())
            {
                go_home(text);
                return;
            }

            bird.update(bn::keypad::a_pressed());

            for(int i = 0; i < FlappyBird::PIPES; ++i)
            {
                const int x = bird.pipe_x(i);
                const int gap_top = bird.gap_y[i] - FlappyBird::GAP_H / 2;
                const int gap_bottom = bird.gap_y[i] + FlappyBird::GAP_H / 2;
                const bool near_screen = x > -150 && x < 150;

                for(int k = 0; k < 3; ++k)
                {
                    const int top_y = gap_top - 16 - 32 * k;
                    bn::sprite_ptr& up = pipes[i * 6 + k];
                    up.set_position(bn::fixed(x), bn::fixed(top_y));
                    up.set_visible(near_screen && top_y > -96);

                    const int bottom_y = gap_bottom + 16 + 32 * k;
                    bn::sprite_ptr& down = pipes[i * 6 + 3 + k];
                    down.set_position(bn::fixed(x), bn::fixed(bottom_y));
                    down.set_visible(near_screen && bottom_y < 96);
                }
            }

            const int wanted = bird.state == FlappyBird::DEAD ? 2 : int((ticks / 6) % 2);
            if(wanted != bird_frame)
            {
                bird_frame = wanted;
                bird_sprite->set_tiles(bn::sprite_items::flappy_bird.tiles_item(), wanted);
            }
            bird_sprite->set_position(bn::fixed(FlappyBird::BIRD_X), bn::fixed(bird.bird_y()));

            if(bird.score != shown_score || int(bird.state) != shown_state)
            {
                refresh_flappy_text(text);
            }
        }
    };
}

#endif
