// ================================================================================================
// The debug menu (slot names, stepping, drawing and updating the menu)
//
// NOT a normal header: these are member functions of `class Battle` (battle.h), and battle.h #includes
// this file INSIDE the class body. Do not include it anywhere else.
// ================================================================================================

        // Replays: redo a debug-menu action that was logged while recording
        void apply_replay_debug_event(const DbgEvent& e)
        {
            switch(e.kind)
            {
                case DBGE_AI_MODE:    _fight.debug_ai_mode = e.value; _fight.debug_cd = 0; break;
                case DBGE_FORCE_SLOT: _fight.debug_force_slot = e.value; break;
                case DBGE_TARGET:     _fight.debug_ai_target = e.value; _fight.debug_cd = 0; _rep_ctrl = (e.value == 0) ? 1 : 0; break;
                case DBGE_SKILL:      _fight.debug_ai_skill = e.value; break;
                case DBGE_FILL_SMASH: _fight.f[_rep_ctrl].smash = SMASH_MAX; break;
                case DBGE_HEAL_ALL:
                    for(int i = 0; i < _fight.count; ++i) { _fight.f[i].hp = _fight.f[i].stats->max_hp; }
                    break;
                default: break;
            }
        }

        const MoveSet* debug_active_moveset(const Fighter& df) const
        {
            const FighterStats& s = *df.stats;
            return (df.no_katana && s.alt_moves) ? s.alt_moves : s.moves;
        }

        const Move* debug_active_fs(const Fighter& df) const
        {
            const FighterStats& s = *df.stats;
            return (df.no_katana && s.alt_final_smash_move) ? s.alt_final_smash_move : s.final_smash_move;
        }

        const char* debug_slot_name(int slot) const
        {
            const Fighter& df = _fight.f[_fight.debug_ai_target];
            const MoveSet* ms = debug_active_moveset(df);
            const Move* fs = debug_active_fs(df);
            if(slot == SLOT_COUNT)     { return fs ? fs->name : "NONE"; }
            if(slot == SLOT_COUNT + 1) { return "Place Block"; }
            if(slot == SLOT_COUNT + 2) { return "Craft Weapon"; }
            if(ms && ms->slot[slot])   { return ms->slot[slot]->name; }
            return "NONE";
        }

        bool debug_slot_valid(const FighterStats& s, int slot) const
        {
            const Fighter& df = _fight.f[_fight.debug_ai_target];
            const MoveSet* ms = debug_active_moveset(df);
            const Move* fs = debug_active_fs(df);
            if(slot == SLOT_COUNT)     { return fs != nullptr; }
            if(slot == SLOT_COUNT + 1) { return s.spawns_crafting_table; }
            if(slot == SLOT_COUNT + 2) { return s.spawns_crafting_table; }
            if(!ms || !ms->slot[slot]) { return false; }
            const Move* m = ms->slot[slot];
            for(int prev = 0; prev < slot; ++prev)
            {
                if(ms->slot[prev] == m) { return false; }
            }
            return true;
        }

        void step_debug_slot(int dir)
        {
            const FighterStats& s = *_fight.f[_fight.debug_ai_target].stats;
            const int total = SLOT_COUNT + 3;
            for(int k = 0; k < total; ++k)
            {
                _fight.debug_force_slot = (_fight.debug_force_slot + dir + total) % total;
                if(debug_slot_valid(s, _fight.debug_force_slot)) { return; }
            }
        }

        void draw_debug_menu(bn::sprite_text_generator& text)
        {
            _dbg_text.clear();
            text.set_center_alignment();
            text.generate(0, -52, "DEBUG MENU", _dbg_text);

            const char* ai_str = _fight.debug_ai_mode == DBG_AI_IDLE ? "OFF" :
                                 (_fight.debug_ai_mode == DBG_AI_FORCE ? "FORCE" : "NORMAL");
            const int ctrl = (_fight.debug_ai_target == 0) ? 1 : 0;
            const char* ctrl_name = fighter_def(ctrl)->name;

            text.set_left_alignment();
            char line[32];
            auto put_line = [&](int row, const char* label, const char* val)
            {
                int pos = 0;
                line[pos++] = (row == _dbg_cursor) ? '>' : ' ';
                line[pos++] = ' ';
                for(int i = 0; label[i] && pos < 29; ++i) { line[pos++] = label[i]; }
                if(val)
                {
                    for(int i = 0; val[i] && pos < 29; ++i) { line[pos++] = val[i]; }
                }
                line[pos] = 0;
                text.generate(-84, -38 + row * 14, line, _dbg_text);
            };

            put_line(0, "AI: ", ai_str);
            put_line(1, "MOVE: ", debug_slot_name(_fight.debug_force_slot));
            put_line(2, "CTRL: ", ctrl_name);
            put_line(3, "FILL MY SMASH", _fight.f[ctrl].smash >= SMASH_MAX ? " [FULL]" : " [A]");
            put_line(4, "HEAL BOTH", " [A]");
            put_line(5, "END BATTLE", " [A]");
            int sk = _fight.debug_ai_skill >= 0 ? _fight.debug_ai_skill : _fight.f[_fight.debug_ai_target].stats->ai_skill;
            char sk_buf[6];
            format_int(sk, sk_buf);
            put_line(6, "CPU SKILL: ", sk_buf);

            for(bn::sprite_ptr& sp : _dbg_text) { sp.set_bg_priority(0); sp.set_z_order(-26); }
            text.set_center_alignment();
        }

        void open_debug_menu(bn::sprite_text_generator& text)
        {
            _dbg_cursor = 0;
            if(!debug_slot_valid(*_fight.f[_fight.debug_ai_target].stats, _fight.debug_force_slot))
            {
                step_debug_slot(1);
                _rep_rec.log_debug(DBGE_FORCE_SLOT, _fight.debug_force_slot);
            }
            _dbg_box.clear();
            for(int r = 0; r < 2; ++r)
            {
                for(int c = 0; c < 3; ++c)
                {
                    bn::sprite_ptr b = bn::sprite_items::black_block.create_sprite(-64 + c * 64, -32 + r * 64);
                    b.set_bg_priority(0);
                    b.set_z_order(-25);
                    _dbg_box.push_back(b);
                }
            }
            draw_debug_menu(text);
        }

        void close_debug_menu()
        {
            _dbg_box.clear();
            _dbg_text.clear();
            _phase = PH_FIGHT;
        }

        void update_debug_menu(bn::sprite_text_generator& text)
        {
            if(bn::keypad::start_pressed() || bn::keypad::b_pressed())
            {
                close_debug_menu();
                return;
            }
            bool redraw = false;
            if(bn::keypad::up_pressed())   { _dbg_cursor = (_dbg_cursor + 6) % 7; redraw = true; }
            if(bn::keypad::down_pressed()) { _dbg_cursor = (_dbg_cursor + 1) % 7; redraw = true; }

            const int lr = (bn::keypad::right_pressed() ? 1 : 0) - (bn::keypad::left_pressed() ? 1 : 0);
            const bool ap = bn::keypad::a_pressed();
            const int ctrl = (_fight.debug_ai_target == 0) ? 1 : 0;

            if(_dbg_cursor == 0 && (lr != 0 || ap))
            {
                const int dir = lr != 0 ? lr : 1;
                _fight.debug_ai_mode = (_fight.debug_ai_mode + dir + 3) % 3;
                _fight.debug_cd = 0;
                _rep_rec.log_debug(DBGE_AI_MODE, _fight.debug_ai_mode);
                redraw = true;
            }
            else if(_dbg_cursor == 1 && (lr != 0 || ap))
            {
                step_debug_slot(lr != 0 ? lr : 1);
                _fight.debug_ai_mode = DBG_AI_FORCE;
                _fight.debug_cd = 0;
                _rep_rec.log_debug(DBGE_FORCE_SLOT, _fight.debug_force_slot);
                _rep_rec.log_debug(DBGE_AI_MODE, _fight.debug_ai_mode);
                redraw = true;
            }
            else if(_dbg_cursor == 2 && (lr != 0 || ap))
            {
                for(int k = 0; k < 4; ++k)
                {
                    _fight.debug_ai_target = (_fight.debug_ai_target + (lr != 0 ? lr : 1) + 4) % 4;
                    if(_fight.f[_fight.debug_ai_target].active) { break; }
                }
                _fight.debug_cd = 0;
                _rep_rec.log_debug(DBGE_TARGET, _fight.debug_ai_target);
                if(!debug_slot_valid(*_fight.f[_fight.debug_ai_target].stats, _fight.debug_force_slot))
                {
                    step_debug_slot(1);
                    _rep_rec.log_debug(DBGE_FORCE_SLOT, _fight.debug_force_slot);
                }
                redraw = true;
            }
            else if(_dbg_cursor == 3 && ap)
            {
                _fight.f[ctrl].smash = SMASH_MAX;
                _rep_rec.log_debug(DBGE_FILL_SMASH, 0);
                redraw = true;
            }
            else if(_dbg_cursor == 4 && ap)
            {
                for(int i = 0; i < _fight.count; ++i)
                {
                    _fight.f[i].hp = _fight.f[i].stats->max_hp;
                }
                _rep_rec.log_debug(DBGE_HEAL_ALL, 0);
                redraw = true;
            }
            else if(_dbg_cursor == 5 && ap)
            {
                close_debug_menu();
                _debug_ended_early = true;
                _fs_flash = 0;
                set_flash(0);
                _banner.clear();
                _result = 0;
                make_blocks();
                _wipe = WIPE_DISTANCE;
                move_blocks();
                _phase = PH_CLOSING;
                return;
            }
            else if(_dbg_cursor == 6 && (lr != 0 || ap))
            {
                int cur_sk = _fight.debug_ai_skill >= 0 ? _fight.debug_ai_skill : _fight.f[_fight.debug_ai_target].stats->ai_skill;
                cur_sk += (lr != 0 ? lr * 10 : 10);
                if(cur_sk > 100) { cur_sk = 0; }
                if(cur_sk < 0)   { cur_sk = 100; }
                _fight.debug_ai_skill = cur_sk;
                _rep_rec.log_debug(DBGE_SKILL, cur_sk);
                redraw = true;
            }

            if(redraw) { draw_debug_menu(text); }
        }
