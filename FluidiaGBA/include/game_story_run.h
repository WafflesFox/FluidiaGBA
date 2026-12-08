// ================================================================================================
// THE CUTSCENE RUNNER, STORY TRIGGERS AND ROAMING NPCs.
// NOT a normal header: game_play.h #includes it INSIDE game_screen(), before the main loop, because it
// uses the screen's local variables. You should not need to edit this to write story: see game_story.h.
// ================================================================================================

        struct TempActor
        {
            bn::optional<bn::sprite_ptr> spr;
            int kind = 0;
            bn::fixed x = 0, y = 0;
            int dir = DOWN;
            int shake = 0;
        };
        TempActor cs_temps[MAX_TEMP_ACTORS];
        bool cs_scripted[npc_count] = {};       // NPCs a cutscene is moving: their own AI is off
        int cs_cam_actor = A_PLAYER;
        bool cs_cam_free = false;
        bn::fixed cs_cam_x = 0, cs_cam_y = 0;
        bool cs_active = false;
        bool cs_dialog_open = false;
        bool cs_blacked = false;                // the screen is plain black (world hidden): dialogue shows over it
        int cs_walk_t = 0;
        CsCtx cs_ctx;
        bn::vector<bn::sprite_ptr, 12> cs_blocks;
        bn::vector<bn::sprite_ptr, 4> cs_box;
        bn::vector<bn::sprite_ptr, 120> cs_lines;
        bn::vector<bn::sprite_ptr, 40> cs_card_text;
        bn::sprite_text_generator cs_text(common::variable_8x8_sprite_font);
        cs_text.set_bg_priority(0);
        cs_text.set_z_order(-12);                // same layering as the normal dialogue box (box -10, text -12)

        auto cs_find_npc = [&](int id) -> Npc*
        {
            for(Npc& n : npcs) { if(n.id == id) { return &n; } }
            return nullptr;
        };
        auto cs_get = [&](int a, bn::fixed& ax, bn::fixed& ay) -> bool
        {
            if(a == A_PLAYER) { ax = x; ay = y; return true; }
            if(a >= A_TEMP_BASE)
            {
                const TempActor& t = cs_temps[a - A_TEMP_BASE];
                if(!t.spr) { return false; }
                ax = t.x; ay = t.y; return true;
            }
            Npc* n = cs_find_npc(a);
            if(!n) { return false; }
            ax = n->x; ay = n->y; return true;
        };
        auto cs_set = [&](int a, bn::fixed ax, bn::fixed ay)
        {
            if(a == A_PLAYER) { x = ax; y = ay; }
            else if(a >= A_TEMP_BASE) { cs_temps[a - A_TEMP_BASE].x = ax; cs_temps[a - A_TEMP_BASE].y = ay; }
            else if(Npc* n = cs_find_npc(a)) { n->x = ax; n->y = ay; }
        };
        auto cs_set_frame = [&](int a, int d, bool moving, bool run)
        {
            const int f = first_frame(d, moving && run) + (moving ? walk_cycle[(cs_walk_t / (run ? 5 : 8)) % 4] : 0);
            if(a == A_PLAYER)
            {
                dir = d;
                if(f != shown) { shown = f; waffle.set_tiles(bn::sprite_items::waffle.tiles_item(), f); }
            }
            else if(a >= A_TEMP_BASE)
            {
                TempActor& t = cs_temps[a - A_TEMP_BASE];
                t.dir = d;
                if(t.spr && t.kind == TMP_KEVIN) { t.spr->set_tiles(bn::sprite_items::kevin.tiles_item(), f); }
            }
            else if(Npc* n = cs_find_npc(a))
            {
                n->dir = d;
                if(f != n->shown) { n->shown = f; if(n->sprite) { n->sprite->set_tiles(n->def->sprite_item->tiles_item(), f); } }
            }
        };

        // one frame of the world during a cutscene
        auto cs_tick = [&](bool moving, bool run)
        {
            ++cs_walk_t;
            if(cs_blacked) { music.update(); bn::core::update(); return; }
            bn::fixed fx = x, fy = y;
            if(cs_cam_free) { fx = cs_cam_x; fy = cs_cam_y; }
            else if(cs_cam_actor != A_PLAYER) { cs_get(cs_cam_actor, fx, fy); }
            if(!cs_dialog_open)
            {
                for(Npc& n : npcs) { if(!cs_scripted[n.id]) { update_npc(n, npcs, x.integer(), y.integer(), player_level); } }
            }
            render_ow(fx, fy, false, moving, run);
            const int icx = ow_fx.cam_x.integer();
            const int icy = ow_fx.cam_y.integer();
            for(TempActor& t : cs_temps)
            {
                if(!t.spr) { continue; }
                bn::fixed ox = 0;
                if(t.kind == TMP_BUSH)
                {
                    int f = 0;
                    if(t.shake > 0) { --t.shake; f = 1 + ((cs_walk_t / 3) & 1); ox = (cs_walk_t & 2) ? 1 : -1; }
                    t.spr->set_tiles(bn::sprite_items::fl_bush.tiles_item(), f);
                }
                t.spr->set_position(t.x - icx + ox, t.y - icy + (t.kind == TMP_BUSH ? 4 : 0));
                t.spr->set_bg_priority(1);
                t.spr->set_z_order(-(t.y.integer() + feet));
            }
            music.update();
            bn::core::update();
        };

        // hide the overworld to run a full-screen thing (the keyboard, a battle)...
        auto cs_free_ow = [&]()
        {
            cs_lines.clear(); cs_box.clear();
            ow_map.unload(); ow_trees.clear(); ow_objects.clear();
            waffle.set_visible(false);
            remote_waffle.reset();
            ow_fx.clear(); ow_lighting.clear();
            park_npcs(npcs);
            text_sprites.clear();
            for(TempActor& t : cs_temps) { if(t.spr) { t.spr->set_visible(false); } }
            bn::core::update();
        };
        // ...and bring it back
        auto cs_restore_ow = [&]()
        {
            ow_fx.setup(current_map);
            ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map));
            ow_map.load(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
            ow_trees.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
            ow_objects.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
            waffle.set_visible(true);
            spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);
            for(TempActor& t : cs_temps) { if(t.spr) { t.spr->set_visible(true); } }
        };

        // black blocks over the screen: close = true slides them in, false slides them away
        auto cs_cover = [&](bool close)
        {
            if(close)
            {
                if(cs_blacked) { return; }
                if(cs_blocks.empty()) { make_blocks(cs_blocks); }
                for(int p = 248; p > 0; p -= 12) { move_blocks(cs_blocks, RIGHT, p); cs_tick(false, false); }
                move_blocks(cs_blocks, RIGHT, 0);
                // swap the blocks for a plain black screen with the world hidden, so dialogue can be drawn over it
                cs_free_ow();
                bn::bg_palettes::set_transparent_color(bn::color(0, 0, 0));
                cs_blocks.clear();
                cs_blacked = true;
            }
            else if(cs_blacked)
            {
                cs_restore_ow();
                make_blocks(cs_blocks);
                move_blocks(cs_blocks, RIGHT, 0);
                bn::bg_palettes::set_transparent_color(bn::color(10, 20, 31));
                cs_blacked = false;
                bn::core::update();
                for(int p = 0; p > -248; p -= 12) { move_blocks(cs_blocks, RIGHT, p); cs_tick(false, false); }
                cs_blocks.clear();
            }
            else if(!cs_blocks.empty())
            {
                for(int p = 0; p > -248; p -= 12) { move_blocks(cs_blocks, RIGHT, p); cs_tick(false, false); }
                cs_blocks.clear();
            }
        };

        auto cs_expand = [&](const char* src, bn::string<400>& out)
        {
            for(int i = 0; src[i]; ++i)
            {
                if(src[i] == '{' && src[i + 1] == 'n' && src[i + 2] == '}') { out.append(g_profile.name); i += 2; }
                else { out.push_back(src[i]); }
            }
        };
        // the same box as the overworld conversations: box at the bottom, speaker + 3 lines, portrait on the left,
        // letters typed out one by one (A or B shows the whole page at once)
        auto cs_open_box = [&]()
        {
            cs_box.clear();
            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr b = bn::sprite_items::black_block.create_sprite(bn::fixed(-96 + i * 64), 64);
                b.set_bg_priority(0);
                b.set_z_order(-10);
                cs_box.push_back(b);
            }
        };
        auto cs_speaker = [&](const char* who, bn::string<24>& name)
        {
            if(!who || !who[0]) { return; }
            if(who[0] == '@') { name.append(g_profile.name); name.append(who + 7); }     // "@player:" -> "Elliot:"
            else { name.append(who); }
        };
        auto cs_str_eq = [](const char* a, const char* b) -> bool
        {
            int i = 0;
            while(a[i] && b[i] && a[i] == b[i]) { ++i; }
            return a[i] == 0 && b[i] == 0;
        };

        bn::optional<bn::sprite_ptr> cs_portrait;
        bn::optional<bn::sprite_palette_ptr> cs_portrait_pal;
        // who gets a portrait: the player (with their own colors), the NPCs (npc_defs names), Kevin (grey). "", "???", "Bush:" get none.
        auto cs_show_portrait = [&](const char* who, int emotion)
        {
            int kind = 0;                                   // 0 none, 1 player, 2 NPC, 3 Kevin
            if(who && who[0] == '@') { kind = 1; }
            else if(who && who[0])
            {
                if(cs_str_eq(who, "Kevin:")) { kind = 3; }
                for(int i = 0; i < npc_count && kind == 0; ++i) { if(cs_str_eq(who, npc_defs[i].name)) { kind = 2; } }
            }
            if(kind == 0) { cs_portrait.reset(); cs_portrait_pal.reset(); return; }
            const bn::sprite_item& item = bn::sprite_items::ow_portraits;
            const int emo = (emotion >= 0 && emotion < item.tiles_item().graphics_count()) ? emotion : 0;
            if(!cs_portrait)
            {
                cs_portrait = item.create_sprite(-84, 0, emo);
                cs_portrait->set_bg_priority(0);
                cs_portrait->set_z_order(-11);
            }
            else { cs_portrait->set_tiles(item.tiles_item(), emo); }
            cs_portrait_pal.reset();
            if(kind == 1 || kind == 3)
            {
                Profile kp = g_profile;
                if(kind == 3) { kp.fur1 = rgb555(15, 16, 19); kp.fur2 = rgb555(26, 27, 29); kp.fur3 = rgb555(6, 5, 7); kp.eyes = rgb555(29, 22, 5); }
                cs_portrait_pal = bn::sprite_palette_ptr::create_new(item.palette_item());
                recolor_portrait_palette(*cs_portrait_pal, kp);
                cs_portrait->set_palette(*cs_portrait_pal);
            }
            else
            {
                cs_portrait->set_palette(item.palette_item());        // (shared, original colors)
            }
        };

        auto cs_say_box = [&](const char* who, const char* txt, int emotion)
        {
            BN_DATA_EWRAM static bn::string<400> body;
            BN_DATA_EWRAM static ChatLine lines[CHAT_MAX_LINES];
            body.clear();
            cs_expand(txt, body);
            bn::string<24> name;
            cs_speaker(who, name);
            const int n = wrap_chat(body.c_str(), lines, CHAT_MAX_LINES);
            const int pages = (n + CHAT_LINES_PER_PAGE - 1) / CHAT_LINES_PER_PAGE;
            if(pages < 1) { return; }
            cs_dialog_open = true;
            cs_open_box();
            cs_show_portrait(who, emotion);
            cs_text.set_left_alignment();
            // for(int p = 0; p < pages; ++p)
            // {
            //     int page_chars = 0;
            //     for(int l = 0; l < CHAT_LINES_PER_PAGE; ++l) { const int k = p * CHAT_LINES_PER_PAGE + l; if(k < n) { page_chars += lines[k].len; } }
            //     int reveal = 0, tick = 0;
            //     bool drawn_done = false;
            //     while(true)
            //     {
            //         if(reveal < page_chars)
            //         {
            //             if(bn::keypad::a_pressed() || bn::keypad::b_pressed()) { reveal = page_chars; }
            //             else
            //             {
            //                 ++reveal;
            //                 if(++tick % 3 == 0) { bn::sound_items::pick.play(bn::fixed(0.25)); }
            //             }
            //         }
            //         if(reveal < page_chars || !drawn_done)
            //         {
            //             drawn_done = reveal >= page_chars;
            //             cs_lines.clear();
            //             cs_text.set_left_alignment();
            //             if(!name.empty()) { cs_text.generate(-112, 39, name, cs_lines); }
            //             int rem = reveal;
            //             for(int l = 0; l < CHAT_LINES_PER_PAGE && rem > 0; ++l)
            //             {
            //                 const int k = p * CHAT_LINES_PER_PAGE + l;
            //                 if(k >= n) { break; }
            //                 const int c = rem < lines[k].len ? rem : lines[k].len;
            //                 rem -= c;
            //                 if(c > 0) { cs_text.generate(-112, 49 + l * 10, bn::string_view(lines[k].text, c), cs_lines); }
            //             }
            //             if(drawn_done)
            //             {
            //                 cs_text.set_right_alignment();
            //                 cs_text.generate(114, 72, "v", cs_lines);
            //                 cs_text.set_left_alignment();
            //             }
            //             cs_tick(false, false);
            //             continue;
            //         }
            //         cs_tick(false, false);
            //         if(bn::keypad::a_pressed() || bn::keypad::b_pressed()) { sfx(1); break; }
            //     }
            // }
            for(int p = 0; p < pages; ++p)
            {
                int page_chars = 0;
                int first_line = p * CHAT_LINES_PER_PAGE;

                for(int l = 0; l < CHAT_LINES_PER_PAGE; ++l)
                {
                    int k = first_line + l;
                    if(k < n)
                    {
                        page_chars += lines[k].len;
                    }
                }

                int reveal_chars = 0;
                int type_tick = 0;

                auto draw_page = [&]()
                {
                    cs_lines.clear();
                    cs_text.set_left_alignment();

                    if(!name.empty())
                    {
                        cs_text.generate(-108, 31, name, cs_lines);
                    }

                    int remaining = reveal_chars;

                    for(int l = 0; l < CHAT_LINES_PER_PAGE && remaining > 0; ++l)
                    {
                        int k = first_line + l;
                        if(k >= n)
                        {
                            break;
                        }

                        char buf[CHAT_MAX_CHARS + 2];
                        int chars = 0;

                        while(lines[k].text[chars] != 0 &&
                            chars < remaining &&
                            chars <= CHAT_MAX_CHARS)
                        {
                            buf[chars] = lines[k].text[chars];
                            ++chars;
                        }

                        buf[chars] = 0;
                        remaining -= chars;

                        if(chars > 0)
                        {
                            cs_text.generate(
                                -108,
                                43 + l * 12,
                                buf,
                                cs_lines);
                        }
                    }

                    if(p + 1 < pages && reveal_chars >= page_chars)
                    {
                        cs_text.generate(106, 70, "v", cs_lines);
                    }
                };

                draw_page();

                // Reveal the text one character at a time.
                while(reveal_chars < page_chars)
                {
                    cs_tick(false, false);

                    if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
                    {
                        reveal_chars = page_chars;
                        draw_page();
                        sfx(1);
                        break;
                    }

                    ++reveal_chars;
                    ++type_tick;

                    if(type_tick % 3 == 0)
                    {
                        bn::sound_items::pick.play(bn::fixed(0.25));
                    }

                    draw_page();
                }

                // Wait for A/B after the text is fully visible.
                while(true)
                {
                    cs_tick(false, false);

                    if(bn::keypad::a_pressed() || bn::keypad::b_pressed())
                    {
                        sfx(1);
                        break;
                    }
                }
            }
            cs_lines.clear();
            cs_box.clear();
            cs_portrait.reset();
            cs_portrait_pal.reset();
            cs_dialog_open = false;
        };

        auto cs_choice = [&](const char* a, const char* b) -> bool
        {
            cs_dialog_open = true;
            cs_open_box();
            int sel = 0;
            bool dirty = true;
            while(true)
            {
                if(dirty)
                {
                    dirty = false;
                    cs_lines.clear();
                    cs_text.set_left_alignment();
                    bn::string<40> l0(sel == 0 ? "> " : "  "); l0.append(a);
                    bn::string<40> l1(sel == 1 ? "> " : "  "); l1.append(b);
                    cs_text.generate(-108, 44, l0, cs_lines);
                    cs_text.generate(-108, 58, l1, cs_lines);
                }
                if(bn::keypad::up_pressed() || bn::keypad::down_pressed()) { sel = 1 - sel; dirty = true; sfx(2); }
                cs_tick(false, false);
                if(bn::keypad::a_pressed()) { sfx(1); break; }
            }
            cs_lines.clear();
            cs_box.clear();
            cs_dialog_open = false;
            return sel == 0;
        };

        // the PLAYER walks freely (same movement as the overworld) until close to tile (tx, ty)
        auto cs_free_walk_run = [&](int tx, int ty, int radius)
        {
            const int gx = tx * T + 8, gy = ty * T;
            while(true)
            {
                int dx = 0, dy = 0;
                if(bn::keypad::left_held())  { dx = -1; }
                else if(bn::keypad::right_held()) { dx = 1; }
                if(bn::keypad::up_held())    { dy = -1; }
                else if(bn::keypad::down_held())  { dy = 1; }
                const bool moving = dx != 0 || dy != 0;
                const bool run = moving && bn::keypad::b_held();
                const bn::fixed speed = run ? 1.5 : 1;
                if(moving)
                {
                    if(dx < 0) { dir = LEFT; } else if(dx > 0) { dir = RIGHT; } else if(dy < 0) { dir = UP; } else { dir = DOWN; }
                    bn::fixed nx = x + dx * speed;
                    if(map_can_step(current_map, player_level, x.integer(), y.integer(), nx.integer(), y.integer()) &&
                       !trees_block(current_map, player_level, x.integer(), y.integer(), nx.integer(), y.integer()) &&
                       !objects_block(current_map, player_level, x.integer(), y.integer(), nx.integer(), y.integer()) &&
                       !blocked_by_npc(npcs, x.integer(), y.integer(), nx.integer(), y.integer(), player_level))
                    { x = nx; }
                    bn::fixed ny = y + dy * speed;
                    if(map_can_step(current_map, player_level, x.integer(), y.integer(), x.integer(), ny.integer()) &&
                       !trees_block(current_map, player_level, x.integer(), y.integer(), x.integer(), ny.integer()) &&
                       !objects_block(current_map, player_level, x.integer(), y.integer(), x.integer(), ny.integer()) &&
                       !blocked_by_npc(npcs, x.integer(), y.integer(), x.integer(), ny.integer(), player_level))
                    { y = ny; }
                    if(++timer >= (run ? 5 : 8)) { timer = 0; step = (step + 1) % 4; }
                }
                else { step = 0; timer = 0; }
                const int wanted = first_frame(dir, run) + walk_cycle[step];
                if(wanted != shown) { shown = wanted; waffle.set_tiles(bn::sprite_items::waffle.tiles_item(), shown); }
                cs_tick(moving, run);
                const int ddx = x.integer() - gx, ddy = y.integer() - gy;
                if((ddx < 0 ? -ddx : ddx) < radius && (ddy < 0 ? -ddy : ddy) < radius) { break; }
            }
            step = 0; timer = 0;
            cs_set_frame(A_PLAYER, dir, false, false);
        };

        auto cs_walk_to = [&](int a1, int tx1, int ty1, int a2, int tx2, int ty2, bool run)
        {
            const int act[2] = { a1, a2 };
            const bn::fixed gx[2] = { bn::fixed(tx1 * T + 8), bn::fixed(tx2 * T + 8) };
            const bn::fixed gy[2] = { bn::fixed(ty1 * T), bn::fixed(ty2 * T) };
            bool done[2] = { false, a2 == -2 };
            for(int k = 0; k < 2; ++k) { if(act[k] >= 0 && act[k] < npc_count) { cs_scripted[act[k]] = true; } }
            const bn::fixed sp = run ? bn::fixed(1.5) : bn::fixed(1);
            while(!(done[0] && done[1]))
            {
                bool player_moving = false;
                for(int k = 0; k < 2; ++k)
                {
                    if(done[k]) { continue; }
                    bn::fixed ax, ay;
                    if(!cs_get(act[k], ax, ay)) { done[k] = true; continue; }
                    const bn::fixed dx = gx[k] - ax, dy = gy[k] - ay;
                    const bn::fixed adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
                    if(adx <= sp && ady <= sp)
                    {
                        cs_set(act[k], gx[k], gy[k]);
                        cs_set_frame(act[k], (adx > ady) ? (dx < 0 ? LEFT : RIGHT) : (dy < 0 ? UP : DOWN), false, false);
                        done[k] = true;
                        continue;
                    }
                    const bn::fixed mx = adx <= sp ? dx : (dx < 0 ? -sp : sp);
                    const bn::fixed my = ady <= sp ? dy : (dy < 0 ? -sp : sp);
                    cs_set(act[k], ax + mx, ay + my);
                    cs_set_frame(act[k], (adx > ady) ? (dx < 0 ? LEFT : RIGHT) : (dy < 0 ? UP : DOWN), true, run);
                    if(act[k] == A_PLAYER) { player_moving = true; }
                }
                cs_tick(player_moving, run);
            }
        };

        // ---------------------------------------------------------------- a scripted fight
        auto cs_battle_sfx = [&]()
        {
            const unsigned ev = battle_ui.events;
            if(ev & battle::EV_SHOT) { sfx(7); }
            if(ev & battle::EV_HIT)  { sfx(4); }
            if(ev & battle::EV_KO)   { sfx(6); sfx(11); }
            if(ev & battle::EV_BLOCKED) { sfx(8); }
            if(ev & battle::EV_FIGHT) { sfx(9); }
            if(ev & battle::EV_SWING) { sfx(7); }
            if(ev & battle::EV_ABSORB) { sfx(15); }
            if(ev & battle::EV_BOOM) { sfx(13); }
            if(ev & battle::EV_FINAL_SMASH) { sfx(18); }
            if(ev & battle::EV_SMASH) { sfx(5); }
            if(ev & battle::EV_GRAB) { sfx(16); }
            if(ev & battle::EV_CHARGED) { sfx(20); }
            if(ev & battle::EV_FS_HIT) { sfx(6); }
        };

        auto cs_run_battle = [&](int id) -> int
        {
            const StoryBattle& sb = story_battles[id];
            const bool was_black = cs_blacked;
            if(was_black) { make_blocks(cs_blocks); move_blocks(cs_blocks, RIGHT, 0); }     // the battle needs the blocks
            else
            {
                if(cs_blocks.empty()) { make_blocks(cs_blocks); }
                for(int p = 248; p > 0; p -= 12) { move_blocks(cs_blocks, RIGHT, p); cs_tick(false, false); }
                move_blocks(cs_blocks, RIGHT, 0);
                cs_free_ow();
            }
            int result = 0;
            while(true)
            {
                play_battle_music(music, sb.stage_map);
                battle_ui.set_options(phone_ui.settings().battle_3d, phone_ui.settings().battle_tint, 0);
                battle::g_player_recolor = battle_player_recolor;
                battle::g_player_name = g_profile.name;
                battle_ui.set_script(sb.script);
                battle_ui.set_fs_locked(!has_flag(SF_FINAL_SMASH_OPEN));
                battle_ui.start(waffle_fighter, *sb.foe, map_stage(sb.stage_map), cs_blocks, text, unsigned(random_int(60000) + 1),
                                sb.partner, battle::Buff(), sb.bystander, false, nullptr, -1, &waffle_fighter);
                while(battle_ui.active())
                {
                    battle_ui.update(text);
                    if(battle_ui.active() && battle_ui.in_result()) { music.stop(); }
                    else if(battle_ui.active() && map_def(sb.stage_map).btl_music == nullptr)
                    {
                        const int mood = battle_ui.music_mood();
                        if(mood == 1)      { music.switch_xm_smooth(bn::music_items::battle_winning, BATTLE_WINNING_ORDERS); }
                        else if(mood == 2) { music.switch_xm_smooth(bn::music_items::battle_losing,  BATTLE_LOSING_ORDERS);  }
                        else               { music.switch_xm_smooth(bn::music_items::battle_normal,  BATTLE_NORMAL_ORDERS);  }
                    }
                    cs_battle_sfx();
                    music.update();
                    bn::core::update();
                }
                result = battle_ui.result();
                battle_ui.release_blocks(cs_blocks);           // the blocks cover the screen again
                move_blocks(cs_blocks, RIGHT, 0);
                if(result < 0 && sb.retry_on_loss)
                {
                    music.stop();
                    bn::vector<bn::sprite_ptr, 40> go;
                    cs_text.set_center_alignment();
                    cs_text.generate(0, -10, "GAME OVER", go);
                    enlarge(go, -10, 2);
                    cs_text.generate(0, 24, "Press A to try again", go);
                    while(!bn::keypad::a_pressed()) { music.update(); bn::core::update(); }
                    sfx(1);
                    continue;
                }
                break;
            }
            battle_ui.set_script(nullptr);
            battle::g_player_recolor = nullptr;
            music.stop();
            bn::sound::stop_all();
            play_overworld_music(music, current_map, current_tod());
            if(was_black)
            {
                bn::bg_palettes::set_transparent_color(bn::color(0, 0, 0));
                cs_blocks.clear();
            }
            else
            {
                cs_restore_ow();
                cs_tick(false, false);
                cs_cover(false);
            }
            return result;
        };

        // ---------------------------------------------------------------- the interpreter
        auto run_cutscene = [&](int cutscene_id, bool start_covered)
        {
            const CutsceneDef& cd = cutscenes[cutscene_id];
            const bool was_active = cs_active;
            cs_active = true;
            cs_cam_actor = A_PLAYER;
            cs_cam_free = false;
            text_sprites.clear();
            if(start_covered && !cs_blacked)
            {
                cs_free_ow();
                bn::bg_palettes::set_transparent_color(bn::color(0, 0, 0));
                cs_blacked = true;
            }
            auto find_label = [&](int label) -> int
            {
                for(int k = 0; k < cd.count; ++k) { if(cd.steps[k].op == CS_LABEL && cd.steps[k].a == label) { return k; } }
                return cd.count;
            };
            int pc = 0;
            while(pc < cd.count)
            {
                const CsStep& s = cd.steps[pc++];
                switch(s.op)
                {
                    case CS_SAY:  cs_say_box(s.s, s.s2, s.a); break;
                    case CS_WAIT: for(int i = 0; i < s.a; ++i) { cs_tick(false, false); } break;
                    case CS_FADE: cs_cover(s.a != 0); break;
                    case CS_WARP:
                    {
                        current_map = s.a;
                        x = s.b * T + 8;
                        y = s.c * T;
                        player_level = map_default_level(current_map, x.integer(), y.integer() + feet);
                        for(TempActor& t : cs_temps) { t.spr.reset(); }
                        cs_cam_actor = A_PLAYER; cs_cam_free = false;
                        if(cs_blacked) { break; }        // (the world is rebuilt when the screen fades back in)
                        ow_map.unload(); ow_trees.clear(); ow_objects.clear();
                        music.update(); bn::core::update();
                        ow_fx.setup(current_map);
                        ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map));
                        ow_map.load(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                        ow_trees.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                        ow_objects.update(current_map, ow_fx.cam_x.integer(), ow_fx.cam_y.integer());
                        spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);
                        cs_cam_actor = A_PLAYER; cs_cam_free = false;
                        break;
                    }
                    case CS_PLACE:
                    {
                        const bn::fixed px = s.b * T + 8, py = s.c * T;
                        if(s.a >= 0 && s.a < npc_count)
                        {
                            cs_scripted[s.a] = true;
                            Npc* n = cs_find_npc(s.a);
                            if(!n)
                            {
                                npc_save[s.a].map = current_map;
                                npc_save[s.a].x = px.integer(); npc_save[s.a].y = py.integer();
                                npc_save[s.a].home_x = px.integer(); npc_save[s.a].home_y = py.integer();
                                npc_save[s.a].level = map_default_level(current_map, px.integer(), py.integer() + feet);
                                npc_save[s.a].following = false;
                                if(!cs_blacked) { spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level); }
                                n = cs_find_npc(s.a);
                            }
                            if(n) { n->x = px; n->y = py; n->home_x = px.integer(); n->home_y = py.integer(); n->following = false; n->errand = -1; }
                        }
                        else
                        {
                            cs_set(s.a, px, py);
                            if(s.a == A_PLAYER && !cs_blacked) { ow_fx.snap_camera(x, y, map_width(current_map), map_height(current_map)); }
                        }
                        cs_set_frame(s.a, s.d, false, false);
                        break;
                    }
                    case CS_WALK:  cs_walk_to(s.a, s.b, s.c, -2, 0, 0, s.d != 0); break;
                    case CS_WALK2: cs_walk_to(s.a, s.b, s.c, s.e, s.f & 255, s.f >> 8, s.d != 0); break;
                    case CS_FACE:
                        if(s.a >= 0 && s.a < npc_count) { cs_scripted[s.a] = true; }
                        cs_set_frame(s.a, s.b, false, false);
                        break;
                    case CS_CAM_FOLLOW: cs_cam_actor = s.a; cs_cam_free = false; break;
                    case CS_CAM_PAN:
                    {
                        bn::fixed sx = x, sy = y;
                        if(cs_cam_free) { sx = cs_cam_x; sy = cs_cam_y; } else if(cs_cam_actor != A_PLAYER) { cs_get(cs_cam_actor, sx, sy); }
                        const bn::fixed ex = s.a * T + 8, ey = s.b * T;
                        const int fr = s.c > 0 ? s.c : 1;
                        for(int f = 1; f <= fr; ++f)
                        {
                            cs_cam_x = sx + (ex - sx) * f / fr;
                            cs_cam_y = sy + (ey - sy) * f / fr;
                            cs_cam_free = true;
                            cs_tick(false, false);
                        }
                        break;
                    }
                    case CS_SPAWN:
                    {
                        TempActor& t = cs_temps[s.a];
                        t.kind = s.b; t.x = s.c * T + 8; t.y = s.d * T; t.dir = s.e; t.shake = 0;
                        if(s.b == TMP_KEVIN) { t.spr = bn::sprite_items::kevin.create_sprite(0, 0, first_frame(s.e, false)); }
                        else                 { t.spr = bn::sprite_items::fl_bush.create_sprite(0, 0, 0); }
                        if(cs_blacked) { t.spr->set_visible(false); }
                        break;
                    }
                    case CS_REMOVE: cs_temps[s.a].spr.reset(); break;
                    case CS_SHAKE:  cs_temps[s.a].shake = s.b; break;
                    case CS_FLAG:   set_flag(s.a, s.b != 0); break;
                    case CS_NAME:
                    {
                        const bool was_black = cs_blacked;
                        if(!was_black) { cs_free_ow(); }
                        bn::string<11> nm(g_profile.name);
                        name_entry(text, nm);
                        for(int i = 0; i < 12; ++i) { g_profile.name[i] = i < nm.size() ? nm[i] : 0; }
                        g_profile.name[11] = 0;
                        battle::g_player_name = g_profile.name;
                        if(!was_black) { cs_restore_ow(); }
                        break;
                    }
                    case CS_ASK:
                        cs_say_box(s.s, s.s2, 0);
                        cs_ctx.answer = cs_choice(s.s3, s.s4);
                        break;
                    case CS_IF_YES:  if(cs_ctx.answer)  { pc = find_label(s.a); } break;
                    case CS_IF_NO:   if(!cs_ctx.answer) { pc = find_label(s.a); } break;
                    case CS_IF_FLAG: if(has_flag(s.a))  { pc = find_label(s.b); } break;
                    case CS_JUMP:    pc = find_label(s.a); break;
                    case CS_LABEL:   break;
                    case CS_BATTLE:  cs_ctx.battle_result = cs_run_battle(s.a); break;
                    case CS_FREE: cs_free_walk_run(s.a, s.b, s.c); break;
                    case CS_FOLLOW:
                        if(s.b != 0 && s.a >= 0 && s.a < npc_count) { cs_scripted[s.a] = false; }   // followers run their own AI again
                        npc_save[s.a].following = s.b != 0;
                        if(Npc* n = cs_find_npc(s.a)) { n->following = s.b != 0; n->errand = -1; }
                        break;
                    case CS_SFX:   sfx(s.a); break;
                    case CS_MUSIC:
                        if(s.a == 0) { music.stop(); } else { play_overworld_music(music, current_map, current_tod()); }
                        break;
                    case CS_CARD:
                    {
                        cs_card_text.clear();
                        cs_text.set_center_alignment();
                        cs_text.generate(0, -8, s.s, cs_card_text);
                        enlarge(cs_card_text, -8, 2);
                        cs_text.generate(0, 22, s.s2, cs_card_text);
                        for(int i = 0; i < s.a; ++i) { cs_tick(false, false); }
                        cs_card_text.clear();
                        break;
                    }
                    case CS_CALL:
                    {
                        const int to = s.fn(cs_ctx);
                        if(to >= 0) { pc = find_label(to); }
                        break;
                    }
                    case CS_SAVE:
                        if(mode != MODE_LOBBY) { save_game(current_map, x.integer(), y.integer(), player_level, clock.minutes); last_saved_hour = clock.hour(); }
                        break;
                    case CS_RUN:   // (a cutscene started from a cutscene: runs to its end, then this one carries on)
                        break;
                    case CS_DONE:  pc = cd.count; break;
                    default: break;
                }
            }
            for(TempActor& t : cs_temps) { t.spr.reset(); }
            for(int i = 0; i < npc_count; ++i) { cs_scripted[i] = false; }
            cs_cam_actor = A_PLAYER; cs_cam_free = false;
            cs_cover(false);
            cs_active = was_active;
            if(!cs_active)
            {
                text.set_center_alignment();
                text.generate(-65, 70, map_name(current_map), text_sprites);
            }
            wait_warp_exit = true;
            paused = false;
        };

        // ---------------------------------------------------------------- story triggers (see story_triggers in game_story.h)
        auto story_poll = [&]() -> bool
        {
            if(mode == MODE_LOBBY) { return false; }
            for(int i = 0; i < story_trigger_count; ++i)
            {
                const StoryTrigger& t = story_triggers[i];
                if(t.map != current_map || t.cutscene < 0) { continue; }
                if(t.needs_flag >= 0 && !has_flag(t.needs_flag)) { continue; }
                if(t.blocked_by_flag >= 0 && has_flag(t.blocked_by_flag)) { continue; }
                const int ftx = x.integer() / T, fty = (y.integer() + feet) / T;
                if(ftx >= t.tx && ftx < t.tx + t.tw && fty >= t.ty && fty < t.ty + t.th)
                {
                    run_cutscene(t.cutscene, false);
                    return true;
                }
            }
            return false;
        };

        // ---------------------------------------------------------------- NPCs that live in houses: they walk out and back in
        int roam_timer = 0;
        auto roam_tick = [&]()
        {
            if(mode == MODE_LOBBY || !has_flag(SF_INTRO_DONE)) { return; }
            // (1) NPCs walking to a door: when they arrive, they change map
            for(int i = 0; i < npcs.size(); ++i)
            {
                Npc& n = npcs[i];
                if(n.errand < 0) { continue; }
                int wc = 0;
                const Warp* ws = map_warps(current_map, wc);
                if(n.errand >= wc) { n.errand = -1; continue; }
                const Warp& w = ws[n.errand];
                const int dx = (w.tx * T + w.tw * T / 2) - n.x.integer();
                const int dy = (w.ty * T + w.th * T / 2 - FEET) - n.y.integer();
                if(abs_int(dx) <= 3 && abs_int(dy) <= 3)
                {
                    // move them to the other map, then rebuild this map's NPC list (park_npcs saves what we set here)
                    n.map = w.dest_map; n.x = w.dest_x; n.y = w.dest_y; n.home_x = w.dest_x; n.home_y = w.dest_y;
                    n.level = map_default_level(w.dest_map, w.dest_x, w.dest_y + FEET);
                    n.errand = -1;
                    spawn_npcs(npcs, current_map, x.integer(), y.integer(), player_level);
                    break;
                }
            }
            // (2) every few seconds one NPC may decide to go out / go home
            if(++roam_timer < 240) { return; }
            roam_timer = 0;
            const int id = random_int(npc_count);
            const NpcDef& d = npc_defs[id];
            NpcSave& sv = npc_save[id];
            if(d.home_map < 0 || sv.following || random_int(100) >= 45) { return; }
            Npc* live = cs_find_npc(id);
            if(live && (live->errand >= 0 || talk.active())) { return; }
            const int from = live ? current_map : sv.map;
            const int dest = (from == d.home_map) ? int(MAP_TOWN) : d.home_map;
            if(from != d.home_map && from != MAP_TOWN) { return; }
            int wc = 0;
            const Warp* ws = map_warps(from, wc);
            int wi = -1;
            for(int k = 0; k < wc; ++k) { if(ws[k].dest_map == dest) { wi = k; } }
            if(wi < 0) { return; }
            if(live) { live->errand = wi; return; }
            sv.map = dest; sv.x = ws[wi].dest_x; sv.y = ws[wi].dest_y; sv.home_x = sv.x; sv.home_y = sv.y;
            sv.level = map_default_level(dest, sv.x, sv.y + FEET);
        };
