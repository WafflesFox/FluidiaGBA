// ================================================================================================
// Final smash cutscenes: Rodgey (Fighting Form Ken-style combo + Impact Frame, Katana Form barrage)
//
// NOT a normal header: these are member functions of `class Battle` (battle.h), and battle.h #includes
// this file INSIDE the class body. Do not include it anywhere else.
// ================================================================================================

        void build_rodgey_fs(bn::sprite_text_generator& text)
        {
            const FighterDef* atk_def = fighter_def(_fs_attacker);
            const FighterDef* vic_def = fighter_def(_fs_victim);

            _fs_atk_mat = bn::sprite_affine_mat_ptr::create();
            _fs_atk_mat->set_scale(1.5);
            _fs_atk_pal = bn::sprite_palette_ptr::create_new(atk_def->sprite->palette_item());
            if(_fs_attacker == 1)      { _fs_atk_pal->set_fade(bn::color(31, 6, 6), 0.35); }
            else if(_fs_attacker == 2) { _fs_atk_pal->set_fade(bn::color(6, 12, 31), 0.35); }

            _fs_vic_mat = bn::sprite_affine_mat_ptr::create();
            _fs_vic_mat->set_scale(1.5);
            _fs_vic_pal = bn::sprite_palette_ptr::create_new(vic_def->sprite->palette_item());
            if(_fs_victim == 1)      { _fs_vic_pal->set_fade(bn::color(31, 6, 6), 0.35); }
            else if(_fs_victim == 2) { _fs_vic_pal->set_fade(bn::color(6, 12, 31), 0.35); }

            _fs_beam_mat = bn::sprite_affine_mat_ptr::create();
            _fs_beam_mat->set_scale(2.3);

            _fs_spark = bn::sprite_items::hit_spark.create_sprite(0, 12, 0);
            _fs_spark->set_bg_priority(0);
            _fs_spark->set_z_order(-5);
            _fs_spark->set_visible(false);

            _fs_impact = bn::sprite_items::fire_impact.create_sprite(0, 12, 0);
            _fs_impact->set_bg_priority(0);
            _fs_impact->set_z_order(-4);
            _fs_impact->set_affine_mat(*_fs_beam_mat);
            _fs_impact->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            _fs_impact->set_visible(false);

            if(_fs_id == FS_RODGEY_KATANA)
            {
                _fs_bg = bn::regular_bg_items::fs_bg.create_bg(0, 0);
                _fs_bg->set_priority(3);

                _fs_atk = atk_def->sprite->create_sprite(58, 16, safe_frame(*atk_def->sprite, rodgey_swing[0] + rodgey_swing_offset, sheet_frame(DIR_LEFT, false)));
                _fs_atk->set_bg_priority(0);
                _fs_atk->set_z_order(-2);
                _fs_atk->set_affine_mat(*_fs_atk_mat);
                _fs_atk->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                _fs_atk->set_palette(*_fs_atk_pal);

                _fs_vic = vic_def->sprite->create_sprite(0, 16, safe_frame(*vic_def->sprite, pick_frame(ST_HURT, -1, 0), sheet_frame(DIR_LEFT, false)));
                _fs_vic->set_bg_priority(0);
                _fs_vic->set_z_order(-1);
                _fs_vic->set_affine_mat(*_fs_vic_mat);
                _fs_vic->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                _fs_vic->set_palette(*_fs_vic_pal);

                _fs_cart_mat = bn::sprite_affine_mat_ptr::create();
                _fs_cart_mat->set_scale(1.5);
                _fs_cart_mat->set_horizontal_flip(true);
                _fs_cart = bn::sprite_items::katana.create_sprite(58, 16, rodgey_sword_swing[0]);
                _fs_cart->set_bg_priority(0);
                _fs_cart->set_z_order(-3);
                _fs_cart->set_affine_mat(*_fs_cart_mat);
                _fs_cart->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);

                for(int i = 0; i < 4; ++i)
                {
                    _fs_beam[i] = bn::sprite_items::katana.create_sprite(0, 0, rodgey_sword_stab[5]);
                    _fs_beam[i]->set_bg_priority(0);
                    _fs_beam[i]->set_z_order(-3);
                    _fs_beam[i]->set_horizontal_flip(true);
                    _fs_beam[i]->set_visible(false);
                }
                _fs_beam[4] = bn::sprite_items::explosion.create_sprite(0, 12, 0);
                _fs_beam[4]->set_bg_priority(0);
                _fs_beam[4]->set_z_order(-5);
                _fs_beam[4]->set_visible(false);

                for(int i = 0; i < 2; ++i)
                {
                    _fs_aura[i] = bn::sprite_items::blue_slash.create_sprite(0, 14, 0);
                    _fs_aura[i]->set_bg_priority(0);
                    _fs_aura[i]->set_z_order(-4);
                    _fs_aura[i]->set_visible(false);
                }

                text.set_center_alignment();
                text.generate(0, -58, "BLADE TEMPEST!", _fs_banner);
                for(bn::sprite_ptr& sp : _fs_banner) { sp.set_bg_priority(0); sp.set_z_order(-10); }
            }
            else
            {
                _fs_bg = bn::regular_bg_items::fs_bg.create_bg(0, 0);
                _fs_bg->set_priority(3);

                for(int r = 0; r < bn::display::height(); ++r) { detail::fs_slice_x_buf[r] = 0; }
                _fs_slice_hbe_x = bn::regular_bg_position_hbe_ptr::create_horizontal(*_fs_bg, detail::fs_slice_x_buf);

                _fs_atk = atk_def->sprite->create_sprite(-56, 22, sheet_frame(DIR_RIGHT, true));
                _fs_atk->set_bg_priority(0);
                _fs_atk->set_z_order(-2);
                _fs_atk->set_affine_mat(*_fs_atk_mat);
                _fs_atk->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                _fs_atk->set_palette(*_fs_atk_pal);

                _fs_vic = vic_def->sprite->create_sprite(18, 22, safe_frame(*vic_def->sprite, pick_frame(ST_HURT, -1, 0), sheet_frame(DIR_LEFT, false)));
                _fs_vic->set_bg_priority(0);
                _fs_vic->set_z_order(-1);
                _fs_vic->set_affine_mat(*_fs_vic_mat);
                _fs_vic->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                _fs_vic->set_palette(*_fs_vic_pal);

                _fs_beam[4] = bn::sprite_items::explosion.create_sprite(18, -14, 0);
                _fs_beam[4]->set_bg_priority(0);
                _fs_beam[4]->set_z_order(-5);
                _fs_beam[4]->set_visible(false);

                text.set_center_alignment();
                text.generate(0, -58, "DRAGON BARRAGE!", _fs_banner);
                for(bn::sprite_ptr& sp : _fs_banner) { sp.set_bg_priority(0); sp.set_z_order(-10); }
            }
        }

        void update_rodgey_fight_fs()
        {
            const FighterDef* atk_def = fighter_def(_fs_attacker);
            const FighterDef* vic_def = fighter_def(_fs_victim);
            const int t = _fs_timer++;

            if(t <= 10) { set_flash(bn::fixed(10 - t) / 10); }
            if(t == 22) { _fs_banner.clear(); }

            auto set_atk_base_pal = [&]()
            {
                if(_fs_attacker == 1)      { _fs_atk_pal->set_fade(bn::color(31, 6, 6), 0.35); }
                else if(_fs_attacker == 2) { _fs_atk_pal->set_fade(bn::color(6, 12, 31), 0.35); }
                else                       { _fs_atk_pal->set_fade(bn::color(0, 0, 0), 0); }
            };
            auto set_vic_base_pal = [&]()
            {
                if(_fs_victim == 1)      { _fs_vic_pal->set_fade(bn::color(31, 6, 6), 0.35); }
                else if(_fs_victim == 2) { _fs_vic_pal->set_fade(bn::color(6, 12, 31), 0.35); }
                else                     { _fs_vic_pal->set_fade(bn::color(0, 0, 0), 0); }
            };

            const int hurt_fr = safe_frame(*vic_def->sprite, pick_frame(ST_HURT, -1, 0), sheet_frame(DIR_LEFT, false));
            _fs_vic->set_tiles(vic_def->sprite->tiles_item(), hurt_fr);

            // 1. Dash in (0..17)
            if(t < 18)
            {
                _fs_bg->set_position(-(t * 3), 0);
                _fs_atk->set_position(-56 + t * 42 / 17, 22);
                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), sheet_frame(DIR_RIGHT, true) + (t / 3) % 3);
                _fs_vic->set_position(18, 22);
                return;
            }

            // 2. Ground punch & kick combo (18..95)
            if(t < 96)
            {
                _fs_bg->set_position(-(t * 3), 0);
                int pose = sheet_frame(DIR_RIGHT, false);
                int vx = 18;
                int vy = 22;
                int ax = -12;
                int ay = 22;
                bool hit_flash = false;

                if(t < 30)
                {
                    pose = rodgey_punch[(t - 18) * 5 / 12];
                    if(t == 23) { events |= EV_SWING | EV_HIT; }
                    hit_flash = (t >= 23 && t <= 27);
                    vx = hit_flash ? 22 : 18;
                }
                else if(t < 42)
                {
                    pose = rodgey_lefty_punch[(t - 30) * 3 / 12];
                    if(t == 34) { events |= EV_SWING | EV_HIT; }
                    hit_flash = (t >= 34 && t <= 38);
                    vx = hit_flash ? 22 : 18;
                }
                else if(t < 56)
                {
                    pose = (t < 52) ? rodgey_fly_kick : rodgey_land;
                    ax = -10;
                    if(t == 46) { events |= EV_SWING | EV_HIT; }
                    hit_flash = (t >= 46 && t <= 50);
                    vx = hit_flash ? 24 : 18;
                }
                else if(t < 64)
                {
                    pose = rodgey_punch[(t - 56) * 5 / 8];
                    if(t == 59) { events |= EV_SWING | EV_HIT; }
                    hit_flash = (t >= 59 && t <= 62);
                    vx = hit_flash ? 22 : 18;
                }
                else if(t < 72)
                {
                    pose = rodgey_lefty_punch[(t - 64) * 3 / 8];
                    if(t == 67) { events |= EV_SWING | EV_HIT; }
                    hit_flash = (t >= 67 && t <= 70);
                    vx = hit_flash ? 22 : 18;
                }
                else
                {
                    pose = rodgey_fly_kick;
                    const int lt = t - 72;
                    ax = -12;
                    ay = 22 - lt / 4;
                    if(t == 76) { events |= EV_SWING | EV_SMASH; }
                    hit_flash = (t >= 76 && t <= 82);
                    vx = 18;
                    vy = (t < 76) ? 22 : (22 - (t - 76) * 28 / 19);
                }

                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, pose, sheet_frame(DIR_RIGHT, false)));
                _fs_atk->set_position(ax, ay);
                _fs_vic->set_position(vx + (hit_flash ? 2 : 0), vy);
                if(hit_flash) { _fs_vic_pal->set_fade(bn::color(31, 31, 31), 0.70); }
                else          { set_vic_base_pal(); }

                _fs_spark->set_visible(hit_flash);
                if(hit_flash)
                {
                    _fs_spark->set_position(14, vy - 4);
                    _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), (t / 2) % 3);
                }
                return;
            }

            // 3. Rising 5-hit spin attack into the air (96..170)
            if(t < 171)
            {
                const int dt = t - 96;
                const int sub = dt % 15;
                static const int order[4] = { DIR_RIGHT, DIR_UP, DIR_LEFT, DIR_DOWN };

                _fs_bg->set_position(-(t * 5), dt * 3);
                const int ay = 18 - dt * 36 / 74;
                const int vy = -6 - dt * 12 / 74;

                const int spin_pose = sheet_frame(order[(sub / 3) % 4], true) + 1;
                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), spin_pose);
                _fs_atk->set_position(-8 + (sub < 7 ? sub : 14 - sub), ay);

                if(sub == 5) { events |= EV_SWING | EV_HIT; }
                const bool hit_flash = (sub >= 5 && sub <= 9);
                _fs_vic->set_position(18 + (hit_flash ? (t % 2 ? 3 : -3) : 0), vy - (hit_flash ? 4 : 0));
                if(hit_flash) { _fs_vic_pal->set_fade(bn::color(31, 31, 31), 0.70); }
                else          { set_vic_base_pal(); }

                _fs_spark->set_visible(hit_flash);
                if(hit_flash)
                {
                    _fs_spark->set_position(12, vy - 4);
                    _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), (sub - 5) * 3 / 5);
                }
                return;
            }

            // 4. Windup & Rocket Kick into Impact! (171..187)
            if(t < 188)
            {
                _fs_spark->set_visible(false);
                set_vic_base_pal();
                _fs_bg->set_position(-(t * 5), 225 + (t - 171));
                _fs_vic->set_position(20, -16);
                if(t < 183)
                {
                    _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_punch[1], sheet_frame(DIR_RIGHT, false)));
                    _fs_atk->set_position(-32, -16);
                }
                else
                {
                    if(t == 183) { events |= EV_DASH; }
                    _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_fly_kick, sheet_frame(DIR_RIGHT, true)));
                    _fs_atk->set_position(-32 + (t - 183) * 28 / 4, -14);
                }
                return;
            }

            // 5. IMPACT FREEZE FRAME with high-contrast anime impact background (188..218)
            if(t < 219)
            {
                if(t == 188) { events |= EV_BOOM | EV_SMASH | EV_KO; }
                const int dt = t - 188;
                const int jx = (dt < 12) ? ((t % 2 == 0) ? 2 : -2) : 0;
                const int jy = (dt < 12) ? ((t % 4 < 2) ? 2 : -2) : 0;

                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_fly_kick, sheet_frame(DIR_RIGHT, true)));
                _fs_atk->set_position(-4 + jx, -14 + jy);
                _fs_vic->set_position(20 + jx, -14 + jy);

                if(dt < 3)
                {
                    set_flash(1);
                }
                else
                {
                    const bool dark_phase = ((dt / 2) % 2 == 0);
                    bn::sprite_palettes::set_fade(bn::color(0, 0, 0), 0);
                    if(dark_phase)
                    {
                        bn::bg_palettes::set_fade(bn::color(0, 0, 0), bn::fixed(0.92));
                        _fs_atk_pal->set_fade(bn::color(31, 31, 31), bn::fixed(0.88));
                        _fs_vic_pal->set_fade(bn::color(0, 0, 0), bn::fixed(0.88));
                    }
                    else
                    {
                        bn::bg_palettes::set_fade(bn::color(31, 31, 31), bn::fixed(0.85));
                        _fs_atk_pal->set_fade(bn::color(0, 0, 0), bn::fixed(0.88));
                        _fs_vic_pal->set_fade(bn::color(31, 31, 31), bn::fixed(0.88));
                    }
                }

                for(int r = 0; r < bn::display::height(); ++r)
                {
                    const int band = (r + dt * 5) % 13;
                    detail::fs_slice_x_buf[r] = (band < 4) ? (((r & 2) ? 44 : -44)) : 0;
                }
                if(_fs_slice_hbe_x) { _fs_slice_hbe_x->reload_deltas_ref(); }

                _fs_beam_mat->set_scale(bn::fixed(2.2) + bn::fixed(dt % 3) * bn::fixed(0.25));
                _fs_impact->set_visible(true);
                _fs_impact->set_position(12 + jx, -14 + jy);
                _fs_impact->set_tiles(bn::sprite_items::fire_impact.tiles_item(), (dt / 2) % 3);

                _fs_spark->set_visible(true);
                _fs_spark->set_position(14 + jx, -14 + jy);
                _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), dt % 3);
                return;
            }

            // 6. Break freeze -> victim blasts away -> fade out (219..255)
            if(t == 219)
            {
                set_flash(0);
                set_atk_base_pal();
                set_vic_base_pal();
                for(int r = 0; r < bn::display::height(); ++r) { detail::fs_slice_x_buf[r] = 0; }
                if(_fs_slice_hbe_x) { _fs_slice_hbe_x->reload_deltas_ref(); }
                _fs_spark->set_visible(false);
                _fs_impact->set_visible(false);
            }

            const int dt = t - 219;
            const int pwr = dt < 24 ? (6 - dt * 6 / 24) : 0;
            const int sx = (t % 2 == 0) ? pwr : -pwr;
            const int sy = (t % 4 < 2) ? pwr : -pwr;

            _fs_bg->set_position(-(t * 6) + sx, 225 + sy);
            _fs_atk->set_position(-4 + sx, -14 + dt / 2 + sy);
            _fs_vic->set_position(20 + dt * 7, -14 - dt * 3);
            _fs_vic->set_visible(dt < 22);
            _fs_vic_pal->set_fade(bn::color(31, 31, 31), 0.75);

            _fs_beam[4]->set_visible(dt < 20);
            _fs_beam[4]->set_position(16 + sx, -14 + sy);
            _fs_beam[4]->set_tiles(bn::sprite_items::explosion.tiles_item(), (dt / 5) % 4);

            if(t >= 243) { set_flash(bn::fixed(t - 243) / 12); }
            if(t >= 255)
            {
                unload_fs_gfx();
                _phase = PH_FS_EXIT;
            }
        }

        void update_rodgey_katana_fs()
        {
            const FighterDef* atk_def = fighter_def(_fs_attacker);
            const FighterDef* vic_def = fighter_def(_fs_victim);
            const int t = _fs_timer++;

            if(t <= 10) { set_flash(bn::fixed(10 - t) / 10); }
            if(t == 20) { _fs_banner.clear(); }

            auto set_atk_base_pal = [&]()
            {
                if(_fs_attacker == 1)      { _fs_atk_pal->set_fade(bn::color(31, 6, 6), 0.35); }
                else if(_fs_attacker == 2) { _fs_atk_pal->set_fade(bn::color(6, 12, 31), 0.35); }
                else                       { _fs_atk_pal->set_fade(bn::color(0, 0, 0), 0); }
            };
            auto set_vic_base_pal = [&]()
            {
                if(_fs_victim == 1)      { _fs_vic_pal->set_fade(bn::color(31, 6, 6), 0.35); }
                else if(_fs_victim == 2) { _fs_vic_pal->set_fade(bn::color(6, 12, 31), 0.35); }
                else                     { _fs_vic_pal->set_fade(bn::color(0, 0, 0), 0); }
            };

            const int hurt_fr = safe_frame(*vic_def->sprite, pick_frame(ST_HURT, -1, 0), sheet_frame(DIR_LEFT, false));
            _fs_vic->set_tiles(vic_def->sprite->tiles_item(), hurt_fr);

            // 0. Ready stance (0..19)
            if(t < 20)
            {
                _fs_bg->set_position(-(t * 2), 0);
                _fs_atk->set_position(58, 16);
                _fs_cart->set_position(58, 16);
                return;
            }

            // 1. Powerful slash dashing LEFT (20..47)
            if(t < 48)
            {
                int ax = 58;
                int sidx = 0;
                if(t < 28)
                {
                    ax = 58;
                    sidx = 0;
                    if(t == 26) { events |= EV_SWING; }
                }
                else if(t < 41)
                {
                    const int dt = t - 28;
                    ax = 58 - dt * 122 / 12;
                    sidx = dt * 3 / 13;
                    if(sidx > 2) { sidx = 2; }
                    if(t == 33) { events |= EV_SMASH; }
                }
                else
                {
                    ax = -64;
                    sidx = 2;
                }

                const bool hit_flash = (t >= 33 && t <= 40);
                const int sh = hit_flash ? ((t % 2 == 0) ? 3 : -3) : 0;
                if(t >= 33 && t <= 37) { set_flash(bn::fixed(37 - t) * bn::fixed(0.08)); }

                _fs_bg->set_position(-40 - (t - 20) * 5 + sh, sh);
                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_swing[sidx] + rodgey_swing_offset, sheet_frame(DIR_LEFT, false)));
                _fs_atk->set_position(ax + sh, 16 + sh);
                _fs_cart_mat->set_horizontal_flip(true);
                _fs_cart->set_position(ax + sh, 16 + sh);
                _fs_cart->set_tiles(bn::sprite_items::katana.tiles_item(), rodgey_sword_swing[t >= 41 ? 3 : sidx]);

                _fs_vic->set_position(sh, 16 + sh);
                if(hit_flash) { _fs_vic_pal->set_fade(bn::color(31, 31, 31), 0.75); }
                else          { set_vic_base_pal(); }

                _fs_aura[0]->set_visible(hit_flash);
                _fs_spark->set_visible(hit_flash);
                if(hit_flash)
                {
                    _fs_aura[0]->set_horizontal_flip(true);
                    _fs_aura[0]->set_position(sh, 12 + sh);
                    _fs_aura[0]->set_tiles(bn::sprite_items::blue_slash.tiles_item(), (t - 33) % 3);

                    _fs_spark->set_position(sh, 12 + sh);
                    _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), (t - 33) % 3);
                }
                return;
            }

            // 2. Powerful slash dashing RIGHT (48..75)
            if(t < 76)
            {
                int ax = -64;
                int sidx = 0;
                if(t < 55)
                {
                    ax = -64;
                    sidx = 0;
                    if(t == 54) { events |= EV_SWING; }
                }
                else if(t < 68)
                {
                    const int dt = t - 55;
                    ax = -64 + dt * 128 / 12;
                    sidx = dt * 3 / 13;
                    if(sidx > 2) { sidx = 2; }
                    if(t == 60) { events |= EV_SMASH; }
                }
                else
                {
                    ax = 64;
                    sidx = 2;
                }

                const bool hit_flash = (t >= 60 && t <= 67);
                const int sh = hit_flash ? ((t % 2 == 0) ? 3 : -3) : 0;
                if(t >= 60 && t <= 64) { set_flash(bn::fixed(64 - t) * bn::fixed(0.08)); }

                _fs_bg->set_position(-180 + (t - 48) * 5 + sh, sh);
                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_swing[sidx], sheet_frame(DIR_RIGHT, false)));
                _fs_atk->set_position(ax + sh, 16 + sh);
                _fs_cart_mat->set_horizontal_flip(false);
                _fs_cart->set_position(ax + sh, 16 + sh);
                _fs_cart->set_tiles(bn::sprite_items::katana.tiles_item(), rodgey_sword_swing[t >= 68 ? 3 : sidx]);

                _fs_vic->set_position(sh, 16 + sh);
                if(hit_flash) { _fs_vic_pal->set_fade(bn::color(31, 31, 31), 0.75); }
                else          { set_vic_base_pal(); }

                _fs_aura[0]->set_visible(hit_flash);
                _fs_spark->set_visible(hit_flash);
                if(hit_flash)
                {
                    _fs_aura[0]->set_horizontal_flip(false);
                    _fs_aura[0]->set_position(sh, 12 + sh);
                    _fs_aura[0]->set_tiles(bn::sprite_items::blue_slash.tiles_item(), (t - 60) % 3);

                    _fs_spark->set_position(sh, 12 + sh);
                    _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), (t - 60) % 3);
                }
                return;
            }

            // 3. Rapid back-and-forth slashes 10 times! (76..155)
            if(t < 156)
            {
                const int dt = t - 76;
                const int dash_i = dt / 8;
                const int sub = dt % 8;
                const bool go_left = (dash_i % 2 == 0);
                const int ax = go_left ? (68 - sub * 136 / 7) : (-68 + sub * 136 / 7);
                const int sidx = (sub * 3 / 8);
                const int off = go_left ? rodgey_swing_offset : 0;

                if(sub == 3) { events |= EV_SWING | EV_HIT; }
                const int sh_x = (sub >= 3 && sub <= 6) ? ((t % 2 == 0) ? 2 : -2) : 0;
                const int sh_y = (sub >= 3 && sub <= 6) ? ((t % 4 < 2) ? 2 : -2) : 0;

                _fs_bg->set_position(-120 + (go_left ? -sub * 8 : sub * 8) + sh_x, sh_y);
                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_swing[sidx] + off, sheet_frame(DIR_LEFT, false)));
                _fs_atk->set_position(ax + sh_x, 14 + sh_y);
                _fs_cart_mat->set_horizontal_flip(go_left);
                _fs_cart->set_position(ax + sh_x, 14 + sh_y);
                _fs_cart->set_tiles(bn::sprite_items::katana.tiles_item(), rodgey_sword_swing[sidx]);

                const int jy = ((dash_i * 7) % 13) - 6;
                _fs_vic->set_position(sh_x, 16 + sh_y);
                _fs_vic_pal->set_fade((sub >= 3 && sub <= 5) ? bn::color(31, 31, 31) : bn::color(4, 18, 31), bn::fixed(0.55));

                for(int i = 0; i < 2; ++i)
                {
                    const bool show_a = (sub >= 2 && sub <= 6);
                    _fs_aura[i]->set_visible(show_a);
                    if(show_a)
                    {
                        _fs_aura[i]->set_horizontal_flip((dash_i + i) % 2 == 0);
                        _fs_aura[i]->set_position(((dash_i * 5 + i * 9) % 14) - 7 + sh_x, 12 + jy * (i == 0 ? 1 : -1) + sh_y);
                        _fs_aura[i]->set_tiles(bn::sprite_items::blue_slash.tiles_item(), (sub + i) % 3);
                    }
                }
                const bool show_sp = (sub >= 3 && sub <= 6);
                _fs_spark->set_visible(show_sp);
                if(show_sp)
                {
                    _fs_spark->set_position(sh_x, 12 + jy + sh_y);
                    _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), (sub - 3) % 3);
                }
                return;
            }

            // 4. Cartoon Katana Barrage: 4 throws that narrowly miss around victim! (156..207)
            if(t < 208)
            {
                _fs_aura[0]->set_visible(false);
                _fs_aura[1]->set_visible(false);
                set_vic_base_pal();
                _fs_bg->set_position(-120, 0);

                // Victim trembles in panic as katanas land inches away
                const int panic_x = (t % 4 < 2) ? 1 : -1;
                _fs_vic->set_position(panic_x, 16);

                static const int throw_t[4] = { 158, 170, 182, 194 };
                static const int land_x[4]  = { -24, -18, -32, -14 };
                static const int land_y[4]  = { -12,  32,   0,  22 };

                int p_pose = rodgey_punch[0] + rodgey_punch_offset;
                bool show_hand_k = true;
                for(int k = 0; k < 4; ++k)
                {
                    const int kt = t - throw_t[k];
                    if(kt >= 0 && kt < 10)
                    {
                        if(kt == 0) { events |= EV_SHOT; }
                        if(kt < 3)      { p_pose = rodgey_punch[1] + rodgey_punch_offset; }
                        else if(kt < 6) { p_pose = rodgey_punch[3] + rodgey_punch_offset; show_hand_k = false; }
                        else            { p_pose = rodgey_punch[4] + rodgey_punch_offset; show_hand_k = false; }
                    }
                    if(kt >= 2)
                    {
                        const int fly = kt - 2;
                        const int sx = (fly < 6) ? (52 - (52 - land_x[k]) * fly / 6) : land_x[k];
                        if(fly == 6) { events |= EV_BLOCKED; }
                        _fs_beam[k]->set_visible(true);
                        _fs_beam[k]->set_position(sx, land_y[k]);
                        if(fly >= 6 && fly <= 9)
                        {
                            _fs_spark->set_visible(true);
                            _fs_spark->set_position(land_x[k], land_y[k]);
                            _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), (fly - 6) % 3);
                        }
                    }
                }
                if(t >= 205) { _fs_spark->set_visible(false); }

                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, p_pose, sheet_frame(DIR_LEFT, false)));
                _fs_atk->set_position(68, 16);
                _fs_cart->set_visible(show_hand_k);
                _fs_cart_mat->set_horizontal_flip(true);
                _fs_cart->set_position(68, 16);
                _fs_cart->set_tiles(bn::sprite_items::katana.tiles_item(), rodgey_sword_stab[0]);
                return;
            }

            // 5. Final charged Katana throw -> Direct Hit -> MASSIVE EXPLOSION! (208..276)
            if(t < 225)
            {
                _fs_spark->set_visible(false);
                if(t == 208) { events |= EV_CHARGED; }
                const int pulse = t % 8;
                const int tri = pulse < 4 ? pulse : 8 - pulse;
                _fs_atk_pal->set_fade(bn::color(6, 22, 31), bn::fixed(0.25) + bn::fixed(tri) * bn::fixed(0.10));

                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_punch[2] + rodgey_punch_offset, sheet_frame(DIR_LEFT, false)));
                _fs_atk->set_position(68, 16);
                _fs_cart->set_visible(true);
                _fs_cart_mat->set_horizontal_flip(true);
                _fs_cart->set_position(68, 16);
                _fs_cart->set_tiles(bn::sprite_items::katana.tiles_item(), rodgey_sword_stab[2]);
                _fs_vic->set_position((t % 4 < 2) ? 1 : -1, 16);
                return;
            }

            if(t < 235)
            {
                if(t == 225)
                {
                    events |= EV_SHOT | EV_SWING;
                    set_atk_base_pal();
                }
                const int dt = t - 225;
                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), safe_frame(*atk_def->sprite, rodgey_punch[dt < 5 ? 3 : 4] + rodgey_punch_offset, sheet_frame(DIR_LEFT, false)));
                _fs_atk->set_position(68, 16);

                _fs_cart->set_visible(true);
                _fs_cart_mat->set_horizontal_flip(true);
                _fs_cart->set_tiles(bn::sprite_items::katana.tiles_item(), rodgey_sword_stab[5]);
                _fs_cart->set_position(50 - dt * 50 / 10, 12);
                _fs_vic->set_position(0, 16);
                return;
            }

            // Direct hit & explosion!
            if(t == 235)
            {
                events |= EV_BOOM | EV_SMASH | EV_KO;
                _fs_cart->set_visible(false);
                for(int i = 0; i < 4; ++i) { _fs_beam[i]->set_visible(false); }
            }

            const int dt = t - 235;
            const int pwr = dt < 28 ? (7 - dt * 7 / 28) : 0;
            const int sx = (t % 2 == 0) ? pwr : -pwr;
            const int sy = (t % 4 < 2) ? pwr : -pwr;
            if(t <= 245) { set_flash(bn::fixed(245 - t) / 10); }

            _fs_bg->set_position(-120 + sx, sy);
            _fs_atk->set_position(68 + sx, 16 + sy);

            _fs_vic->set_position(-dt * 6 + sx, 16 - dt * 3 + sy);
            _fs_vic->set_visible(dt < 24);
            _fs_vic_pal->set_fade(bn::color(31, 31, 31), 0.78);

            _fs_beam_mat->set_scale(bn::fixed(2.0) + bn::fixed(dt % 4) * bn::fixed(0.15));
            _fs_impact->set_visible(dt < 26);
            _fs_impact->set_position(sx, 12 + sy);
            _fs_impact->set_tiles(bn::sprite_items::fire_impact.tiles_item(), (dt / 3) % 3);

            _fs_beam[4]->set_visible(dt < 22);
            _fs_beam[4]->set_position(sx, 12 + sy);
            _fs_beam[4]->set_tiles(bn::sprite_items::explosion.tiles_item(), (dt / 5) % 4);

            if(t >= 264) { set_flash(bn::fixed(t - 264) / 12); }
            if(t >= 276)
            {
                unload_fs_gfx();
                _phase = PH_FS_EXIT;
            }
        }

        void update_rodgey_fs(bn::sprite_text_generator& text)
        {
            (void)text;
            if(_fs_id == FS_RODGEY_KATANA) { update_rodgey_katana_fs(); }
            else                           { update_rodgey_fight_fs(); }
        }
