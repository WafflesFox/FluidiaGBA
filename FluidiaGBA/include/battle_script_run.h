// ================================================================================================
// The part of Battle that runs a BattleScript (dialogue box, floating text, button masking).
// NOT a normal header: battle.h #includes it INSIDE class Battle. Do not include it anywhere else.
// ================================================================================================

        static unsigned held_to_btn(unsigned h)
        {
            unsigned b = 0;
            if(h & net::Lockstep::H_LEFT)    { b |= BTN_LEFT; }
            if(h & net::Lockstep::H_RIGHT)   { b |= BTN_RIGHT; }
            if(h & net::Lockstep::H_UP)      { b |= BTN_UP; }
            if(h & net::Lockstep::H_DOWN)    { b |= BTN_DOWN; }
            if(h & net::Lockstep::H_ATTACK)  { b |= BTN_A; }
            if(h & net::Lockstep::H_SPECIAL) { b |= BTN_B; }
            if(h & net::Lockstep::H_JUMP)    { b |= BTN_JUMP; }
            if(h & net::Lockstep::H_SHIELD)  { b |= BTN_SHIELD; }
            if(h & net::Lockstep::H_FS)      { b |= BTN_FS; }
            return b;
        }

        static unsigned btn_to_held(unsigned b)
        {
            unsigned h = 0;
            if(b & BTN_LEFT)   { h |= net::Lockstep::H_LEFT; }
            if(b & BTN_RIGHT)  { h |= net::Lockstep::H_RIGHT; }
            if(b & BTN_UP)     { h |= net::Lockstep::H_UP; }
            if(b & BTN_DOWN)   { h |= net::Lockstep::H_DOWN; }
            if(b & BTN_A)      { h |= net::Lockstep::H_ATTACK; }
            if(b & BTN_B)      { h |= net::Lockstep::H_SPECIAL; }
            if(b & BTN_JUMP)   { h |= net::Lockstep::H_JUMP; }
            if(b & BTN_SHIELD) { h |= net::Lockstep::H_SHIELD; }
            if(b & BTN_FS)     { h |= net::Lockstep::H_FS; }
            return h;
        }

        // the real buttons -> only the buttons the script allows
        unsigned script_mask(unsigned h) const
        {
            return btn_to_held(held_to_btn(h) & _sctx.allow);
        }

        // split s into lines of at most max_chars (breaking at spaces); returns the line count
        static int wrap_text(const char* s, int max_chars, int* start, int* len, int max_lines)
        {
            int n = 0, pos = 0;
            while(s[pos] != 0 && n < max_lines)
            {
                while(s[pos] == ' ') { ++pos; }
                if(s[pos] == 0) { break; }
                int e = pos;
                while(s[e] != 0 && e - pos < max_chars && s[e] != '\n') { ++e; }
                int cut = e;
                if(s[e] != 0 && s[e] != '\n') { while(cut > pos && s[cut] != ' ') { --cut; } if(cut > pos) { e = cut; } }
                int te = e;
                while(te > pos && s[te - 1] == ' ') { --te; }
                start[n] = pos; len[n] = te - pos; ++n;
                pos = e;
                if(s[pos] == '\n') { ++pos; }
            }
            return n;
        }

        const char* speaker_name(const char* who) const
        {
            if(who && who[0] == '@') { return g_player_name; }
            return who ? who : "";
        }

        // ---- the dialogue box. Two kinds: _dlg_pause = the fight waits for A (box at the bottom, like the overworld);
        //      otherwise it sits at the top, types itself out, goes away by itself, and the fight keeps running. ----
        int dlg_page_chars() const
        {
            int total = 0;
            for(int l = 0; l < 2; ++l)
            {
                const int k = _dlg_page * 2 + l;
                if(k < _dlg_lines) { total += _dlg_len[k]; }
            }
            return total;
        }

        void draw_dialog_page()
        {
            _dlg_text.clear();
            bn::sprite_text_generator gen(common::variable_8x8_sprite_font);
            gen.set_bg_priority(0);
            gen.set_z_order(-30);
            gen.set_left_alignment();
            const int top = _dlg_pause ? 0 : -104;               // (the box moves up to the top for the non-pausing kind)
            const char* name = speaker_name(_sctx.say_speaker_shown);
            if(name[0]) { gen.generate(-108, 40 + top, name, _dlg_text); }
            int rem = _dlg_reveal;
            for(int l = 0; l < 2 && rem > 0; ++l)
            {
                const int k = _dlg_page * 2 + l;
                if(k >= _dlg_lines) { break; }
                const int n = rem < _dlg_len[k] ? rem : _dlg_len[k];
                rem -= n;
                if(n > 0) { gen.generate(-108, 54 + top + l * 11, bn::string_view(_sctx.say_text_shown + _dlg_start[k], n), _dlg_text); }
            }
            if(_dlg_pause && _dlg_reveal >= dlg_page_chars() && _dlg_page + 1 < _dlg_pages) { gen.generate(106, 70, "v", _dlg_text); }
        }

        void open_dialog(const char* who, const char* text, bool pause)
        {
            _sctx.say_speaker_shown = who;
            _sctx.say_text_shown = text;
            _dlg_pause = pause;
            _dlg_lines = wrap_text(text, 28, _dlg_start, _dlg_len, 12);
            _dlg_pages = (_dlg_lines + 1) / 2;
            if(_dlg_pages < 1) { _dlg_pages = 1; }
            _dlg_page = 0;
            _dlg_reveal = 0;
            _dlg_tick = 0;
            _dlg_hold = 0;
            _float_text.clear();
            _dlg_box.clear();
            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr b = bn::sprite_items::black_block.create_sprite(bn::fixed(-96 + i * 64), pause ? 64 : -64);
                b.set_bg_priority(0);
                b.set_z_order(-25);
                _dlg_box.push_back(b);
            }
            draw_dialog_page();
            _dlg_open = true;
            _sctx.dialog_open = true;
        }

        void close_dialog()
        {
            _dlg_box.clear();
            _dlg_text.clear();
            _dlg_open = false;
            _sctx.dialog_open = false;
        }

        // one frame of typing; returns true when the page is completely shown
        bool dialog_type_tick(bool skip)
        {
            const int total = dlg_page_chars();
            if(_dlg_reveal < total)
            {
                _dlg_reveal = skip ? total : _dlg_reveal + 1;
                if(++_dlg_tick % 3 == 0) { bn::sound_items::pick.play(bn::fixed(0.25)); }
                draw_dialog_page();
                return _dlg_reveal >= total;
            }
            return true;
        }

        void next_dialog_page()
        {
            if(_dlg_page + 1 < _dlg_pages)
            {
                ++_dlg_page; _dlg_reveal = 0; _dlg_hold = 0; _dlg_tick = 0;
                draw_dialog_page();
            }
            else { close_dialog(); }
        }

        void show_float(const char* who, const char* text, int frames)
        {
            _float_text.clear();
            bn::sprite_text_generator gen(common::variable_8x8_sprite_font);
            gen.set_bg_priority(0);
            gen.set_z_order(-30);
            gen.set_center_alignment();
            int st[3], ln[3];
            const int n = wrap_text(text, 28, st, ln, 2);
            const char* name = speaker_name(who);
            int y = -70;
            if(name[0]) { gen.generate(0, y, name, _float_text); y += 11; }
            for(int i = 0; i < n; ++i) { gen.generate(0, y + i * 10, bn::string_view(text + st[i], ln[i]), _float_text); }
            _float_timer = frames;
        }

        void apply_script_requests()
        {
            if(_sctx.say_text)
            {
                const char* who = _sctx.say_speaker;
                const char* txt = _sctx.say_text;
                _sctx.say_text = nullptr;
                open_dialog(who, txt, _sctx.say_pause || _sctx.ending);
            }
            if(_sctx.float_text)
            {
                show_float(_sctx.float_speaker, _sctx.float_text, _sctx.float_frames);
                _sctx.float_text = nullptr;
            }
            if(_sctx.force_result != 0 && _fight.winner < 0)
            {
                _fight.winner = _sctx.force_result > 0 ? 0 : 1;
                _sctx.force_result = 0;
            }
            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                _fight.ai_freeze[i] = _sctx.freeze_ai[i];
                // a computer fighter pressing buttons for the script (act_)
                if(_sctx.act_frames[i] > 0)
                {
                    const unsigned held = btn_to_held(_sctx.act_btns[i]);
                    _fight.script_in[i] = expand_held(held, _act_prev[i]);
                    _fight.script_use[i] = true;
                    _act_prev[i] = held;
                    --_sctx.act_frames[i];
                }
                else { _fight.script_use[i] = false; _act_prev[i] = 0; }
            }
        }

        // the dialogue that PAUSES the fight: A skips the typing, then A turns the page
        void run_dialog()
        {
            const unsigned h = read_player_held();
            _rep_prev_h[0] = script_mask(h);          // so the A that closes the box is not also an attack
            _script_prev_held = held_to_btn(h);
            const bool was_done = _dlg_reveal >= dlg_page_chars();
            dialog_type_tick(bn::keypad::a_pressed() || bn::keypad::b_pressed());
            if(was_done && bn::keypad::a_pressed()) { next_dialog_page(); }
        }

        // the dialogue that does NOT pause: types, waits a moment, next page / closes, all by itself
        void auto_dialog_tick()
        {
            if(!dialog_type_tick(false)) { return; }
            if(++_dlg_hold >= 50 + dlg_page_chars() * 2) { next_dialog_page(); }
        }

        // one frame of the fight. returns true if the fight must NOT advance this frame (a pausing dialogue box is open)
        bool script_frame(bn::sprite_text_generator&)
        {
            if(_dlg_open && _dlg_pause) { events = 0; run_dialog(); return true; }
            if(!_script_started)
            {
                _script_started = true;
                _script->reset();
                _sctx.fight = &_fight;
                _float_timer = 0;
            }
            if(_dlg_open) { auto_dialog_tick(); }
            if(_float_timer > 0 && --_float_timer == 0) { _float_text.clear(); }
            const unsigned raw = held_to_btn(read_player_held());
            _sctx.held = raw;
            _sctx.pressed = raw & ~_script_prev_held;
            _script_prev_held = raw;
            _sctx.fight = &_fight;
            _sctx.ending = false;
            ++_sctx.frame;
            _script->update(_sctx);
            apply_script_requests();
            if(_dlg_open && _dlg_pause) { events = 0; return true; }
            return false;
        }

        // the fight is over (PH_SCRIPT_END): the script may still talk. returns true while it is busy.
        bool script_end_frame(bn::sprite_text_generator&)
        {
            if(_dlg_open) { events = 0; run_dialog(); return true; }
            _sctx.fight = &_fight;
            _sctx.ending = true;
            _sctx.result = _result;
            _sctx.end_busy = false;
            _script->update(_sctx);
            apply_script_requests();
            return _dlg_open || _sctx.end_busy;
        }
