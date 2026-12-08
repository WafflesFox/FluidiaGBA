#ifndef GAME_MENU_H
#define GAME_MENU_H

// ================================================================================================
// The title screen + menus + character creator + name entry.
//
//   title_screen()      -> New Game (or Continue if there is a save) -> returns the GameMode to play
//   character_creator() -> pick the 3 fur colors + eyes (preview is the Waffles sprite, recolored live)
//   name_entry()        -> the keyboard (used by the story when it asks for the player's name)
//
// Part of main.cpp. Include it ONLY from main.cpp, after main.cpp's own #includes.
// ================================================================================================

namespace
{
    enum GameMode { MODE_NEW_STORY, MODE_CONTINUE_STORY, MODE_LOBBY };

    // ---------------------------------------------------------------- character creator
    void character_creator(bn::sprite_text_generator& text)
    {
        profile_defaults();
        int idx[4] = { 1, 0, 1, 1 };                       // which swatch each row shows (the defaults chosen in profile_defaults)
        const Swatch* lists[4] = { fur1_swatches, fur2_swatches, fur3_swatches, eye_swatches };
        const int counts[4] = { fur1_count, fur2_count, fur3_count, eye_count };
        const char* labels[4] = { "Fur 1", "Fur 2", "Fur 3", "Eyes" };
        int row = 0;                                       // 0..3 = the swatches, 4 = DONE

        bn::sprite_ptr preview = bn::sprite_items::waffle.create_sprite(-62, 8, first_frame(DOWN, false));
        bn::sprite_palette_ptr pal = bn::sprite_palette_ptr::create_new(bn::sprite_items::waffle.palette_item());
        preview.set_palette(pal);
        bn::sprite_affine_mat_ptr mat = bn::sprite_affine_mat_ptr::create();
        mat.set_scale(3);
        preview.set_affine_mat(mat);
        preview.set_double_size_mode(bn::sprite_double_size_mode::ENABLED);

        bn::vector<bn::sprite_ptr, 64> sprites;
        bool dirty = true;
        int turn = 0, turn_timer = 0;

        auto apply = [&]()
        {
            g_profile.fur1 = lists[0][idx[0]].color;
            g_profile.fur2 = lists[1][idx[1]].color;
            g_profile.fur3 = lists[2][idx[2]].color;
            g_profile.eyes = lists[3][idx[3]].color;
            recolor_fox_palette(pal, g_profile);
        };
        apply();

        while(true)
        {
            if(bn::keypad::up_pressed())   { row = (row + 4) % 5; dirty = true; sfx(2); }
            if(bn::keypad::down_pressed()) { row = (row + 1) % 5; dirty = true; sfx(2); }
            if(row < 4)
            {
                if(bn::keypad::left_pressed())  { idx[row] = (idx[row] + counts[row] - 1) % counts[row]; apply(); dirty = true; sfx(2); }
                if(bn::keypad::right_pressed()) { idx[row] = (idx[row] + 1) % counts[row];                apply(); dirty = true; sfx(2); }
            }
            if(bn::keypad::a_pressed() && row == 4) { sfx(1); break; }

            if(++turn_timer >= 40)       // the preview looks around
            {
                turn_timer = 0;
                turn = (turn + 1) % 4;
                const int dirs[4] = { DOWN, RIGHT, DOWN, LEFT };
                preview.set_tiles(bn::sprite_items::waffle.tiles_item(), first_frame(dirs[turn], false));
            }

            if(dirty)
            {
                dirty = false;
                sprites.clear();
                text.set_center_alignment();
                text.generate(0, -68, "CREATE YOUR FOX", sprites);
                text.set_left_alignment();
                for(int i = 0; i < 4; ++i)
                {
                    bn::string<32> line(row == i ? "> " : "  ");
                    line.append(labels[i]);
                    text.generate(-6, -34 + i * 18, line, sprites);
                    bn::string<24> val("< ");
                    val.append(lists[i][idx[i]].name);
                    val.append(" >");
                    text.generate(52, -34 + i * 18, val, sprites);
                }
                text.generate(-6, 44, row == 4 ? "> DONE" : "  DONE", sprites);
                text.set_center_alignment();
                text.generate(0, 70, "Up/Down: row   Left/Right: change", sprites);
            }
            bn::core::update();
        }
        text.set_center_alignment();
    }

    // ---------------------------------------------------------------- name entry (the keyboard)
    // `name` holds the default on entry and the chosen name on exit (A: type, B: erase, START: done).
    // The letter grid is drawn ONCE and only a small cursor moves: re-creating ~65 text sprites on every
    // key press fragmented the sprite VRAM and crashed ("Sprite tiles allocate failed").
    void name_entry(bn::sprite_text_generator& text, bn::string<11>& name)
    {
        constexpr const char* rows[5] = { "ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "abcdefghijklm", "nopqrstuvwxyz", "0123456789 .-" };
        constexpr int w = 13;
        int cx = 0, cy = 0;
        const bn::string<11> fallback = name;

        bn::sprite_text_generator small(common::variable_8x8_sprite_font);     // 1 tile per letter instead of 2
        small.set_bg_priority(0);
        small.set_center_alignment();
        bn::vector<bn::sprite_ptr, 80> grid;
        bn::vector<bn::sprite_ptr, 1> cursor;
        bn::vector<bn::sprite_ptr, 24> head;
        bn::vector<bn::sprite_ptr, 32> foot;

        small.generate(0, -66, "What is your name?", foot);
        small.generate(0, 68, "A:type   B:erase   START:done", foot);
        for(int r = 0; r < 5; ++r)
        {
            for(int c = 0; c < w; ++c)
            {
                const char ch = rows[r][c];
                if(ch == ' ') { continue; }
                bn::string<2> one;
                one.push_back(ch);
                small.generate(bn::fixed(-84 + c * 14), bn::fixed(-20 + r * 16), one, grid);
            }
        }
        small.generate(0, 0, "^", cursor);
        bool redraw_head = true;
        bool cursor_moved = true;

        while(true)
        {
            if(bn::keypad::left_pressed())  { cx = (cx + w - 1) % w; cursor_moved = true; sfx(2); }
            if(bn::keypad::right_pressed()) { cx = (cx + 1) % w;     cursor_moved = true; sfx(2); }
            if(bn::keypad::up_pressed())    { cy = (cy + 4) % 5;     cursor_moved = true; sfx(2); }
            if(bn::keypad::down_pressed())  { cy = (cy + 1) % 5;     cursor_moved = true; sfx(2); }
            if(bn::keypad::a_pressed() && name.size() < 10)
            {
                name.push_back(rows[cy][cx]);
                redraw_head = true; sfx(1);
            }
            if(bn::keypad::b_pressed() && !name.empty()) { name.pop_back(); redraw_head = true; sfx(2); }
            if(bn::keypad::start_pressed())
            {
                if(name.empty()) { name = fallback; }
                sfx(1);
                break;
            }

            if(cursor_moved)
            {
                cursor_moved = false;
                cursor[0].set_position(-84 + cx * 14, -20 + cy * 16 + 8);
            }
            if(redraw_head)
            {
                redraw_head = false;
                head.clear();
                bn::string<16> shown(name);
                shown.append("_");
                small.generate(0, -48, shown, head);
            }
            bn::core::update();
        }
        (void)text;
    }

    // ---------------------------------------------------------------- title screen
    // returns the GameMode. (After "New Game" the character creator has already run and g_profile is filled.)
    int title_screen(bn::sprite_text_generator& text)
    {
        bn::regular_bg_ptr mountains = bn::regular_bg_items::layer_2_mountains.create_bg(0, 0);
        bn::regular_bg_ptr hills     = bn::regular_bg_items::layer_3_hills.create_bg(0, 0);
        bn::regular_bg_ptr forest    = bn::regular_bg_items::layer_4_forest.create_bg(0, 0);
        mountains.set_priority(3);
        hills.set_priority(2);
        forest.set_priority(1);
        text.set_bg_priority(0);

        bn::fixed camera = 0;
        bn::fixed step = 0.25;
        const bn::fixed mountains_speed = 0.25;
        const bn::fixed hills_speed = 0.5;

        bn::vector<bn::sprite_ptr, 32> title;
        bn::vector<bn::sprite_ptr, 32> prompt;
        bn::vector<bn::sprite_ptr, 32> footer;
        bn::vector<bn::sprite_ptr, 48> menu_sprites;

        text.set_center_alignment();
        text.generate(0, -20, "FLUIDIA", title);
        enlarge(title, -20, 2);
        text.generate(0, 40, "PRESS START", prompt);
        text.generate(-65, 70, "version " GAME_VER, footer);
        text.generate(70, 70, "By Waffles Fox", footer);

        bool visible = true;
        int frame = 0;
        MusicPlayer music; music.play_xm(bn::music_items::title_screen);

        enum Screen { SC_PRESS_START, SC_MAIN, SC_CONTINUE, SC_ERASE };
        int screen = SC_PRESS_START;
        int sel = 0;
        bool has_save = save_exists();
        bool menu_dirty = false;
        int result = -1;

        auto draw_menu = [&](const char* const* items, int n, const char* hint)
        {
            menu_sprites.clear();
            text.set_center_alignment();
            for(int i = 0; i < n; ++i)
            {
                bn::string<32> line(sel == i ? "> " : "  ");
                line.append(items[i]);
                text.generate(0, 28 + i * 16, line, menu_sprites);
            }
            if(hint) { text.generate(0, 66, hint, menu_sprites); }
        };

        while(result < 0)
        {
            if(screen == SC_PRESS_START)
            {
                if(++frame == 30)
                {
                    frame = 0;
                    visible = !visible;
                    for(bn::sprite_ptr& s : prompt) { s.set_visible(visible); }
                }
                if(bn::keypad::start_pressed() || bn::keypad::a_pressed())
                {
                    sfx(1);
                    screen = SC_MAIN; sel = 0; menu_dirty = true;
                    prompt.clear(); footer.clear();
                }
            }
            else if(screen == SC_MAIN)
            {
                if(!has_save)
                {
                    if(bn::keypad::a_pressed() || bn::keypad::start_pressed())
                    {
                        sfx(1);
                        music.stop();
                        menu_sprites.clear(); title.clear();
                        mountains.set_visible(false); hills.set_visible(false); forest.set_visible(false);
                        character_creator(text);
                        result = MODE_NEW_STORY;
                    }
                }
                else
                {
                    if(bn::keypad::a_pressed() || bn::keypad::start_pressed()) { sfx(1); screen = SC_CONTINUE; sel = 0; menu_dirty = true; }
                    if(bn::keypad::select_pressed()) { sfx(2); screen = SC_ERASE; sel = 1; menu_dirty = true; }
                }
            }
            else if(screen == SC_CONTINUE)
            {
                if(bn::keypad::up_pressed() || bn::keypad::down_pressed()) { sfx(2); sel = 1 - sel; menu_dirty = true; }
                if(bn::keypad::b_pressed()) { sfx(2); screen = SC_MAIN; menu_dirty = true; }
                else if(bn::keypad::a_pressed()) { sfx(1); result = (sel == 0) ? MODE_CONTINUE_STORY : MODE_LOBBY; }
            }
            else   // SC_ERASE
            {
                if(bn::keypad::up_pressed() || bn::keypad::down_pressed()) { sfx(2); sel = 1 - sel; menu_dirty = true; }
                if(bn::keypad::b_pressed()) { sfx(2); screen = SC_MAIN; menu_dirty = true; }
                else if(bn::keypad::a_pressed())
                {
                    sfx(1);
                    if(sel == 0) { erase_save(); has_save = false; }
                    screen = SC_MAIN; menu_dirty = true;
                }
            }

            if(menu_dirty && result < 0)
            {
                menu_dirty = false;
                if(screen == SC_MAIN)          { static const char* it_new[] = { "New Game" }; static const char* it_cont[] = { "Continue" };
                                                 sel = 0; draw_menu(has_save ? it_cont : it_new, 1, has_save ? "SELECT: erase save" : nullptr); }
                else if(screen == SC_CONTINUE) { static const char* it[] = { "Story Mode", "Battle Multiplayer" }; draw_menu(it, 2, "B: back"); }
                else                           { static const char* it[] = { "Yes, erase it", "No" }; menu_sprites.clear(); text.generate(0, 16, "Erase your save?", menu_sprites); 
                                                 for(int i = 0; i < 2; ++i) { bn::string<32> l(sel == i ? "> " : "  "); l.append(it[i]); text.generate(0, 36 + i * 16, l, menu_sprites); } }
            }

            camera += step;
            if(camera > 40 || camera < -40) { step = -step; }
            if(mountains.visible()) { mountains.set_x(-camera * mountains_speed); hills.set_x(-camera * hills_speed); forest.set_x(-camera); }
            music.update();
            bn::core::update();
        }
        music.stop();
        return result;
    }
}

#endif
