#ifndef GAME_PLAY_H
#define GAME_PLAY_H

// ================================================================================================
// game_screen(): the overworld game loop (walking, NPCs, battles, link)
//
// Part of main.cpp. Include it ONLY from main.cpp, after main.cpp's own #includes and in the order
// listed there: it uses everything main.cpp has declared before it.
// ================================================================================================

namespace
{
    void game_screen(bn::sprite_text_generator& text, int mode)
    {
        bn::fixed x = 12 * T + 8;
        bn::fixed y = 16 * T;
        int current_map = MAP_FOREST;
        int player_level = 0;
        phone::GameClock clock;
        int last_saved_hour = clock.hour();
        init_npc_saves();
        init_object_saves();
        int saved_map, saved_x, saved_y, saved_level, saved_clock;
        if(mode == MODE_NEW_STORY)
        {
            // a brand new story: g_profile already holds the character the player made (character_creator)
            player_level = map_default_level(current_map, x.integer(), y.integer() + FEET);
        }
        else if(load_game(saved_map, saved_x, saved_y, saved_level, saved_clock))
        {
            current_map = saved_map;
            x = saved_x;
            y = saved_y;
            player_level = saved_level;
            clock.minutes = saved_clock;
            last_saved_hour = clock.hour();
        }
        else
        {
            profile_defaults();
            player_level = map_default_level(current_map, x.integer(), y.integer() + FEET);
        }
        if(mode == MODE_LOBBY)
        {
            // the battle lobby: a room of its own, nobody follows you, nothing is saved
            current_map = MAP_LOBBY;
            x = 9 * T + 8;
            y = 8 * T;
            player_level = 0;
            for(int i = 0; i < npc_count; ++i) { npc_save[i].following = false; }
        }
        battle::g_player_name = g_profile.name;

        bn::vector<bn::sprite_ptr, 32> text_sprites;
        bn::vector<bn::sprite_ptr, 32> pause_text_sprites;
        text.set_center_alignment();
        text.generate(-65,70, map_name(current_map), text_sprites);

        // int chunk = 0;
        // bn::sound_handle music = gameMusic_chunk(chunk).play();
        MusicPlayer music;
        play_overworld_music(music, current_map, clock.time_of_day());
        // bn::sprite_ptr player = bn::sprite_items::player.create_sprite(0, -40);
        // bn::fixed vy = 0;
        // const bn::fixed gravity = 0.15;
        // const bn::fixed floor_y = 64;
        int dir = DOWN;
        int step = 0;
        int ow_anim_tick = 0;
        int timer = 0;
        int shown = first_frame(dir, false);
        bn::sprite_ptr waffle = bn::sprite_items::waffle.create_sprite(0, 0, shown);
        bn::sprite_palette_ptr waffle_pal = bn::sprite_palette_ptr::create_new(bn::sprite_items::waffle.palette_item());
        recolor_fox_palette(waffle_pal, g_profile);          // Elliot's colors
        waffle.set_palette(waffle_pal);
        waffle.set_bg_priority(1); // frontshot the tree (between the ground and the roofs)
        bool paused = false;

        const int feet = 12;   // check the ground at the players feet, not the middle of the sprite
        
        bn::vector<Npc, 8> npcs;
        spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);

        BN_DATA_EWRAM static OverworldMap ow_map;
        BN_DATA_EWRAM static TreePool ow_trees;
        BN_DATA_EWRAM static ObjectPool ow_objects;
        BN_DATA_EWRAM static OverworldLighting ow_lighting;
        BN_DATA_EWRAM static OverworldFx ow_fx;
        ow_fx.setup(current_map);
        ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map));
        ow_map.load(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
        ow_trees.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
        ow_objects.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
        bool wait_warp_exit = false;

        Conversation talk;                    // the dialogue box: who we talk to, which node, which answer is picked
        BN_DATA_EWRAM static phone::Phone phone_ui;     // static: it is big, so it lives in normal memory, not on the small stack
        BN_DATA_EWRAM static battle::Battle battle_ui;
        static const battle::StageDef* const replay_stages[MAP_COUNT] =
        {
            &forest_stage, &town_stage, &interior_stage, &interior_stage, &interior_stage, &interior_stage, &interior_stage,
            &interior_stage, &interior_stage, &interior_stage, &interior_stage,
        };
        battle_ui.set_replay_catalog(playable_fighters, playable_count, replay_stages, MAP_COUNT);
        bool debug_mode = false;
        auto current_tod = [&]() -> int
        {
            if(debug_mode && phone_ui.settings().time_override >= 0)
            {
                return phone_ui.settings().time_override;
            }
            return clock.time_of_day();
        };
        bn::vector<bn::sprite_ptr, 8> debug_text_sprites;
        DebugHud debug_hud;                   // RAM / stack / sprite counters, drawn while debug_mode is on
        net::LinkSession net_session;
        bn::optional<bn::sprite_ptr> remote_waffle;
        bn::optional<bn::sprite_palette_ptr> remote_pal;
        bn::fixed remote_draw_x = 0;
        bn::fixed remote_draw_y = 0;
        int remote_step = 0;
        int remote_anim_timer = 0;
        int remote_shown = first_frame(DOWN, false);

        bn::vector<bn::sprite_ptr, 12> conn_text_sprites;
        int conn_banner_timer = 0;

        enum NetPrompt { NP_NONE, NP_CONFIRM_REQ, NP_WAIT_REPLY, NP_INCOMING_REQ, NP_DECLINED };
        int net_prompt = NP_NONE;
        int net_choice = 0;
        int net_prompt_timer = 0;
        int decline_send_timer = 0;
        bool net_battle_pending = false;
        bn::vector<bn::sprite_ptr, 4> net_box;
        bn::vector<bn::sprite_ptr, 32> net_prompt_text;
        bn::vector<bn::sprite_ptr, 24> net_prompt_choices;

        auto close_net_prompt = [&]()
        {
            net_prompt = NP_NONE;
            net_box.clear();
            net_prompt_text.clear();
            net_prompt_choices.clear();
        };

        auto draw_net_choices = [&](const char* a, const char* b)
        {
            net_prompt_choices.clear();
            text.set_center_alignment();
            bn::string<20> l0(net_choice == 0 ? "> " : "  "); l0.append(a);
            bn::string<20> l1(net_choice == 1 ? "> " : "  "); l1.append(b);
            text.generate(-60, 72, l0, net_prompt_choices);
            text.generate(60, 72, l1, net_prompt_choices);
        };

        auto open_net_box = [&](const char* title, const char* body, const char* c0, const char* c1)
        {
            net_box.clear();
            net_prompt_text.clear();
            net_prompt_choices.clear();
            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr b = bn::sprite_items::black_block.create_sprite(bn::fixed(-96 + i * 64), 64);
                b.set_bg_priority(0);
                net_box.push_back(b);
            }
            text.set_center_alignment();
            text.generate(-80, 40, title, net_prompt_text);
            text.generate(0, 56, body, net_prompt_text);
            net_choice = 0;
            if(c0 && c1) { draw_net_choices(c0, c1); }
        };

        // screen transition state
        bn::vector<bn::sprite_ptr, 12> blocks;   // the black block
        int trans_phase = 0;                     // 0 = none, 1 = block closing over the screen, 2 = block moving away
        int trans_warp = 0;                      // which warp of the current map we are going through
        int trans_dir = DOWN;                    // the way the player was facing when it started
        bn::fixed trans_pos = 0;                 // 0 = the block covers the whole screen
        int battle_npc = -1;
        int active_btl_map = MAP_FOREST;                     // >= 0: the wipe that is closing is the start of a battle against this NPC
        // bool snepTalked = false;
        // DEBUGGING THE TEXT BOX
        // bn::vector<bn::sprite_ptr, 8> test_sprites;
        // text.generate(0, -40, "TEST", test_sprites);

        auto render_ow = [&](bn::fixed fx, bn::fixed fy, bool ow_frozen, bool moving, bool running)
        {
                // ---- camera: follows the player, stops at the edges of the current map ----
                const int map_w = map_width(current_map);
                const int map_h = map_height(current_map);
                const int player_prio = map_bg_priority(current_map, x.integer(), y.integer() + feet, player_level);
                const int remote_lvl = map_default_level(current_map, remote_draw_x.integer(), remote_draw_y.integer() + feet);
                const int remote_prio = map_bg_priority(current_map, remote_draw_x.integer(), remote_draw_y.integer() + feet, remote_lvl);

                ow_fx.update(fx, fy, dir, moving, running, map_w, map_h, npcs,
                             player_prio, current_map,
                             net_session.connected && net_session.has_remote_pos && net_session.remote_map == current_map,
                             remote_draw_x, remote_draw_y, remote_prio, ow_frozen);

                const int icx = ow_fx.cam_x.integer();
                const int icy = ow_fx.cam_y.integer();
                ow_map.update(icx, icy);
                ow_trees.update(current_map, icx, icy);
                if(!ow_frozen) { ++ow_anim_tick; }
                ow_objects.update(current_map, icx, icy, ow_anim_tick);

                waffle.set_position(x - icx, y - icy);
                waffle.set_bg_priority(player_prio);
                waffle.set_z_order(-(y.integer() + feet));

                for(Npc& n : npcs)
                {
                    const int sx = n.x.integer() - icx;
                    const int sy = n.y.integer() - icy;
                    const bool vis = abs_int(sx) <= 137 && abs_int(sy) <= 97;
                    if(!vis)
                    {
                        n.drop_sprite();
                    }
                    else
                    {
                        n.ensure_sprite(current_map);
                        n.sprite->set_visible(true);
                        n.sprite->set_position(sx, sy);
                        n.sprite->set_bg_priority(map_bg_priority(current_map, n.x.integer(), n.y.integer() + feet, n.level));
                        n.sprite->set_z_order(-(n.y.integer() + feet));
                    }
                }

                if(net_session.connected && net_session.has_remote_pos && net_session.remote_map == current_map)
                {
                    if(abs_int(net_session.remote_x - remote_draw_x.integer()) > 48 ||
                       abs_int(net_session.remote_y - remote_draw_y.integer()) > 48)
                    {
                        remote_draw_x = net_session.remote_x;
                        remote_draw_y = net_session.remote_y;
                    }
                    else
                    {
                        remote_draw_x += (bn::fixed(net_session.remote_x) - remote_draw_x) / 3;
                        remote_draw_y += (bn::fixed(net_session.remote_y) - remote_draw_y) / 3;
                    }
                    if(net_session.remote_moving)
                    {
                        if(++remote_anim_timer >= (net_session.remote_running ? 5 : 8))
                        {
                            remote_anim_timer = 0;
                            remote_step = (remote_step + 1) % 4;
                        }
                    }
                    else { remote_step = 0; remote_anim_timer = 0; }
                    if(!remote_waffle)
                    {
                        remote_waffle = bn::sprite_items::waffle.create_sprite(0, 0, remote_shown);
                        remote_waffle->set_bg_priority(1);
                        if(!remote_pal && bn::sprite_palettes::available_colors_count() >= 64)
                        {
                            remote_pal = bn::sprite_palette_ptr::create_new(bn::sprite_items::waffle.palette_item());
                            remote_pal->set_fade(bn::color(6, 18, 31), 0.35);
                        }
                        if(remote_pal) { remote_waffle->set_palette(*remote_pal); }
                    }
                    const int rwanted = first_frame(net_session.remote_dir, net_session.remote_running) + walk_cycle[remote_step];
                    if(rwanted != remote_shown)
                    {
                        remote_shown = rwanted;
                        remote_waffle->set_tiles(bn::sprite_items::waffle.tiles_item(), rwanted);
                    }
                    remote_waffle->set_visible(true);
                    remote_waffle->set_position(remote_draw_x - icx, remote_draw_y - icy);
                    remote_waffle->set_bg_priority(remote_prio);
                    remote_waffle->set_z_order(-(remote_draw_y.integer() + feet));
                }
                else { remote_waffle.reset(); }
        };

        // rules for every fight outside the scripted ones: story = Elliot's colors + Final Smash locked until the story opens it
        auto prep_battle = [&](bool story_rules)
        {
            battle_ui.set_script(nullptr);
            battle_ui.set_fs_locked(story_rules && !has_flag(SF_FINAL_SMASH_OPEN));
            battle::g_player_recolor = story_rules ? battle_player_recolor : nullptr;
            battle::g_player_name = g_profile.name;
        };

        #include "game_story_run.h"

        if(mode == MODE_NEW_STORY)
        {
            clock.minutes = 17 * 60 + 30;           // the story starts in the late afternoon (it "gets dark" at the end of the chapter)
            run_cutscene(CUT_INTRO, true);
        }

        while(true)
        {
            // ---- the phone: L opens it, and the world freezes while it is open ----
            // ---- the battle: while it runs, the world is hidden and frozen ----
            if(battle_ui.active())
            {
                battle_ui.update(text);
                if(battle_ui.active() && battle_ui.in_result())
                {
                    music.stop();
                }
                else if(battle_ui.active() && map_def(active_btl_map).btl_music == nullptr)
                {
                    const int mood = battle_ui.music_mood();
                    if(mood == 1)      { music.switch_xm_smooth(bn::music_items::battle_winning, BATTLE_WINNING_ORDERS); }
                    else if(mood == 2) { music.switch_xm_smooth(bn::music_items::battle_losing,  BATTLE_LOSING_ORDERS);  }
                    else               { music.switch_xm_smooth(bn::music_items::battle_normal,  BATTLE_NORMAL_ORDERS);  }
                }

                const unsigned ev = battle_ui.events;                   // sound effects: change these numbers to your own sounds
                if(ev & battle::EV_SHOT) { sfx(7); }
                if(ev & battle::EV_HIT)  { sfx(4); }
                if(ev & battle::EV_KO)   { sfx(6); sfx(11);}
                if(ev & battle::EV_BLOCKED) {sfx(8);}
                if(ev & battle::EV_FIGHT) {sfx(9);}
                if(ev & battle::EV_SWING) {sfx(7);}
                if(ev & battle::EV_ABSORB) {sfx(15);}
                if(ev & battle::EV_BOOM) {sfx(13);}
                if(ev & battle::EV_FINAL_SMASH){sfx(18);}
                if(ev & battle::EV_SMASH){sfx(5);}
                if(ev & battle::EV_GRAB){sfx(16);}
                if(ev & battle::EV_MINING){sfx(17);}
                if(ev & battle::EV_EAT){sfx(23);}
                if(ev & battle::EV_SHIELD_ON){sfx(12);}
                // if(ev & battle::EV_SHIELD_OFF){sfx(14);}
                if(ev & battle::EV_DEFLECT){sfx(24);}
                if(ev & battle::EV_CHARGED){sfx(20);}
                if(ev & battle::EV_ELECTRIC_S){sfx(25);}
                if(ev & battle::EV_ELECTRIC_M){sfx(26);}
                if(ev & battle::EV_ELECTRIC_H){sfx(27);}
                if(ev & battle::EV_FS_HIT){sfx(6);}

                if(!battle_ui.active())                                 // it just ended: the black blocks cover the screen again
                {
                    music.update();
                    bn::core::update();
                    ow_fx.setup(current_map);
                    ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map));
                    ow_map.load(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                    ow_trees.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                    ow_objects.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                    waffle.set_visible(true);
                    net_session.local_invite = net::INV_NONE;
                    spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);
                    text.set_center_alignment();
                    text.generate(-65,70, map_name(current_map), text_sprites);
                    if(debug_mode) { text.set_right_alignment(); text.generate(112, -70, "DEBUG", debug_text_sprites); text.set_center_alignment(); }
                    music.stop();
                    bn::sound::stop_all();                  // don't rely on the handle after a busy battle
                    play_overworld_music(music, current_map, current_tod());
                    battle_ui.release_blocks(blocks);                   // take the blocks back and slide them away, like after a warp
                    trans_phase = 2;
                    trans_dir = RIGHT;
                    trans_pos = 0;
                }
            }
            else if(phone_ui.active())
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
                        prep_battle(false);
                        battle_ui.set_options(phone_ui.settings().battle_3d, phone_ui.settings().battle_tint,
                                              map_night_affected(dbg_req.stage) ? current_tod() : 0);
                        const battle::FighterDef* p1_ally = (dbg_req.p1_ally >= 0 && dbg_req.p1_ally < playable_count) ? playable_fighters[dbg_req.p1_ally] : nullptr;
                        const battle::FighterDef* foe2    = (dbg_req.foe2 >= 0 && dbg_req.foe2 < playable_count) ? playable_fighters[dbg_req.foe2] : nullptr;
                        battle_ui.start(*playable_fighters[dbg_req.p1], *playable_fighters[dbg_req.foe1],
                                        map_stage(dbg_req.stage), blocks, text, unsigned(random_int(60000) + 1),
                                        p1_ally, battle::Buff(), nullptr, debug_mode, nullptr, -1, &waffle_fighter, foe2);
                        continue;
                    }
                    phone::ReplayLaunch rep_req;
                    if(phone_ui.consume_replay_launch(rep_req))
                    {
                        battle::ReplayHeader hdr;
                        if(battle::load_replay_header(rep_req.slot, hdr))
                        {
                            music.update();
                            bn::core::update();
                            make_blocks(blocks);
                            move_blocks(blocks, RIGHT, 0);
                            active_btl_map = hdr.stage_idx;
                            play_battle_music(music, hdr.stage_idx);
                            prep_battle(false);
                            battle_ui.set_options(phone_ui.settings().battle_3d, phone_ui.settings().battle_tint,
                                                  map_night_affected(hdr.stage_idx) ? current_tod() : 0);
                            if(battle_ui.start_replay(rep_req.slot, rep_req.highlight_only, blocks, text, &waffle_fighter))
                            {
                                continue;
                            }
                            blocks.clear();
                        }
                    }
                    music.update();
                    bn::core::update();
                    ow_fx.setup(current_map);
                    ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map));
                    ow_map.load(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                    ow_trees.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                    ow_objects.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer(), ow_anim_tick);
                    waffle.set_visible(true);
                    spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);
                    text.set_center_alignment();
                    text.generate(-65, 70, map_name(current_map), text_sprites);
                    if(debug_mode)
                    {
                        text.set_right_alignment();
                        text.generate(112, -70, "DEBUG", debug_text_sprites);
                        text.set_center_alignment();
                    }
                }
            }
            else if(!paused && trans_phase == 0 && !talk.active() &&
                    bn::keypad::select_held() && bn::keypad::l_held() && bn::keypad::r_held() &&
                    (bn::keypad::select_pressed() || bn::keypad::l_pressed() || bn::keypad::r_pressed()))
            {
                debug_mode = !debug_mode;
                sfx(debug_mode ? 12 : 2);
                debug_text_sprites.clear();
                if(debug_mode)
                {
                    text.set_right_alignment();
                    text.generate(112, -70, "DEBUG", debug_text_sprites);
                    text.set_center_alignment();
                }
            }
            else if(bn::keypad::l_pressed() && !bn::keypad::select_held() && !bn::keypad::r_held() && !paused && trans_phase == 0 && !talk.active() &&
                    (has_flag(SF_HAS_PHONE) || mode == MODE_LOBBY || debug_mode))      // the phone is locked until Waffles gives it to you
            {
                ow_map.unload();
                ow_trees.clear();
                ow_objects.clear();
                waffle.set_visible(false);
                remote_waffle.reset();
                ow_fx.clear();
                ow_lighting.clear();
                park_npcs(npcs);
                text_sprites.clear();
                debug_text_sprites.clear();
                debug_hud.hide();
                conn_text_sprites.clear();
                conn_banner_timer = 0;
                waffle_pal.set_fade(bn::color(0, 0, 0), 0);
                music.update();
                bn::core::update();
                static const char* dbg_f_names[playable_count];
                static const char* dbg_s_names[MAP_COUNT];
                for(int i = 0; i < playable_count; ++i) { dbg_f_names[i] = playable_fighters[i]->name; }
                for(int i = 0; i < MAP_COUNT; ++i)      { dbg_s_names[i] = map_name(i); }
                static phone::DebugBattleConfig dbg_btl_cfg;
                dbg_btl_cfg.fighter_names = dbg_f_names;
                dbg_btl_cfg.fighter_count = playable_count;
                dbg_btl_cfg.stage_names = dbg_s_names;
                dbg_btl_cfg.stage_count = MAP_COUNT;
                phone_ui.open(text, debug_mode, &clock, &dbg_btl_cfg);
            }
            
            if(bn::keypad::start_pressed() && !phone_ui.active() && !battle_ui.active())
            {
                paused = !paused;

                if(paused)
                {
                    sfx(5);
                    text.generate(0, 0, "PAUSED", pause_text_sprites);
                }
                else
                {
                    pause_text_sprites.clear();
                }
            }
            if (!paused && !phone_ui.active() && !battle_ui.active())
            {
                bn::fixed dx = 0;
                bn::fixed dy = 0;
                if(bn::keypad::left_held())  { dx -= 1; }
                if(bn::keypad::right_held()) { dx += 1; }
                if(bn::keypad::up_held())    { dy -= 1; }
                if(bn::keypad::down_held())  { dy += 1; }
                // if(bn::keypad::r_pressed()) {sfx(8); sfx(4);}
                if(trans_phase != 0 || talk.active() || net_prompt != NP_NONE) { dx = 0; dy = 0; }   // the player stands still while the screen wipes and talking

                const bool moving = dx != 0 || dy != 0;
                const bool running = moving && bn::keypad::b_held();
                const bn::fixed speed = running ? 1.5 : 1;

                if(moving)
                {
                    if(dx < 0)      { dir = LEFT;  }
                    else if(dx > 0) { dir = RIGHT; }
                    else if(dy < 0) { dir = UP;    }
                    else            { dir = DOWN;  }
                    
                    bn::fixed next_x = x + dx * speed;
                    if(map_can_step(current_map, player_level, x.integer(), y.integer(), next_x.integer(), y.integer()) &&
                       !trees_block(current_map, player_level, x.integer(), y.integer(), next_x.integer(), y.integer()) &&
                       !objects_block(current_map, player_level, x.integer(), y.integer(), next_x.integer(), y.integer()) &&
                       !blocked_by_npc(npcs, x.integer(), y.integer(), next_x.integer(), y.integer(), player_level))
                    {
                        x = next_x;
                        player_level = map_resolve_level(current_map, player_level, x.integer(), y.integer() + feet);
                    }
                    bn::fixed next_y = y + dy * speed;
                    if(map_can_step(current_map, player_level, x.integer(), y.integer(), x.integer(), next_y.integer()) &&
                       !trees_block(current_map, player_level, x.integer(), y.integer(), x.integer(), next_y.integer()) &&
                       !objects_block(current_map, player_level, x.integer(), y.integer(), x.integer(), next_y.integer()) &&
                       !blocked_by_npc(npcs, x.integer(), y.integer(), x.integer(), next_y.integer(), player_level))
                    {
                        y = next_y;
                        player_level = map_resolve_level(current_map, player_level, x.integer(), y.integer() + feet);
                    }

                    if(++timer >= (running ? 5 : 8))   // lower number = faster animation
                    {
                        timer = 0;
                        step = (step + 1) % 4;
                    }
                }
                else
                {
                    step = 0;
                    timer = 0;
                }

                const int wanted = first_frame(dir, running) + walk_cycle[step];
                if(wanted != shown)    // only touch the graphics when the frame actually changes
                {
                    shown = wanted;
                    waffle.set_tiles(bn::sprite_items::waffle.tiles_item(), shown);
                }
                
                // ---- NPCs: wander or follow (they freeze while you talk) ----
                if(!talk.active())
                {
                    for(Npc& n : npcs)
                    {
                        update_npc(n, npcs, x.integer(), y.integer(), player_level);
                    }
                }

                // ---- link battle prompts & talking ----
                if(net_prompt != NP_NONE)
                {
                    if(net_prompt == NP_CONFIRM_REQ)
                    {
                        if(bn::keypad::left_pressed() && net_choice > 0)  { sfx(2); net_choice = 0; draw_net_choices("Yes", "No"); }
                        if(bn::keypad::right_pressed() && net_choice < 1) { sfx(2); net_choice = 1; draw_net_choices("Yes", "No"); }
                        if(bn::keypad::b_pressed()) { sfx(2); close_net_prompt(); }
                        else if(bn::keypad::a_pressed())
                        {
                            sfx(1);
                            if(net_choice == 0 && net_session.connected)
                            {
                                net_session.local_invite = net::INV_REQUEST;
                                net_prompt = NP_WAIT_REPLY;
                                open_net_box("LINK BATTLE", "Waiting for reply... (B:Cancel)", nullptr, nullptr);
                            }
                            else { close_net_prompt(); }
                        }
                    }
                    else if(net_prompt == NP_WAIT_REPLY)
                    {
                        if(bn::keypad::b_pressed() || !net_session.connected)
                        {
                            sfx(2);
                            net_session.local_invite = net::INV_NONE;
                            close_net_prompt();
                        }
                        else if(net_session.remote_invite == net::INV_REQUEST && net_session.my_id == 1)
                        {
                            net_session.local_invite = net::INV_ACCEPT;
                            close_net_prompt();
                            net_battle_pending = true;
                            trans_phase = 1;
                            trans_dir = dir;
                            trans_pos = transition_distance(dir);
                            make_blocks(blocks);
                        }
                        else if(net_session.remote_invite == net::INV_ACCEPT)
                        {
                            sfx(12);
                            net_session.local_invite = net::INV_BUSY;
                            close_net_prompt();
                            net_battle_pending = true;
                            trans_phase = 1;
                            trans_dir = dir;
                            trans_pos = transition_distance(dir);
                            make_blocks(blocks);
                        }
                        else if(net_session.remote_invite == net::INV_DECLINE)
                        {
                            sfx(2);
                            net_session.local_invite = net::INV_NONE;
                            net_prompt = NP_DECLINED;
                            net_prompt_timer = 60;
                            open_net_box("LINK BATTLE", "Battle request declined.", nullptr, nullptr);
                        }
                    }
                    else if(net_prompt == NP_INCOMING_REQ)
                    {
                        if(!net_session.connected || net_session.remote_invite == net::INV_NONE)
                        {
                            close_net_prompt();
                        }
                        else
                        {
                            if(bn::keypad::left_pressed() && net_choice > 0)  { sfx(2); net_choice = 0; draw_net_choices("Accept", "Decline"); }
                            if(bn::keypad::right_pressed() && net_choice < 1) { sfx(2); net_choice = 1; draw_net_choices("Accept", "Decline"); }
                            if(bn::keypad::b_pressed())
                            {
                                sfx(2);
                                net_session.local_invite = net::INV_DECLINE;
                                decline_send_timer = 35;
                                close_net_prompt();
                            }
                            else if(bn::keypad::a_pressed())
                            {
                                sfx(1);
                                if(net_choice == 0)
                                {
                                    net_session.local_invite = net::INV_ACCEPT;
                                    close_net_prompt();
                                    net_battle_pending = true;
                                    trans_phase = 1;
                                    trans_dir = dir;
                                    trans_pos = transition_distance(dir);
                                    make_blocks(blocks);
                                }
                                else
                                {
                                    net_session.local_invite = net::INV_DECLINE;
                                    decline_send_timer = 35;
                                    close_net_prompt();
                                }
                            }
                        }
                    }
                    else if(net_prompt == NP_DECLINED)
                    {
                        if(--net_prompt_timer <= 0 || bn::keypad::a_pressed() || bn::keypad::b_pressed()) { close_net_prompt(); }
                    }
                }
                else if(talk.active())
                {
                    update_conversation(talk, text);
                    if(!talk.active())
                    {
                        last_saved_hour = clock.hour();
                        if(mode != MODE_LOBBY) { save_game(current_map, x.integer(), y.integer(), player_level, clock.minutes); }
                    }
                    if(!talk.active() && talk.battle_npc >= 0)
                    {
                        battle_npc = talk.battle_npc;
                        talk.battle_npc = -1;
                        trans_phase = 1;
                        trans_dir = dir;
                        trans_pos = transition_distance(dir);
                        make_blocks(blocks);
                    }
                }
                else if(trans_phase == 0 && net_session.connected && net_session.remote_invite == net::INV_REQUEST && decline_send_timer == 0)
                {
                    sfx(12);
                    net_prompt = NP_INCOMING_REQ;
                    open_net_box("LINK BATTLE", "Other player wants to battle!", "Accept", "Decline");
                }
                else if(trans_phase == 0 && bn::keypad::a_pressed())
                {
                    sfx(1);
                    const bool near_remote = net_session.connected && net_session.has_remote_pos &&
                                             net_session.remote_map == current_map &&
                                             abs_int(x.integer() - net_session.remote_x) < 28 &&
                                             abs_int(y.integer() - net_session.remote_y) < 28;
                    Npc* target = npc_in_reach(npcs, x.integer(), y.integer(), player_level);
                    const MapObjectDef* obj_target = object_in_reach(current_map, x.integer(), y.integer(), player_level);
                    const int remote_dist = near_remote ? (abs_int(x.integer() - net_session.remote_x) + abs_int(y.integer() - net_session.remote_y)) : 9999;
                    const int npc_dist    = target ? (abs_int(x.integer() - target->x.integer()) + abs_int(y.integer() - target->y.integer())) : 9999;
                    const int obj_dist    = obj_target ? (abs_int(x.integer() - obj_target->x) + abs_int((y.integer() + feet) - obj_target->y)) : 9999;

                    if(near_remote && remote_dist <= npc_dist && remote_dist <= obj_dist)
                    {
                        net_prompt = NP_CONFIRM_REQ;
                        open_net_box("LINK BATTLE", "Request a battle?", "Yes", "No");
                    }
                    else if(target && npc_dist <= obj_dist)
                    {
                        ow_lighting.clear_rim();
                        start_conversation(talk, *target, x.integer(), y.integer(), text, map_night_affected(current_map) && current_tod() == phone::TOD_NIGHT);
                    }
                    else if(obj_target)
                    {
                        ow_lighting.clear_rim();
                        start_object_conversation(talk, *obj_target, text);
                    }
                }

                // ---- warps: did the player's feet step into one? ----
                int warp_count = 0;
                const Warp* warps = map_warps(current_map, warp_count);
                if(trans_phase == 0)
                {
                    bool in_any_warp = false;
                    const int fx = x.integer();
                    const int fy = (y + feet).integer();
                    for(int i = 0; i < warp_count; ++i)
                    {
                        const Warp& w = warps[i];
                        const int wx = w.tx * T, wy = w.ty * T, ww = w.tw * T, wh = w.th * T;
                        if(fx >= wx && fx < wx + ww && fy >= wy && fy < wy + wh)
                        {
                            in_any_warp = true;
                            if(!wait_warp_exit)
                            {
                                trans_phase = 1;
                                trans_warp = i;
                                trans_dir = dir;
                                trans_pos = transition_distance(dir);
                                make_blocks(blocks);
                            }
                            break;
                        }
                    }
                    if(!in_any_warp) { wait_warp_exit = false; }
                }

                // ---- the transition itself ----
                if(trans_phase != 0)
                {
                    trans_pos -= TRANSITION_SPEED;

                    if(trans_phase == 1 && trans_pos <= 0 && net_battle_pending)
                    {
                        trans_pos = 0;
                        net_battle_pending = false;

                        ow_map.unload();
                        ow_trees.clear();
                        ow_objects.clear();
                        waffle.set_visible(false);
                        remote_waffle.reset();
                        ow_lighting.clear();
                        ow_fx.clear();
                        park_npcs(npcs);
                        text_sprites.clear();
                        debug_text_sprites.clear();
                        debug_hud.hide();
                        conn_text_sprites.clear();
                        conn_banner_timer = 0;
                        music.update();
                        bn::core::update(); // free VRAM before creating Character Select BGs

                        int p1_pick = 0;
                        int p2_pick = 0;
                        const bool cs_ok = char_select_screen(text, music, net_session, current_map, blocks, trans_dir, p1_pick, p2_pick);
                        music.update();
                        bn::core::update(); // free Character Select BGs from VRAM

                        bool synced = false;
                        int btl_map = current_map;
                        unsigned btl_seed = unsigned(random_int(500) + 1);

                        if(cs_ok)
                        {
                            net_session.reset_battle_sync();
                            net_session.local_invite = net::INV_BUSY;

                            if(net_session.my_id == 0)
                            {
                                const int pkt = (net::PKT_BTL_SEED << 12) | ((btl_seed & 0x1FF) << 3) | (btl_map & 7);
                                for(int w = 0; w < 90; ++w)
                                {
                                    bn::link::send(pkt);
                                    net_session.poll();
                                    if(net_session.peer_ready) { synced = true; break; }
                                    music.update();
                                    bn::core::update();
                                }
                            }
                            else
                            {
                                for(int w = 0; w < 90; ++w)
                                {
                                    net_session.poll();
                                    if(net_session.got_seed)
                                    {
                                        btl_map = net_session.synced_map;
                                        btl_seed = net_session.synced_seed;
                                        bn::link::send((net::PKT_BTL_READY << 12) | 1);
                                        synced = true;
                                        break;
                                    }
                                    music.update();
                                    bn::core::update();
                                }
                            }
                        }

                        if(synced)
                        {
                            active_btl_map = btl_map;
                            play_battle_music(music, btl_map);
                            battle_ui.set_options(phone_ui.settings().battle_3d, phone_ui.settings().battle_tint, map_night_affected(btl_map) ? current_tod() : 0);
                            prep_battle(false);
                            battle_ui.start(*playable_fighters[p1_pick], *playable_fighters[p2_pick], map_stage(btl_map),
                                            blocks, text, btl_seed, nullptr, battle::Buff(), nullptr, false,
                                            &net_session, net_session.my_id, &waffle_fighter);
                            trans_phase = 0;
                        }
                        else
                        {
                            ow_fx.setup(current_map);
                            ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map));
                            ow_map.load(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                            ow_trees.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                            ow_objects.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                            waffle.set_visible(true);
                            spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);
                            text.set_center_alignment();
                            text.generate(-65, 70, map_name(current_map), text_sprites);
                            if(debug_mode)
                            {
                                text.set_right_alignment();
                                text.generate(112, -70, "DEBUG", debug_text_sprites);
                                text.set_center_alignment();
                            }
                            net_session.local_invite = net::INV_NONE;
                            trans_phase = 2;
                        }
                    }
                    else if(trans_phase == 1 && trans_pos <= 0 && battle_npc >= 0)
                    {
                        trans_pos = 0;                                // the screen is fully covered: this wipe was for a battle
                        const NpcDef& foe = npc_defs[battle_npc];

                        const int companion = pick_companion(npcs, battle_npc);        // a follower tags along (before park_npcs empties the list)
                        const battle::FighterDef* partner = nullptr;                    // can fight: joins your side
                        battle::Buff buff;                                              // can't fight: gives a bonus from its traits...
                        const bn::sprite_item* bystander = nullptr;                     // ...and wanders around the stage while you fight
                        if(companion >= 0)
                        {
                            const NpcDef& friend_def = npc_defs[companion];
                            if(friend_def.fight) { partner = friend_def.fight; }
                            else                 { buff = buff_from_traits(friend_def.traits); bystander = friend_def.sprite_item; }
                        }

                        ow_map.unload();
                        ow_trees.clear();
                        ow_objects.clear();
                        waffle.set_visible(false);
                        ow_fx.clear();ow_lighting.clear();
                        
                        park_npcs(npcs);                              // free the NPC sprites too: the battle needs their video memory
                        text_sprites.clear();
                        debug_text_sprites.clear();
                        debug_hud.hide();
                        active_btl_map = current_map;
                        play_battle_music(music, current_map);
                        remote_waffle.reset();
                        conn_text_sprites.clear();
                        conn_banner_timer = 0;
                        int cpu_skill = foe.fight->stats.ai_skill;
                        if(debug_mode)
                        {
                            bn::vector<bn::sprite_ptr, 48> dbg_lvl_text;
                            auto redraw_cpu_prompt = [&]()
                            {
                                dbg_lvl_text.clear();
                                text.set_center_alignment();
                                bn::string<32> hdr("CPU LEVEL FOR ");
                                hdr.append(foe.fight->name);
                                char nbuf[8];
                                int v = cpu_skill, t = 0, p = 0;
                                char tmp[8];
                                if(v == 0) { tmp[t++] = '0'; }
                                while(v > 0) { tmp[t++] = char('0' + v % 10); v /= 10; }
                                while(t > 0) { nbuf[p++] = tmp[--t]; }
                                nbuf[p] = 0;
                                bn::string<20> val("<  ");
                                val.append(nbuf);
                                val.append("  >");
                                text.generate(0, -34, "DEBUG MODE", dbg_lvl_text);
                                text.generate(0, -12, hdr, dbg_lvl_text);
                                text.generate(0, 12, val, dbg_lvl_text);
                                text.generate(0, 40, "L/R:+-10  U/D:+-1  A:GO", dbg_lvl_text);
                                for(bn::sprite_ptr& sp : dbg_lvl_text) { sp.set_bg_priority(0); sp.set_z_order(-32005); }
                            };
                            redraw_cpu_prompt();
                            while(!bn::keypad::a_pressed() && !bn::keypad::start_pressed())
                            {
                                int delta = 0;
                                if(bn::keypad::left_pressed())  { delta -= 10; }
                                if(bn::keypad::right_pressed()) { delta += 10; }
                                if(bn::keypad::down_pressed())  { delta -= 1; }
                                if(bn::keypad::up_pressed())    { delta += 1; }
                                if(delta != 0)
                                {
                                    sfx(2);
                                    cpu_skill += delta;
                                    if(cpu_skill < 0) { cpu_skill = 0; }
                                    if(cpu_skill > 100) { cpu_skill = 100; }
                                    redraw_cpu_prompt();
                                }
                                music.update();
                                bn::core::update();
                            }
                            sfx(1);
                            dbg_lvl_text.clear();
                        }
                        battle_ui.set_options(phone_ui.settings().battle_3d, phone_ui.settings().battle_tint, map_night_affected(current_map) ? current_tod() : 0);
                        prep_battle(mode != MODE_LOBBY);
                        battle_ui.start(waffle_fighter, *foe.fight, map_stage(current_map), blocks, text, unsigned(random_int(60000) + 1), partner, buff, bystander, debug_mode, nullptr, -1, &waffle_fighter);
                        if(debug_mode) { battle_ui.set_cpu_skill(cpu_skill); }
                        battle_npc = -1;
                        trans_phase = 0;                              // the battle owns the black blocks now
                    }
                    else if(trans_phase == 1 && trans_pos <= 0)
                    {
                        trans_pos = 0;                                // the screen is fully covered: swap the maps now
                        const Warp& w = warps[trans_warp];
                        current_map = w.dest_map;
                        x = w.dest_x;
                        y = w.dest_y;
                        player_level = map_default_level(current_map, x.integer(), y.integer() + feet);
                        last_saved_hour = clock.hour();
                        if(mode != MODE_LOBBY) { save_game(current_map, x.integer(), y.integer(), player_level, clock.minutes); }

                        ow_map.unload();
                        ow_trees.clear();
                        ow_objects.clear();
                        music.update();
                        bn::core::update();

                        wait_warp_exit = true;
                        ow_fx.setup(current_map);
                        ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map));
                        ow_map.load(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                        ow_trees.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                        ow_objects.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                        end_conversation(talk);
                        spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);
                        play_overworld_music(music, current_map, current_tod());

                        text_sprites.clear();                         // update the name in the corner
                        text.generate(-65,70, map_name(current_map), text_sprites);

                        trans_phase = 2;                              // now slide the block away
                    }
                    else if(trans_phase == 2 && trans_pos <= -transition_distance(trans_dir))
                    {
                        blocks.clear();                               // the block has left the screen
                        trans_phase = 0;
                    }

                    if(trans_phase != 0)
                    {
                        move_blocks(blocks, trans_dir, trans_pos);
                    }
                }

                if(!battle_ui.active() && !paused && !phone_ui.active() && !talk.active() && trans_phase == 0 && net_prompt == NP_NONE)
                {
                    roam_tick();                              // NPCs walking in and out of their houses
                    if(story_poll()) { continue; }            // a story trigger started a cutscene
                }

                if(!battle_ui.active())       // (the overworld is gone on the frame a battle starts)
                {
                    const bool ow_frozen_now = paused || phone_ui.active() || talk.active() || trans_phase != 0;
                    render_ow(x, y, ow_frozen_now, moving, running);
                }
            }

            // if(!music.active())   // this chunk finished, so start the next one
            // {
            //     chunk = (chunk + 1) % music_chunks;
            //     music = gameMusic_chunk(chunk).play();
            // }
            if(!battle_ui.active())
            {
                if(decline_send_timer > 0 && --decline_send_timer == 0 && net_session.local_invite == net::INV_DECLINE)
                {
                    net_session.local_invite = net::INV_NONE;
                }
                const bool busy_ow = paused || phone_ui.active() || talk.active() || trans_phase != 0;
                if(busy_ow && net_session.local_invite == net::INV_NONE) { net_session.local_invite = net::INV_BUSY; }
                else if(!busy_ow && net_session.local_invite == net::INV_BUSY) { net_session.local_invite = net::INV_NONE; }

                const bool ow_moving = !busy_ow && net_prompt == NP_NONE &&
                                       (bn::keypad::left_held() || bn::keypad::right_held() || bn::keypad::up_held() || bn::keypad::down_held());
                const bool ow_running = ow_moving && bn::keypad::b_held();
                net_session.update_overworld(x.integer(), y.integer(), current_map, dir, ow_running, ow_moving);

                if(net_session.just_connected)
                {
                    if(!remote_pal && bn::sprite_palettes::available_colors_count() >= 64)
                    {
                        remote_pal = bn::sprite_palette_ptr::create_new(bn::sprite_items::waffle.palette_item());
                        remote_pal->set_fade(bn::color(6, 18, 31), 0.35);
                        if(remote_waffle) { remote_waffle->set_palette(*remote_pal); }
                    }
                    sfx(12);
                    conn_text_sprites.clear();
                    text.set_left_alignment();
                    text.generate(-112, -70, net_session.my_id == 0 ? "CONNECTED P1" : "CONNECTED P2", conn_text_sprites);
                    text.set_center_alignment();
                    conn_banner_timer = 180;
                }
                if(conn_banner_timer > 0 && --conn_banner_timer == 0) { conn_text_sprites.clear(); }
            }
            if(!battle_ui.active() && !phone_ui.active())
            {
                if(!paused)
                {
                    clock.update();
                    if(trans_phase == 0 && clock.hour() != last_saved_hour)
                    {
                        last_saved_hour = clock.hour();
                        if(mode != MODE_LOBBY) { save_game(current_map, x.integer(), y.integer(), player_level, clock.minutes); }
                    }
                }
                const int icx = ow_fx.cam_x.integer();
                const int icy = ow_fx.cam_y.integer();
                const int p_prio = map_bg_priority(current_map, x.integer(), y.integer() + feet, player_level);
                const int p_z = -(y.integer() + feet);
                const int tod = current_tod();
                play_overworld_music(music, current_map, tod);
                const bool rim_on = phone_ui.settings().rim_lighting && !talk.active();
                ow_fx.set_night(map_night_affected(current_map) && tod == phone::TOD_NIGHT);
                ow_lighting.update(current_map, tod, rim_on, ow_anim_tick, icx, icy,
                                   x.integer(), y.integer(), player_level, shown, p_prio, p_z,
                                   waffle_pal, npcs, ow_trees, ow_objects);
            }
            else if(phone_ui.active() && !paused)
            {
                clock.update();
            }
            debug_hud.update(text, debug_mode && !phone_ui.active() && !talk.active());
            music.update();
            bn::core::update();
        }
        music.stop();
    }
}

#endif
