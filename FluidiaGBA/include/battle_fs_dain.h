// ================================================================================================
// Final smash cutscene: Dain's Mimic Swarm (transform into enemy, x4 beatdown for 4s, pan finisher)
//
// NOT a normal header: these are member functions of `class Battle` (battle.h), and battle.h #includes
// this file INSIDE the class body. Do not include it anywhere else.
// ================================================================================================

        void build_dain_fs(bn::sprite_text_generator& text)
        {
            const FighterDef* atk_def = fighter_def(_fs_attacker);
            const FighterDef* vic_def = fighter_def(_fs_victim);

            _fs_bg = bn::regular_bg_items::fs_bg.create_bg(0, 0);
            _fs_bg->set_priority(3);

            _fs_atk_mat = bn::sprite_affine_mat_ptr::create();
            _fs_atk_mat->set_scale(1.5);
            _fs_atk_pal = bn::sprite_palette_ptr::create_new(atk_def->sprite->palette_item());
            if(_fs_attacker == 1)      { _fs_atk_pal->set_fade(bn::color(31, 6, 6), 0.35); }
            else if(_fs_attacker == 2) { _fs_atk_pal->set_fade(bn::color(6, 12, 31), 0.35); }

            _fs_atk = atk_def->sprite->create_sprite(-54, 16, sheet_frame(DIR_RIGHT, false));
            _fs_atk->set_bg_priority(0);
            _fs_atk->set_z_order(-2);
            _fs_atk->set_affine_mat(*_fs_atk_mat);
            _fs_atk->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            _fs_atk->set_palette(*_fs_atk_pal);

            _fs_vic_mat = bn::sprite_affine_mat_ptr::create();
            _fs_vic_mat->set_scale(1.5);
            _fs_vic_pal = bn::sprite_palette_ptr::create_new(vic_def->sprite->palette_item());
            if(_fs_victim == 1)      { _fs_vic_pal->set_fade(bn::color(31, 6, 6), 0.35); }
            else if(_fs_victim == 2) { _fs_vic_pal->set_fade(bn::color(6, 12, 31), 0.35); }

            _fs_vic = vic_def->sprite->create_sprite(12, 16, safe_frame(*vic_def->sprite, pick_frame(ST_HURT, -1, 0), sheet_frame(DIR_LEFT, false)));
            _fs_vic->set_bg_priority(0);
            _fs_vic->set_z_order(-1);
            _fs_vic->set_affine_mat(*_fs_vic_mat);
            _fs_vic->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            _fs_vic->set_palette(*_fs_vic_pal);

            for(int i = 0; i < 3; ++i)
            {
                _fs_beam[i] = vic_def->sprite->create_sprite(0, 16, sheet_frame(DIR_LEFT, false));
                _fs_beam[i]->set_bg_priority(0);
                _fs_beam[i]->set_z_order(-2);
                _fs_beam[i]->set_affine_mat(*_fs_atk_mat);
                _fs_beam[i]->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                _fs_beam[i]->set_visible(false);
            }

            _fs_cart_mat = bn::sprite_affine_mat_ptr::create();
            _fs_cart_mat->set_scale(1.5);
            _fs_cart = bn::sprite_items::fryingpant.create_sprite(-26, 16, 0);
            _fs_cart->set_bg_priority(0);
            _fs_cart->set_z_order(-3);
            _fs_cart->set_affine_mat(*_fs_cart_mat);
            _fs_cart->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
            _fs_cart->set_visible(false);

            _fs_spark = bn::sprite_items::hit_spark.create_sprite(12, 10, 0);
            _fs_spark->set_bg_priority(0);
            _fs_spark->set_z_order(-4);
            _fs_spark->set_visible(false);

            _fs_impact = bn::sprite_items::explosion.create_sprite(12, 10, 0);
            _fs_impact->set_bg_priority(0);
            _fs_impact->set_z_order(-4);
            _fs_impact->set_visible(false);

            text.set_center_alignment();
            text.generate(0, -58, "CHEF SWARM!", _fs_banner);
            for(bn::sprite_ptr& sp : _fs_banner) { sp.set_bg_priority(0); sp.set_z_order(-10); }
        }

        void update_dain_fs(bn::sprite_text_generator& text)
        {
            (void)text;
            const FighterDef* atk_def = fighter_def(_fs_attacker);
            const FighterDef* vic_def = fighter_def(_fs_victim);
            const int t = _fs_timer++;

            if(t <= 10) { set_flash(bn::fixed(10 - t) / 10); }
            if(t == 22) { _fs_banner.clear(); }

            _fs_bg->set_x(-(t * 5));

            if(t == 22)
            {
                events |= EV_ABSORB;
                _fs_atk_pal = bn::sprite_palette_ptr::create_new(vic_def->sprite->palette_item());
                tint_palette(*_fs_atk_pal, bn::color(31, 4, 4));
                _fs_atk = vic_def->sprite->create_sprite(-44, 16, sheet_frame(DIR_RIGHT, true));
                _fs_atk->set_bg_priority(0);
                _fs_atk->set_z_order(-2);
                _fs_atk->set_affine_mat(*_fs_atk_mat);
                _fs_atk->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                _fs_atk->set_palette(*_fs_atk_pal);

                for(int i = 0; i < 3; ++i)
                {
                    _fs_beam[i]->set_palette(*_fs_atk_pal);
                    _fs_beam[i]->set_visible(true);
                }
            }

            if(t >= 22 && t < 262)
            {
                const int dt = t - 22;
                const int strike = (dt / 10) % 4;
                const int sub = dt % 10;
                if(sub == 3) { events |= EV_SWING | EV_HIT; }

                static const int base_x[4] = { -46, 54, -30, 38 };
                static const int base_y[4] = {  16, 16, -24, -24 };
                static const int dir_of[4] = { DIR_RIGHT, DIR_LEFT, DIR_RIGHT, DIR_LEFT };

                for(int c = 0; c < 4; ++c)
                {
                    int cx = base_x[c];
                    int cy = base_y[c];
                    int pose = sheet_frame(dir_of[c], true) + ((dt / 3 + c) % 3);
                    if(c == strike)
                    {
                        const int prog = sub < 5 ? sub : (10 - sub);
                        cx = base_x[c] + (4 - base_x[c]) * prog / 5;
                        cy = base_y[c] + (16 - base_y[c]) * prog / 5;
                    }
                    bn::optional<bn::sprite_ptr>& sp = (c == 0) ? _fs_atk : _fs_beam[c - 1];
                    sp->set_tiles(vic_def->sprite->tiles_item(), pose);
                    sp->set_position(cx, cy);
                }

                const int jx = (t % 2 == 0) ? 3 : -3;
                const int jy = (t % 4 < 2) ? 2 : -2;
                _fs_vic->set_position(4 + jx, 16 + jy);
                _fs_vic_pal->set_fade((sub >= 3 && sub <= 6) ? bn::color(31, 31, 31) : bn::color(31, 8, 8), 0.55);

                _fs_spark->set_visible(sub >= 2 && sub <= 8);
                _fs_spark->set_position(4 + (strike % 2 ? 6 : -6), 10);
                _fs_spark->set_tiles(bn::sprite_items::hit_spark.tiles_item(), (sub - 2) * 3 / 7);
                return;
            }

            if(t == 262)
            {
                events |= EV_ABSORB;
                _fs_spark->set_visible(false);
                for(int i = 0; i < 3; ++i) { _fs_beam[i]->set_visible(false); }

                _fs_atk_pal = bn::sprite_palette_ptr::create_new(atk_def->sprite->palette_item());
                if(_fs_attacker == 1)      { _fs_atk_pal->set_fade(bn::color(31, 6, 6), 0.35); }
                else if(_fs_attacker == 2) { _fs_atk_pal->set_fade(bn::color(6, 12, 31), 0.35); }
                _fs_atk = atk_def->sprite->create_sprite(-26, 16, dain_hit_pan[2]);
                _fs_atk->set_bg_priority(0);
                _fs_atk->set_z_order(-2);
                _fs_atk->set_affine_mat(*_fs_atk_mat);
                _fs_atk->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                _fs_atk->set_palette(*_fs_atk_pal);
                _fs_vic->set_position(12, 16);
                _fs_vic_pal->set_fade(bn::color(0, 0, 0), 0);
                return;
            }

            int shake_x = 0, shake_y = 0;
            if(t < 285)
            {
                const int st = (t < 276) ? 0 : (t < 281 ? 1 : 2);
                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), dain_hit_pan[st]);
                _fs_atk->set_position(-24, 16);
                _fs_cart->set_visible(true);
                _fs_cart->set_position(-24, 16);
                _fs_cart->set_tiles(bn::sprite_items::fryingpant.tiles_item(), st);
                if(t == 276) { events |= EV_SWING; }
            }
            else
            {
                if(t == 285) { events |= EV_BOOM | EV_SMASH; }
                const int dt = t - 285;
                const int pwr = dt < 28 ? (7 - dt * 7 / 28) : 0;
                shake_x = (t % 2 == 0) ? pwr : -pwr;
                shake_y = (t % 4 < 2) ? pwr : -pwr;
                if(t <= 295) { set_flash(bn::fixed(295 - t) / 10); }

                _fs_atk->set_tiles(atk_def->sprite->tiles_item(), dain_hit_pan[2]);
                _fs_atk->set_position(-24 + shake_x, 16 + shake_y);
                _fs_cart->set_visible(true);
                _fs_cart->set_position(-24 + shake_x, 16 + shake_y);
                _fs_cart->set_tiles(bn::sprite_items::fryingpant.tiles_item(), 3);

                _fs_vic->set_position(12 + dt * 5 + shake_x, 16 - dt * 3 + shake_y);
                _fs_vic->set_visible(dt < 26);
                _fs_vic_pal->set_fade(bn::color(31, 31, 31), 0.75);

                _fs_impact->set_visible(dt < 20);
                _fs_impact->set_position(12 + shake_x, 12 + shake_y);
                _fs_impact->set_tiles(bn::sprite_items::explosion.tiles_item(), (dt / 5) % 4);
                _fs_bg->set_position(-(t * 5) + shake_x, shake_y);
            }

            if(t >= 312) { set_flash(bn::fixed(t - 312) / 12); }
            if(t >= 324)
            {
                unload_fs_gfx();
                _phase = PH_FS_EXIT;
            }
        }
