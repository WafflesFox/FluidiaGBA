// ================================================================================================
// Battle::update(): the frame-by-frame state machine (setup, opening, fight, final smash, result, closing...)
//
// NOT a normal header: these are member functions of `class Battle` (battle.h), and battle.h #includes
// this file INSIDE the class body. Do not include it anywhere else.
// ================================================================================================

        // one frame. `text` is the game's text generator.
        void update(bn::sprite_text_generator& text)
        {
            events = 0;

            switch(_phase)
            {
                case PH_SETUP:
                    build_scene(text);
                    _phase = PH_OPENING;
                    break;

                case PH_OPENING:
                    _wipe -= WIPE_SPEED;                                // the blocks slide off to the left
                    if(_wipe <= -WIPE_DISTANCE)
                    {
                        _blocks.clear();
                        _phase = PH_READY;
                        _timer = 60;
                        show_banner(text, "READY?");
                    }
                    else { move_blocks(); }
                    break;

                case PH_READY:
                    if(--_timer <= 0)
                    {
                        if(_net)
                        {
                            _net->in_battle = true;
                            init_net_sync_buffers();
                            _net_sync_ticks = 0;
                            _phase = PH_NET_SYNC;
                        }
                        else
                        {
                            if(_replay_mode == RP_NONE)
                            {
                                _rep_prev_h[0] = read_player_held();
                                _rep_rec.data.header.init_h0 = uint16_t(_rep_prev_h[0]);
                                _rep_rec.data.header.ctrl_idx = int8_t((_debug_enabled && _fight.debug_ai_target == 0) ? 1 : 0);
                                _rep_rec.data.header.cpu_skill = int8_t(_rec_cpu_skill);
                            }
                            if(_replay_mode != RP_NONE)
                            {
                                show_banner(text, (_replay_mode == RP_PLAY_HIGHLIGHT || _hl_only_saved) ? "HIGHLIGHT" : "REPLAY");
                                _banner_timer = 180;
                            }
                            else
                            {
                                show_banner(text, "GO!");
                                _banner_timer = 45;
                                events |= EV_FIGHT;
                            }
                            _phase = PH_FIGHT;
                        }
                    }
                    break;

                case PH_NET_SYNC:
                    bn::link::send((net::PKT_BTL_READY << 12) | 1);
                    _net->poll();
                    if(_net->peer_ready || ++_net_sync_ticks >= 90)
                    {
                        bn::link::send((net::PKT_BTL_READY << 12) | 1);
                        show_banner(text, "GO!");
                        _banner_timer = 45;
                        _phase = PH_FIGHT;
                        events |= EV_FIGHT;
                    }
                    break;

                case PH_FIGHT:
                {
                    if(_replay_mode != RP_NONE && (bn::keypad::start_pressed() || bn::keypad::b_pressed()))
                    {
                        _fs_flash = 0;
                        set_flash(0);
                        _banner.clear();
                        make_blocks();
                        _wipe = WIPE_DISTANCE;
                        move_blocks();
                        _phase = (_replay_mode == RP_PLAY_HIGHLIGHT) ? PH_HL_WIPE_OUT : PH_CLOSING;
                        return;
                    }
                    if(_replay_mode == RP_NONE && _debug_enabled && bn::keypad::start_pressed())
                    {
                        open_debug_menu(text);
                        _phase = PH_DEBUG_MENU;
                        return;
                    }
                    _fight.fs_locked = _fs_locked;
                    if(_script && script_frame(text)) { return; }        // a scripted dialogue is open: the fight is paused
                    Input in[MAX_FIGHTERS] = {};
                    bool stepped = true;               // false on a frame where the sim did not advance (waiting for the peer)
                    bool rec_this_step = false;
                    uint16_t rec_p0 = 0, rec_p1 = 0;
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
                    else if(_replay_mode != RP_NONE)
                    {
                        _rep_play.apply_events(_rep_rec.data, [this](const DbgEvent& e){ apply_replay_debug_event(e); });
                        uint16_t rp0 = 0, rp1 = 0;
                        const ReplayHeader& rh = _rep_rec.data.header;
                        const bool hl_done = (_hl_frames_left == 0);
                        if(hl_done || !_rep_play.next(_rep_rec.data, rp0, rp1))
                        {
                            _fs_flash = 0;
                            set_flash(0);
                            _banner.clear();
                            make_blocks();
                            _wipe = WIPE_DISTANCE;
                            move_blocks();
                            _phase = (_replay_mode == RP_PLAY_HIGHLIGHT) ? PH_HL_WIPE_OUT : PH_CLOSING;
                            return;
                        }
                        if(_hl_frames_left > 0) { --_hl_frames_left; }
                        if(rh.net_mode != 0)
                        {
                            in[0] = expand_held(rp0, _rep_prev_h[0]);
                            in[1] = expand_held(rp1, _rep_prev_h[1]);
                            _rep_prev_h[0] = rp0;
                            _rep_prev_h[1] = rp1;
                        }
                        else
                        {
                            const int ctrl = _rep_ctrl;
                            in[ctrl] = expand_held(rp0, _rep_prev_h[0]);
                            _rep_prev_h[0] = rp0;
                            for(int i = 0; i < MAX_FIGHTERS; ++i)
                            {
                                if(i != ctrl && _fight.f[i].active) { in[i] = _fight.think(i); }
                            }
                        }
                        _fight.step(in);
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
                            rec_p0 = uint16_t(held[0]);
                            rec_p1 = uint16_t(held[1]);
                            rec_this_step = true;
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
                    else
                    {
                        const int ctrl = (_debug_enabled && _fight.debug_ai_target == 0) ? 1 : 0;
                        const unsigned h_now = _script ? script_mask(read_player_held()) : read_player_held();
                        in[ctrl] = expand_held(h_now, _rep_prev_h[0]);
                        _rep_prev_h[0] = h_now;
                        rec_p0 = uint16_t(h_now);
                        rec_this_step = true;
                        for(int i = 0; i < MAX_FIGHTERS; ++i)
                        {
                            if(i != ctrl && _fight.f[i].active) { in[i] = _fight.think(i); }
                        }
                        _fight.step(in);
                    }
                    if(stepped) { collect_events(); }
                    if(stepped && (events & EV_IMPACT) && _fight.winner < 0 && _impact_timer == 0)
                    {
                        _impact_timer = IMPACT_FRAMES;          // hard physical hit: impact frame (see battle_impact.h)
                    }
                    if(rec_this_step)
                    {
                        int sc = 0;
                        if(_fight.ev.ko) { sc += 40; }
                        if(_fight.ev.final_smash_start || _fight.pending_final_smash >= 0 || _fight.pending_combo_atk >= 0) { sc += 35; }
                        if(_fight.ev.hitsmash) { sc += 10; }
                        if(_fight.ev.hit)      { sc += 4; }
                        if(_fight.ev.absorb || _fight.ev.deflect || _fight.ev.boom) { sc += 8; }
                        for(int i = 0; i < 4; ++i)
                        {
                            if(_fight.f[i].active && _fight.f[i].hp > 0 && (_fight.f[i].hp * 100 < _fight.f[i].stats->max_hp * 30))
                            {
                                sc += 1; break;
                            }
                        }
                        _rep_rec.record(rec_p0, rec_p1, sc, _fight.fs_combo_active);
                    }

                    if(_fight.fs_combo_active)
                    {
                        const int ct = _fight.fs_combo_tick;
                        const bool split_boom = (ct >= 75 && ct <= 86);
                        const bool end_boom   = (ct >= 232 && ct <= 246);
                        _shake = split_boom ? ((ct % 2 == 0) ? 3 : -3) : (end_boom ? ((ct % 2 == 0) ? 5 : -5) : 0);
                        if(split_boom)     { set_flash(bn::fixed(86 - ct) / 11); }
                        else if(end_boom)  { set_flash(bn::fixed(246 - ct) / 14); }
                        else
                        {
                            set_flash(0);
                            bn::bg_palettes::set_fade(bn::color(0, 0, 0), bn::fixed(0.60));
                        }
                    }
                    else if(_fight.fs_freeze_timer > 0)
                    {
                        const int elapsed = FS_FREEZE_FRAMES - _fight.fs_freeze_timer;
                        _shake = (elapsed < 10) ? ((elapsed % 2 == 0) ? 2 : -2) : 0;
                        if(elapsed < 10)
                        {
                            set_flash(bn::fixed(10 - elapsed) * bn::fixed(0.09));
                        }
                        else
                        {
                            set_flash(0);
                            bn::bg_palettes::set_fade(bn::color(0, 0, 0), bn::fixed(0.72));
                        }
                    }
                    else
                    {
                        _shake = 0;
                        if(_fs_flash > 0)
                        {
                            --_fs_flash;
                            set_flash(bn::fixed(_fs_flash) / 12);
                        }
                        else
                        {
                            bool any_smash_ready = false;
                            for(int i = 0; i < 4; ++i)
                            {
                                if(!_fight.fs_locked && _fight.f[i].active && _fight.f[i].stats->final_smash_move != nullptr && _fight.f[i].smash >= SMASH_MAX && _fight.f[i].state != ST_KO)
                                {
                                    any_smash_ready = true;
                                }
                            }
                            if(any_smash_ready)
                            {
                                bn::bg_palettes::set_fade(bn::color(0, 0, 0), bn::fixed(0.42));
                            }
                            else if(_tod == 1)
                            {
                                bn::bg_palettes::set_fade(bn::color(18, 7, 4), bn::fixed(0.28));
                            }
                            else if(_tod == 2)
                            {
                                bn::bg_palettes::set_fade(bn::color(1, 3, 12), bn::fixed(0.50));
                            }
                            else
                            {
                                bn::bg_palettes::set_fade(bn::color(0, 0, 0), bn::fixed(0));
                            }
                        }
                    }

                    if(_impact_timer > 0 && _shake == 0) { _shake = (_impact_timer % 2) ? 4 : -4; }

                    const bool combo_hit = _fight.pending_combo_atk >= 0;
                    if((_fight.pending_final_smash >= 0 || combo_hit) && _fs_hit_slow == 0)
                    {
                        if(combo_hit)
                        {
                            _fs_attacker = _fight.pending_combo_atk;
                            _fs_victim = _fight.pending_combo_vic;
                            _fs_id = FS_NONE;                   // FS_NONE = "an in-stage Final Smash is waiting"
                        }
                        else
                        {
                            _fs_attacker = _fight.pending_final_smash;
                            _fs_victim = _fight.pending_final_smash_victim >= 0 ? _fight.pending_final_smash_victim : _fight.foe_of(_fs_attacker);
                            _fs_id = _fight.pending_final_smash_id;
                        }
                        _fs_hit_slow = FS_HIT_SLOW_FRAMES;
                        if(_fight.team_of(_fs_attacker) != _fight.team_of(_fs_victim))      // (hitting a teammate is not an attack)
                        {
                            events &= ~(EV_HIT | EV_SMASH | EV_ELECTRIC_S | EV_ELECTRIC_M | EV_ELECTRIC_H);   // the Final Smash hit has its own sound
                            events |= EV_FS_HIT;
                        }
                    }
                    _fight.pending_final_smash = -1;
                    _fight.pending_final_smash_victim = -1;
                    _fight.pending_final_smash_id = FS_NONE;
                    _fight.pending_combo_atk = -1;
                    _fight.pending_combo_vic = -1;

                    if(_fs_hit_slow > 0 && --_fs_hit_slow == 0)
                    {
                        _fight.fs_hit_slow = false;
                        if(_fs_id == FS_NONE)
                        {
                            _fight.begin_in_stage_fs(_fs_attacker, _fs_victim);     // Harue's plays inside the stage
                            events |= EV_ABSORB;                                    // its sound
                        }
                        else
                        {
                            _fs_timer = 0;
                            _fs_cam_x = 0;
                            _fs_flash = 0;
                            _shake = 0;
                            unload_stage_gfx();
                            set_flash(1);
                            events |= EV_FINAL_SMASH;
                            _phase = PH_FS_ENTER;
                            return;
                        }
                    }

                    if(_banner_timer > 0 && --_banner_timer == 0) { _banner.clear(); }

                    if(_fight.winner >= 0)
                    {
                        _fs_flash = 0;
                        set_flash(0);
                        if(_replay_mode == RP_PLAY_HIGHLIGHT)
                        {
                            _banner.clear();
                            make_blocks();
                            _wipe = WIPE_DISTANCE;
                            move_blocks();
                            _phase = PH_HL_WIPE_OUT;
                            return;
                        }
                        if(_replay_mode == RP_NONE) { _rep_rec.finalize(_fight.winner); }
                        const int me_idx = _net ? _local_idx : ((_debug_enabled && _fight.debug_ai_target == 0) ? 1 : 0);
                        _result = (_fight.winner == me_idx) ? 1 : -1;
                        _phase = Phase(after_fight_phase());
                        _df_t = 0; _df_stage = 0;
                        _timer = RESULT_FRAMES;
                    }
                    break;
                }

                case PH_SCRIPT_END:
                    if(script_end_frame(text)) { return; }
                    _banner.clear();
                    _float_text.clear();
                    _phase = (_defeat_cine && _result < 0) ? PH_DEFEAT : PH_RESULT;
                    _df_t = 0; _df_stage = 0;
                    break;

                case PH_DEFEAT:
                    if(defeat_frame(text)) { df_start_closing(); }
                    return;

                case PH_DEBUG_MENU:
                    update_debug_menu(text);
                    return;

                case PH_FS_ENTER:
                    if(_net) { pump_net(); }
                    build_fs_scene(text);
                    _phase = PH_FS_CUTSCENE;
                    return;

                case PH_FS_CUTSCENE:
                    if(_net) { pump_net(); }
                    update_fs_cutscene(text);
                    return;

                case PH_FS_EXIT:
                {
                    build_scene(text);
                    const FinalSmashDef& fs = final_smash_def(_fs_id);
                    _fight.apply_final_smash_hit(_fs_attacker, _fs_victim, fs.damage, fs.kb_x, fs.kb_y, fs.stun, fs.heal, fs.def_bonus, fs.def_frames);
                    collect_events();
                    if(_fight.winner >= 0)
                    {
                        if(_replay_mode == RP_PLAY_HIGHLIGHT)
                        {
                            _banner.clear();
                            make_blocks();
                            _wipe = WIPE_DISTANCE;
                            move_blocks();
                            _phase = PH_HL_WIPE_OUT;
                            return;
                        }
                        if(_replay_mode == RP_NONE) { _rep_rec.finalize(_fight.winner); }
                        const int me_idx = _net ? _local_idx : ((_debug_enabled && _fight.debug_ai_target == 0) ? 1 : 0);
                        _result = (_fight.winner == me_idx) ? 1 : -1;
                        _phase = Phase(after_fight_phase());
                        _df_t = 0; _df_stage = 0;
                        _timer = RESULT_FRAMES;
                    }
                    else
                    {
                        _fs_flash = 12;
                        // keep _rep_prev_h[0] deterministic across cutscenes for fast-forward highlights
                        if(_net) { _net->clear_cutscene_pending(); }
                        _phase = PH_FIGHT;
                    }
                    break;
                }

                case PH_RESULT:
                {
                    if(_net) { pump_net(); }
                    const bool knockout = !_fight.team_alive(0) || !_fight.team_alive(1);
                    const int t = RESULT_FRAMES - _timer;
                    const bool frozen = knockout && t < KO_FREEZE;
                    const bool slow = knockout && t < KO_SLOW_END;

                    if(knockout && t == 0)
                    {
                        unload_stage_bgs();
                        set_ko_overlay_hidden(true);
                    }
                    else if(knockout && t == 1 && !_ko_bg)
                    {
                        _ko_bg = bn::regular_bg_items::fs_bg.create_bg(0, 0);
                        _ko_bg->set_priority(3);
                    }

                    if(!frozen && (!slow || t % KO_SLOW_RATE == 0))
                    {
                        const Input in[MAX_FIGHTERS] = {};
                        _fight.step(in);
                    }

                    _shake = 0;
                    if(slow)
                    {
                        const int power = 6 - t * 6 / KO_SLOW_END;
                        _shake = (t % 2 == 0) ? power : -power;
                    }

                    if(_ko_bg)
                    {
                        _ko_bg->set_position(-t * 6, _shake);
                    }

                    if(knockout && t == KO_BANNER - 1)
                    {
                        _ko_bg.reset();
                        set_flash(bn::fixed(0.5));
                    }
                    else if(knockout && t == KO_BANNER)
                    {
                        set_ko_overlay_hidden(false);
                        build_stage_bgs();
                    }

                    if(knockout && t <= KO_FLASH) { set_flash(bn::fixed(KO_FLASH - t) / KO_FLASH); }
                    else if(knockout && t >= KO_BANNER && t <= KO_BANNER + 6) { set_flash(bn::fixed(KO_BANNER + 6 - t) / 12); }
                    else if(!knockout && t == 0) { set_flash(0); }

                    if(t == (knockout ? KO_BANNER : 0)) { show_banner(text, _result > 0 ? "GAME!" : "GAY!"); }

                    const bool do_hl = (_replay_mode == RP_NONE && !_debug_ended_early && _rep_rec.can_highlight());
                    if(--_timer <= (do_hl ? 60 : 0))
                    {
                        _ko_bg.reset();
                        set_ko_overlay_hidden(false);
                        _shake = 0;
                        set_flash(0);
                        _banner.clear();
                        make_blocks();
                        _wipe = WIPE_DISTANCE;
                        move_blocks();
                        if(do_hl)
                        {
                            if(_net) { _net->in_battle = false; _net = nullptr; }
                            _phase = PH_HL_WIPE_IN;
                        }
                        else
                        {
                            _phase = PH_CLOSING;
                        }
                    }
                    break;
                }
                case PH_HL_WIPE_IN:
                    _wipe -= WIPE_SPEED;
                    if(_wipe <= 0)
                    {
                        _wipe = 0;
                        move_blocks();
                        unload_stage_gfx();
                        _save_text.clear();
                        text.set_center_alignment();
                        text.generate(0, -6, "HIGHLIGHT REPLAY", _save_text);
                        for(bn::sprite_ptr& sp : _save_text) { sp.set_bg_priority(0); sp.set_z_order(-32005); }
                        _timer = 24;
                        _phase = PH_HL_PREP;
                        return;
                    }
                    move_blocks();
                    return;

                case PH_HL_PREP:
                    if(--_timer > 0) { return; }
                    _save_text.clear();
                    _replay_mode = RP_PLAY_HIGHLIGHT;
                    _hl_frames_left = int(_rep_rec.data.header.highlight_frames);
                    fast_forward_replay(_rep_rec.data.header.highlight_start);
                    build_scene(text);
                    text.set_center_alignment();
                    text.generate(0, -72, "HIGHLIGHT", _banner);
                    for(bn::sprite_ptr& sp : _banner) { sp.set_bg_priority(0); sp.set_z_order(-20); }
                    _banner_timer = 0;
                    _phase = PH_HL_OPEN;
                    break;

                case PH_HL_OPEN:
                    _wipe -= WIPE_SPEED;
                    if(_wipe <= -WIPE_DISTANCE)
                    {
                        _blocks.clear();
                        _phase = PH_FIGHT;
                    }
                    else { move_blocks(); }
                    break;

                case PH_HL_WIPE_OUT:
                    _wipe -= WIPE_SPEED;
                    if(_wipe <= 0)
                    {
                        _wipe = 0;
                        move_blocks();
                        unload_stage_gfx();
                        _save_step = 0;
                        _save_cursor = 0;
                        draw_save_prompt(text);
                        _phase = PH_SAVE_PROMPT;
                        return;
                    }
                    move_blocks();
                    return;

                case PH_SAVE_PROMPT:
                    if(_save_step == 0)
                    {
                        if(bn::keypad::up_pressed() || bn::keypad::down_pressed() ||
                           bn::keypad::left_pressed() || bn::keypad::right_pressed())
                        {
                            _save_cursor = 1 - _save_cursor;
                            draw_save_prompt(text);
                        }
                        else if(bn::keypad::b_pressed() || (bn::keypad::a_pressed() && _save_cursor == 1))
                        {
                            _save_text.clear();
                            finish();
                            return;
                        }
                        else if(bn::keypad::a_pressed() && _save_cursor == 0)
                        {
                            _save_step = 1;
                            _save_cursor = 0;
                            draw_save_prompt(text);
                        }
                    }
                    else if(_save_step == 1)
                    {
                        if(bn::keypad::up_pressed())
                        {
                            _save_cursor = (_save_cursor + REPLAY_SLOT_COUNT - 1) % REPLAY_SLOT_COUNT;
                            draw_save_prompt(text);
                        }
                        else if(bn::keypad::down_pressed())
                        {
                            _save_cursor = (_save_cursor + 1) % REPLAY_SLOT_COUNT;
                            draw_save_prompt(text);
                        }
                        else if(bn::keypad::b_pressed())
                        {
                            _save_step = 0;
                            _save_cursor = 0;
                            draw_save_prompt(text);
                        }
                        else if(bn::keypad::a_pressed())
                        {
                            save_replay_slot(_save_cursor, _rep_rec.data);
                            _save_step = 2;
                            _timer = 40;
                            draw_save_prompt(text);
                        }
                    }
                    else
                    {
                        if(--_timer <= 0 || bn::keypad::a_pressed() || bn::keypad::b_pressed())
                        {
                            _save_text.clear();
                            finish();
                            return;
                        }
                    }
                    return;

                case PH_CLOSING:
                    _wipe -= WIPE_SPEED;
                    if(_wipe <= 0)
                    {
                        _wipe = 0;
                        move_blocks();
                        finish();                                       // the screen is covered: throw the stage away
                        return;
                    }
                    move_blocks();
                    if(_defeat_cine && _result < 0 && _df_t > 0) { return; }       // (the defeat cutscene: don't draw the old scene back in)
                    break;

                default:
                    return;
            }

            update_dmg_nums();
            draw(text);
            impact_post_draw();
        }
