// ================================================================================================
// THE DEFEAT CUTSCENE (story battles only). Plays when the PLAYER loses and set_defeat_cinematic() was called:
//   1. the defeat sound plays again and again, quieter and lower each time (an echo); the screen CRACKS
//   2. EVERYTHING except the player falls apart (every layer and sprite drops away) -> a dark void
//   3. the player slowly drifts to the middle of the screen
//   4. a waving GAME OVER appears, then the enemy's own line is typed under it
//   5. "Try Again?  Yes / No". Yes -> defeat_retry() is true: the game puts you back BEFORE the fight.
// NOT a normal header: battle.h #includes it INSIDE class Battle. Do not include it anywhere else.
// ================================================================================================

        static constexpr int DF_FALL_AT = 56;         // the crack has grown: now it falls apart
        static constexpr int DF_CENTER_AT = 165;      // everything is gone: the player drifts to the middle
        static constexpr int DF_TITLE_AT = 235;       // GAME OVER appears
        static constexpr int DF_TALK_AT = 290;        // the enemy speaks

        void df_drop(bn::sprite_ptr& sp, int t, int delay, int salt)
        {
            const int k = t - delay;
            if(k <= 0) { return; }
            sp.set_y(sp.y() + bn::fixed(k) / 5);                          // it accelerates as it falls
            sp.set_x(sp.x() + bn::fixed((salt % 5) - 2) / 8);             // and drifts a little sideways
            if(sp.y() > 130) { sp.set_visible(false); }
        }
        void df_drop_opt(bn::optional<bn::sprite_ptr>& sp, int t, int delay, int salt) { if(sp) { df_drop(*sp, t, delay, salt); } }

        void df_drop_view(FighterView& v, int t, int delay, bool body)
        {
            int s = 0;
            if(body)
            {
                df_drop(v.sprite, t, delay, s++);
                df_drop_opt(v.shield, t, delay, s++);
                for(bn::optional<bn::sprite_ptr>& sw : v.swipes) { df_drop_opt(sw, t, delay, s++); }
                df_drop_opt(v.jet, t, delay, s++);
                df_drop_opt(v.held, t, delay, s++);
                df_drop_opt(v.pig, t, delay, s++);
                df_drop_opt(v.sword, t, delay, s++);
                df_drop_opt(v.slash_fx, t, delay, s++);
            }
            df_drop(v.hp_back, t, delay + 3, s++);
            df_drop(v.hp_fill, t, delay + 3, s++);
            for(bn::sprite_ptr& sp : v.name) { df_drop(sp, t, delay + 5, s++); }
            for(bn::sprite_ptr& sp : v.hp_text) { df_drop(sp, t, delay + 5, s++); }
            for(bn::sprite_ptr& sp : v.craft_text) { df_drop(sp, t, delay + 5, s++); }
        }

        void df_hide_player_extras()
        {
            if(!_views[0]) { return; }
            FighterView& v = *_views[0];
            if(v.shield) { v.shield->set_visible(false); }
            for(bn::optional<bn::sprite_ptr>& sw : v.swipes) { if(sw) { sw->set_visible(false); } }
            if(v.jet) { v.jet->set_visible(false); }
            if(v.held) { v.held->set_visible(false); }
            if(v.pig) { v.pig->set_visible(false); }
            if(v.sword) { v.sword->set_visible(false); }
            if(v.slash_fx) { v.slash_fx->set_visible(false); }
        }

        // the phase the fight goes to when it is over
        int after_fight_phase() const
        {
            if(_script) { return PH_SCRIPT_END; }
            return (_defeat_cine && _result < 0) ? int(PH_DEFEAT) : int(PH_RESULT);
        }

        void df_start_closing()
        {
            _df_title.clear(); _df_text.clear(); _df_cursor.clear(); _df_crack.clear();
            _df_win_hbe.reset();
            for(bn::optional<bn::regular_bg_position_hbe_ptr>& h : _df_bg_hbe) { h.reset(); }
            bn::bg_palettes::set_transparent_color(_df_saved_color);      // (an optional: nothing saved = the default again)
            set_flash(0);
            make_blocks();
            _wipe = WIPE_DISTANCE;
            move_blocks();
            _phase = PH_CLOSING;
        }

        // the enemy's line: all the letters are made ONCE (hidden) and shown one by one. (Re-making the text every frame
        // fragmented the sprite VRAM and crashed.)
        void df_build_talk(bn::sprite_text_generator&)
        {
            _df_text.clear();
            bn::sprite_text_generator gen(common::variable_8x8_sprite_font);
            gen.set_bg_priority(0);
            gen.set_z_order(-20);
            gen.set_center_alignment();
            int y = 34;
            int expected = 0;
            if(_df_name[0])
            {
                gen.generate(0, y, _df_name, _df_text);
                for(int i = 0; _df_name[i]; ++i) { if(_df_name[i] != ' ') { ++expected; } }
                y += 14;
            }
            const int name_sprites = _df_text.size();
            int sprite_idx = name_sprites, ci = 0;
            for(int l = 0; l < _df_lines; ++l)
            {
                gen.generate(0, y + l * 11, bn::string_view(_defeat_line + _df_start[l], _df_len[l]), _df_text);
                for(int k = 0; k < _df_len[l] && ci < 128; ++k)
                {
                    const char ch = _defeat_line[_df_start[l] + k];
                    if(ch == ' ') { _df_cmap[ci++] = -1; }
                    else          { _df_cmap[ci++] = int8_t(sprite_idx++); ++expected; }
                }
            }
            // (if this font does not make one sprite per letter, just show everything at once)
            _df_cmap_ok = (_df_text.size() == expected) && ci <= 128;
            if(_df_cmap_ok) { for(int i = name_sprites; i < _df_text.size(); ++i) { _df_text[i].set_visible(false); } }
        }

        void df_show_letters(int count)
        {
            if(!_df_cmap_ok) { return; }
            for(int c = 0; c < count && c < 128; ++c)
            {
                const int idx = _df_cmap[c];
                if(idx >= 0 && idx < _df_text.size()) { _df_text[idx].set_visible(true); }
            }
        }

        void df_build_prompt()
        {
            _df_text.clear();
            _df_cursor.clear();
            bn::sprite_text_generator gen(common::variable_8x8_sprite_font);
            gen.set_bg_priority(0);
            gen.set_z_order(-20);
            gen.set_center_alignment();
            gen.generate(0, 40, "Try Again?", _df_text);
            gen.generate(-30, 58, "Yes", _df_text);
            gen.generate(30, 58, "No", _df_text);
            gen.generate(-48, 58, ">", _df_cursor);
            _df_cursor[0].set_bg_priority(0);
            _df_cursor[0].set_z_order(-20);
        }

        // returns true when the whole cutscene is over (the answer is in _defeat_yes)
        bool defeat_frame(bn::sprite_text_generator& text)
        {
            const int t = _df_t++;
            if(t == 0)
            {
                _banner.clear(); _float_text.clear(); _dlg_box.clear(); _dlg_text.clear();
                for(DmgNum& d : _dnums) { d.spr.clear(); d.life = 0; }
                _df_saved_color = bn::bg_palettes::transparent_color();
                df_hide_player_extras();
                for(int k = 0; k < 12; ++k)
                {
                    bn::sprite_ptr c = bn::sprite_items::fl_crack.create_sprite(bn::fixed(-96 + (k % 4) * 64), bn::fixed(-64 + (k / 4) * 64), k);
                    c.set_bg_priority(0);
                    c.set_z_order(-15);
                    _df_crack.push_back(c);
                }
                const char* who = _defeat_who ? _defeat_who : "";
                int n = 0;
                while(who[n] && n < 22 && !(who[n] == ':' )) { _df_name[n] = who[n]; ++n; }
                _df_name[n] = 0;
                _df_lines = wrap_text(_defeat_line ? _defeat_line : "...", 30, _df_start, _df_len, 4);
                _df_total = 0;
                for(int l = 0; l < _df_lines; ++l) { _df_total += _df_len[l]; }
            }

            // ---- the echo: the same sound again, quieter and lower ----
            if(t == 0)       { bn::sound_items::critical.play(bn::fixed(1.0)); }
            else if(t == 10) { bn::sound_items::critical.play(bn::fixed(0.6), bn::fixed(0.85), bn::fixed(0)); }
            else if(t == 22) { bn::sound_items::critical.play(bn::fixed(0.38), bn::fixed(0.72), bn::fixed(0)); }
            else if(t == 36) { bn::sound_items::critical.play(bn::fixed(0.22), bn::fixed(0.6), bn::fixed(0)); }
            else if(t == 52) { bn::sound_items::critical.play(bn::fixed(0.12), bn::fixed(0.5), bn::fixed(0)); }

            // ---- 1. the crack grows ----
            if(t < DF_FALL_AT)
            {
                set_flash(t < 14 ? bn::fixed(14 - t) / 20 : bn::fixed(0));
                const int stage = t < 14 ? 0 : (t < 34 ? 1 : 2);
                if(t == 0 || t == 14 || t == 34)
                {
                    for(int k = 0; k < _df_crack.size(); ++k) { _df_crack[k].set_tiles(bn::sprite_items::fl_crack.tiles_item(), stage * 12 + k); }
                }
                return false;
            }

            // ---- 2. the screen falls apart: the stage is cut into 10 horizontal strips that slide away to the left / right
            //         (alternating, one after another, faster and faster), and every sprite drops ----
            const int f = t - DF_FALL_AT;
            const int H = bn::display::height();
            if(f == 0)
            {
                bn::bg_palettes::set_transparent_color(bn::color(0, 0, 0));
                _floor_pa_hbe.reset(); _floor_dx_hbe.reset(); _floor_dy_hbe.reset(); _floor_bg.reset();     // the 3D floor goes first
                bn::rect_window win = bn::rect_window::internal();
                win.set_boundaries(-80, -120, 80, 120);
                win.set_visible(true);
                for(int r = 0; r < H; ++r) { detail::df_win_buf[r] = bn::pair<bn::fixed, bn::fixed>(0, 0); }
                for(int i = 0; i < 3; ++i)
                {
                    if(!_bgs[i]) { continue; }
                    for(int r = 0; r < H; ++r) { detail::df_bg_buf[i][r] = 0; }
                    _df_bg_hbe[i] = bn::regular_bg_position_hbe_ptr::create_horizontal(*_bgs[i], detail::df_bg_buf[i]);
                    bn::window::outside().set_show_bg(*_bgs[i], false);        // outside the strips the layers are not drawn: void
                }
                _df_win_hbe = bn::rect_window_boundaries_hbe_ptr::create_horizontal(win, detail::df_win_buf);
            }
            if(t < DF_CENTER_AT)
            {
                static constexpr int delays[10] = { 0, 14, 6, 22, 10, 28, 3, 18, 8, 25 };
                for(int b = 0; b < 10; ++b)
                {
                    const int k = f - delays[b];
                    int d = k > 0 ? (k * k) / 6 + k : 0;
                    if(d > 250) { d = 250; }
                    const bool right = (b % 2) == 0;
                    for(int r = b * 16; r < b * 16 + 16 && r < H; ++r)
                    {
                        for(int i = 0; i < 3; ++i) { detail::df_bg_buf[i][r] = right ? bn::fixed(-d) : bn::fixed(d); }      // the picture slides...
                        detail::df_win_buf[r] = right ? bn::pair<bn::fixed, bn::fixed>(d, 0) : bn::pair<bn::fixed, bn::fixed>(0, -d);   // ...and the window follows it
                    }
                }
                for(int i = 0; i < 3; ++i) { if(_df_bg_hbe[i]) { _df_bg_hbe[i]->reload_deltas_ref(); } }
                if(_df_win_hbe) { _df_win_hbe->reload_deltas_ref(); }
                for(int k = 0; k < _df_crack.size(); ++k) { df_drop(_df_crack[k], f, (k % 4) * 3 + (k / 4) * 2, k); }
                for(int i = 0; i < MAX_FIGHTERS; ++i) { if(_views[i]) { df_drop_view(*_views[i], f, 8 + i * 7, i != 0); } }
                for(int i = 0; i < _floor.size(); ++i) { df_drop(_floor[i], f, 4 + (i % 12), i); }
                for(int i = 0; i < _pieces.size(); ++i) { df_drop(_pieces[i].sprite, f, 6 + (i % 9), i); }
                for(int i = 0; i < MAX_PROJECTILES; ++i) { df_drop_opt(_proj[i], f, 5, i); }
                for(int i = 0; i < MAX_EFFECTS; ++i) { df_drop_opt(_fx[i], f, 5, i); }
                for(int i = 0; i < MAX_FIGHTERS; ++i) { df_drop_opt(_katana_sprites[i], f, 8, i); }
                df_drop_opt(_bystander, f, 10, 1);
                if(t == DF_CENTER_AT - 1)
                {
                    // everything is gone: give the sprite VRAM back (the crack alone is 768 tiles)
                    _df_win_hbe.reset();
                    for(bn::optional<bn::regular_bg_position_hbe_ptr>& h : _df_bg_hbe) { h.reset(); }
                    unload_stage_bgs();
                    _df_crack.clear();
                    _floor.clear();
                    _pieces.clear();
                    _bystander.reset();
                    for(int i = 0; i < MAX_PROJECTILES; ++i) { _proj[i].reset(); _label[i].clear(); _label_dx[i].clear(); }
                    for(int i = 0; i < MAX_EFFECTS; ++i) { _fx[i].reset(); }
                    for(int i = 0; i < MAX_FIGHTERS; ++i) { _katana_sprites[i].reset(); _katana_mats[i].reset(); _freeze_aura[i % 2].reset(); }
                    for(int i = 1; i < MAX_FIGHTERS; ++i) { _views[i].reset(); }
                }
                return false;
            }

            // ---- 3. the player drifts to the middle of the screen ----
            if(_views[0])
            {
                bn::sprite_ptr& sp = _views[0]->sprite;
                sp.set_position(sp.x() + (0 - sp.x()) / 28, sp.y() + (bn::fixed(-8) - sp.y()) / 28);
            }

            // ---- 4. GAME OVER (waving) ----
            if(t == DF_TITLE_AT)
            {
                text.set_center_alignment();
                text.generate(0, -52, "GAME OVER", _df_title);
                for(int i = 0; i < _df_title.size(); ++i)
                {
                    _df_title[i].set_bg_priority(0);
                    _df_title[i].set_z_order(-20);
                    _df_title_x[i] = _df_title[i].x();
                }
            }
            for(int i = 0; i < _df_title.size(); ++i)
            {
                static constexpr int wave[24] = { 0, 1, 2, 3, 4, 4, 5, 4, 4, 3, 2, 1, 0, -1, -2, -3, -4, -4, -5, -4, -4, -3, -2, -1 };
                _df_title[i].set_y(-52 + wave[(t / 2 + i * 3) % 24]);
            }

            // ---- 5. the enemy speaks, then "Try Again?" ----
            if(t < DF_TALK_AT) { return false; }
            if(_df_stage == 0)
            {
                _df_stage = 1; _df_reveal = 0; _df_tick = 0;
                df_build_talk(text);
                if(!_df_cmap_ok) { _df_reveal = _df_total; }
            }
            if(_df_stage == 1)
            {
                const bool skip = bn::keypad::a_pressed() || bn::keypad::b_pressed();
                if(_df_reveal < _df_total)
                {
                    _df_reveal = skip ? _df_total : _df_reveal + 1;
                    if(++_df_tick % 3 == 0) { bn::sound_items::pick.play(bn::fixed(0.25)); }
                    df_show_letters(_df_reveal);
                }
                else if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
                {
                    _df_stage = 2; _df_choice = 0;
                    df_build_prompt();
                }
                return false;
            }
            // _df_stage == 2: Yes / No
            if(bn::keypad::left_pressed() || bn::keypad::right_pressed() || bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                _df_choice = 1 - _df_choice;
                bn::sound_items::pick2.play();
                _df_cursor[0].set_x(_df_choice == 0 ? -48 : 12);
            }
            if(bn::keypad::a_pressed())
            {
                bn::sound_items::pick.play();
                _defeat_yes = (_df_choice == 0);
                return true;
            }
            return false;
        }
