// ================================================================================================
// Comic-book pure B&W impact frames (0 gray, normal -> inverted -> color) + floating damage numbers
//
// NOT a normal header: these are member functions of `class Battle` (battle.h), and battle.h #includes
// this file INSIDE the class body. Do not include it anywhere else.
// ================================================================================================

        void spawn_dmg_popup(int fighter_idx, int dmg)
        {
            if(dmg <= 0 || fighter_idx < 0 || fighter_idx >= MAX_FIGHTERS || !_fight.f[fighter_idx].active) { return; }
            if(_ko_overlay_hidden) { return; }

            int slot = 0;
            for(int k = 0; k < MAX_DMG_POPUPS; ++k)
            {
                if(!_dmg_popups[k].active) { slot = k; break; }
                if(_dmg_popups[k].age > _dmg_popups[slot].age) { slot = k; }
            }

            static constexpr int jx[6] = { -10, 10, -5, 14, -14, 5 };
            static constexpr int jy[6] = { -2, -6, 2, -4, 0, -8 };
            const int s_id = _dmg_seq++ % 6;

            const Fighter& f = _fight.f[fighter_idx];
            DmgPopup& p = _dmg_popups[slot];
            p.active = true;
            p.age = 0;
            p.life = 44;
            p.wx16 = f.x16 + jx[s_id] * FP;
            p.wy16 = f.y16 - (f.stats->body_h + 6 - jy[s_id]) * FP;
            p.vx = (jx[s_id] >= 0 ? 1 : -1) * 3;
            p.vy = -fp(1.05);
            p.sprites.clear();

            char num[8];
            format_int(dmg, num);
            bn::sprite_text_generator gen(common::variable_8x8_sprite_font);
            gen.set_bg_priority(0);
            gen.set_z_order(-18);
            gen.set_center_alignment();
            gen.generate(0, 0, num, p.sprites);
            for(bn::sprite_ptr& sp : p.sprites)
            {
                sp.set_bg_priority(0);
                sp.set_z_order(-18);
            }
        }

        void update_dmg_popups(bn::fixed cam)
        {
            for(int k = 0; k < MAX_DMG_POPUPS; ++k)
            {
                DmgPopup& p = _dmg_popups[k];
                if(!p.active) { continue; }
                if(++p.age >= p.life)
                {
                    p.sprites.clear();
                    p.active = false;
                    continue;
                }
                p.wx16 += p.vx;
                p.wy16 += p.vy;
                if(p.vy < -2) { p.vy += 2; }
                else          { p.vy = -1; }
                if(p.age % 3 == 0 && p.vx != 0) { p.vx -= (p.vx > 0 ? 1 : -1); }

                const bn::fixed sx = bn::fixed(p.wx16 / FP) - cam;
                const bn::fixed sy = bn::fixed(p.wy16 / FP) - 80;
                const bool vis = !_ko_overlay_hidden && (p.age < p.life - 10 || (p.age % 2 == 0));
                const int n = p.sprites.size();
                for(int i = 0; i < n; ++i)
                {
                    const bn::fixed ox = bn::fixed(i * 6) - bn::fixed((n - 1) * 3);
                    p.sprites[i].set_visible(vis);
                    p.sprites[i].set_position(sx + ox, sy);
                }
            }
        }

        static int color_lum(const bn::color& c)
        {
            return (c.red() * 77 + c.green() * 150 + c.blue() * 29) >> 8;
        }

        void capture_bg_pal(const bn::bg_palette_ptr& p)
        {
            for(int j = 0; j < _imp_bg_count; ++j)
            {
                if(_imp_bg_pal[j] && *_imp_bg_pal[j] == p) { return; }
            }
            if(_imp_bg_count >= MAX_IMP_BG) { return; }

            const int slot = _imp_bg_count++;
            _imp_bg_pal[slot] = p;
            const bn::span<const bn::color> cols = p.colors();
            const int n = cols.size() <= 256 ? cols.size() : 256;
            _imp_bg_len[slot] = n;
            int min_l = 31, max_l = 0;
            for(int i = 0; i < n; ++i)
            {
                _imp_bg_saved[slot][i] = cols[i];
                if(i > 0)
                {
                    const int l = color_lum(cols[i]);
                    if(l < min_l) { min_l = l; }
                    if(l > max_l) { max_l = l; }
                }
            }
            int thr = (min_l + max_l) / 2;
            if(thr < 8) { thr = 8; } else if(thr > 22) { thr = 22; }
            _imp_bg_thresh[slot] = thr;
        }

        void capture_spr_pal(const bn::sprite_palette_ptr& p)
        {
            for(int j = 0; j < _imp_spr_count; ++j)
            {
                if(_imp_spr_pal[j] && *_imp_spr_pal[j] == p) { return; }
            }
            if(_imp_spr_count >= MAX_IMP_SPR) { return; }

            const int slot = _imp_spr_count++;
            _imp_spr_pal[slot] = p;
            const bn::span<const bn::color> cols = p.colors();
            const int n = cols.size() <= 16 ? cols.size() : 16;
            _imp_spr_len[slot] = n;
            int min_l = 31, max_l = 0;
            for(int i = 0; i < n; ++i)
            {
                _imp_spr_saved[slot][i] = cols[i];
                if(i > 0)
                {
                    const int l = color_lum(cols[i]);
                    if(l < min_l) { min_l = l; }
                    if(l > max_l) { max_l = l; }
                }
            }
            int thr = (min_l + max_l) / 2;
            if(thr < 7) { thr = 7; } else if(thr > 23) { thr = 23; }
            _imp_spr_thresh[slot] = thr;
        }

        void capture_active_palettes()
        {
            for(int i = 0; i < 3; ++i)
            {
                if(_bgs[i]) { capture_bg_pal(_bgs[i]->palette()); }
            }
            if(_floor_bg) { capture_bg_pal(_floor_bg->palette()); }

            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                if(!_views[i]) { continue; }
                if(_views[i]->pal) { capture_spr_pal(*_views[i]->pal); }
                else               { capture_spr_pal(_views[i]->sprite.palette()); }
                if(_views[i]->sword)    { capture_spr_pal(_views[i]->sword->palette()); }
                if(_views[i]->slash_fx) { capture_spr_pal(_views[i]->slash_fx->palette()); }
                if(_views[i]->jet)      { capture_spr_pal(_views[i]->jet->palette()); }
                if(_views[i]->held)     { capture_spr_pal(_views[i]->held->palette()); }
                if(_views[i]->pig)      { capture_spr_pal(_views[i]->pig->palette()); }
                if(_views[i]->shield)   { capture_spr_pal(_views[i]->shield->palette()); }
                for(int k = 0; k < 2; ++k)
                {
                    if(_views[i]->swipes[k]) { capture_spr_pal(_views[i]->swipes[k]->palette()); }
                }
                if(!_views[i]->name.empty()) { capture_spr_pal(_views[i]->name[0].palette()); }
                capture_spr_pal(_views[i]->hp_back.palette());
                capture_spr_pal(_views[i]->hp_fill.palette());
            }
            if(!_floor.empty())  { capture_spr_pal(_floor[0].palette()); }
            if(!_pieces.empty()) { capture_spr_pal(_pieces[0].sprite.palette()); }
            for(int k = 0; k < MAX_PROJECTILES; ++k)
            {
                if(_proj[k]) { capture_spr_pal(_proj[k]->palette()); }
                if(!_label[k].empty()) { capture_spr_pal(_label[k][0].palette()); }
            }
            for(int k = 0; k < MAX_EFFECTS; ++k)
            {
                if(_fx[k]) { capture_spr_pal(_fx[k]->palette()); }
            }
            for(int k = 0; k < MAX_DMG_POPUPS; ++k)
            {
                if(_dmg_popups[k].active && !_dmg_popups[k].sprites.empty())
                {
                    capture_spr_pal(_dmg_popups[k].sprites[0].palette());
                }
            }
            if(_bystander) { capture_spr_pal(_bystander->palette()); }
            for(int k = 0; k < 3; ++k)
            {
                if(_impact_spr[k]) { capture_spr_pal(_impact_spr[k]->palette()); }
            }
        }

        void apply_bw_palettes(bool invert)
        {
            const bn::color blk(0, 0, 0);
            const bn::color wht(31, 31, 31);

            bn::bg_palettes::set_fade(blk, 0);
            bn::sprite_palettes::set_fade(blk, 0);
            const bool sky_wht = color_lum(_saved_bg_trans) >= 12;
            bn::bg_palettes::set_transparent_color((sky_wht ^ invert) ? wht : blk);

            for(int j = 0; j < _imp_bg_count; ++j)
            {
                if(!_imp_bg_pal[j]) { continue; }
                const int thr = _imp_bg_thresh[j];
                const int n = _imp_bg_len[j];
                for(int i = 1; i < n; ++i)
                {
                    const bool is_w = (color_lum(_imp_bg_saved[j][i]) >= thr) ^ invert;
                    _imp_bg_pal[j]->set_color(i, is_w ? wht : blk);
                }
            }

            for(int j = 0; j < _imp_spr_count; ++j)
            {
                if(!_imp_spr_pal[j]) { continue; }
                const int thr = _imp_spr_thresh[j];
                const int n = _imp_spr_len[j];
                for(int i = 1; i < n; ++i)
                {
                    const bool is_w = (color_lum(_imp_spr_saved[j][i]) >= thr) ^ invert;
                    _imp_spr_pal[j]->set_color(i, is_w ? wht : blk);
                }
            }

            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                if(_views[i] && _views[i]->pal) { _views[i]->pal->set_fade(blk, 0); }
            }
            if(_impact_pal) { _impact_pal->set_fade(blk, 0); }
        }

        void impact_clear_sprites()
        {
            for(int k = 0; k < 3; ++k) { _impact_spr[k].reset(); }
            for(int k = 0; k < 2; ++k) { _impact_mat[k].reset(); }
            _impact_pal.reset();
        }

        void impact_reset_palettes()
        {
            bn::bg_palettes::set_transparent_color(_saved_bg_trans);
            for(int j = 0; j < _imp_bg_count; ++j)
            {
                if(_imp_bg_pal[j])
                {
                    for(int i = 1; i < _imp_bg_len[j]; ++i) { _imp_bg_pal[j]->set_color(i, _imp_bg_saved[j][i]); }
                    _imp_bg_pal[j].reset();
                }
            }
            _imp_bg_count = 0;

            for(int j = 0; j < _imp_spr_count; ++j)
            {
                if(_imp_spr_pal[j])
                {
                    for(int i = 1; i < _imp_spr_len[j]; ++i) { _imp_spr_pal[j]->set_color(i, _imp_spr_saved[j][i]); }
                    _imp_spr_pal[j].reset();
                }
            }
            _imp_spr_count = 0;

            if(_phase == PH_FIGHT && _fs_flash == 0)
            {
                bn::sprite_palettes::set_fade(bn::color(0, 0, 0), 0);
                if(_tod == 1)      { bn::bg_palettes::set_fade(bn::color(18, 7, 4), bn::fixed(0.28)); }
                else if(_tod == 2) { bn::bg_palettes::set_fade(bn::color(1, 3, 12), bn::fixed(0.50)); }
                else               { bn::bg_palettes::set_fade(bn::color(0, 0, 0), 0); }
            }
            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                if(!_views[i] || !_views[i]->pal) { continue; }
                if(_views[i]->tint_mode == 1)      { _views[i]->pal->set_fade(bn::color(31, 6, 6), bn::fixed(0.35)); }
                else if(_views[i]->tint_mode == 2) { _views[i]->pal->set_fade(bn::color(6, 12, 31), bn::fixed(0.35)); }
                else                               { _views[i]->pal->set_fade(bn::color(0, 0, 0), 0); }
            }
        }

        void impact_force_restore()
        {
            impact_clear_sprites();
            if(_impact_live)
            {
                _impact_live = false;
                impact_reset_palettes();
            }
        }

        void impact_post_draw()
        {
            if(_phase != PH_FIGHT || _impact_timer <= 0)
            {
                _impact_timer = 0;
                if(_impact_live)
                {
                    _impact_live = false;
                    impact_clear_sprites();
                    impact_reset_palettes();
                }
                return;
            }

            if(!_impact_live)
            {
                _saved_bg_trans = bn::bg_palettes::transparent_color().value_or(bn::color(10, 20, 31));
                _imp_bg_count = 0;
                _imp_spr_count = 0;
            }

            const int step = IMPACT_FRAMES - _impact_timer;
            const bool invert = (step >= (IMPACT_FRAMES + 1) / 2);

            if(!_impact_mat[0]) { _impact_mat[0] = bn::sprite_affine_mat_ptr::create(); }
            if(!_impact_mat[1]) { _impact_mat[1] = bn::sprite_affine_mat_ptr::create(); }
            if(!_impact_pal && bn::sprite_palettes::available_colors_count() >= 16)
            {
                _impact_pal = bn::sprite_palette_ptr::create_new(bn::sprite_items::comic_impact.palette_item());
            }

            _impact_mat[0]->set_scale(invert ? bn::fixed(2.4) : bn::fixed(2.0));
            _impact_mat[1]->set_scale(2);

            const int bfr = invert ? 1 : 0;
            int bx = _impact_x - _cam_x.integer() - _shake.integer();
            int by = _impact_y - 80;
            if(bx < -104) { bx = -104; } else if(bx > 104) { bx = 104; }
            if(by < -64)  { by = -64;  } else if(by > 64)  { by = 64;  }

            if(!_impact_spr[0])
            {
                _impact_spr[0] = bn::sprite_items::comic_impact.create_sprite(bx, by, bfr);
                _impact_spr[0]->set_bg_priority(0);
                _impact_spr[0]->set_z_order(3);
                _impact_spr[0]->set_affine_mat(*_impact_mat[0]);
                _impact_spr[0]->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                if(_impact_pal) { _impact_spr[0]->set_palette(*_impact_pal); }
            }
            else
            {
                _impact_spr[0]->set_tiles(bn::sprite_items::comic_impact.tiles_item(), bfr);
                _impact_spr[0]->set_position(bx, by);
            }

            for(int k = 1; k <= 2; ++k)
            {
                const int sx = (k == 1) ? -58 : 58;
                const int sy = invert ? 4 : -4;
                if(!_impact_spr[k])
                {
                    _impact_spr[k] = bn::sprite_items::comic_impact.create_sprite(sx, sy, 2);
                    _impact_spr[k]->set_bg_priority(0);
                    _impact_spr[k]->set_z_order(4);
                    _impact_spr[k]->set_affine_mat(*_impact_mat[1]);
                    _impact_spr[k]->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                    if(_impact_pal) { _impact_spr[k]->set_palette(*_impact_pal); }
                }
                else
                {
                    _impact_spr[k]->set_position(sx, sy);
                }
            }

            capture_active_palettes();
            apply_bw_palettes(invert);

            _impact_live = true;
            --_impact_timer;
        }
