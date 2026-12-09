// ================================================================================================
// FLOATING DAMAGE NUMBERS: a small number pops up over whoever just lost HP, floats up, blinks and goes away.
// NOT a normal header: battle.h #includes it INSIDE class Battle. Do not include it anywhere else.
// Tweak: DNUM_LIFE (how long they stay), the colour in spawn_dmg_num (fade colour + strength), the -22 (how high above the head).
// ================================================================================================

        static constexpr int DNUM_LIFE = 44;

        void spawn_dmg_num(int fighter, int amount)
        {
            if(!_views[fighter]) { return; }
            DmgNum* slot = nullptr;
            for(DmgNum& d : _dnums) { if(d.life <= 0) { slot = &d; break; } }
            if(!slot) { slot = &_dnums[0]; }                            // all busy: reuse the first one
            slot->spr.clear();
            if(!_dnum_pal)
            {
                // _dnum_pal = bn::sprite_palette_ptr::create_new(common::variable_8x8_sprite_font.palette_item());
                _dnum_pal = bn::sprite_palette_ptr::create_new(common::variable_8x8_sprite_font.item().palette_item());
                _dnum_pal->set_fade(bn::color(31, 9, 6), bn::fixed(0.85));            // white text pushed toward red
            }
            bn::sprite_text_generator gen(common::variable_8x8_sprite_font);
            gen.set_bg_priority(0);
            gen.set_z_order(-35);
            gen.set_center_alignment();
            const bn::fixed x = _views[fighter]->sprite.x() + bn::fixed(((_dnum_seq++) % 3) - 1) * 7;
            const bn::fixed y = _views[fighter]->sprite.y() - 22;
            gen.generate(x, y, bn::to_string<5>(amount), slot->spr);
            for(bn::sprite_ptr& sp : slot->spr) { sp.set_palette(*_dnum_pal); }
            slot->life = DNUM_LIFE;
            slot->vy = 2;
        }

        void update_dmg_nums()
        {
            if(_phase == PH_SETUP || _phase == PH_OPENING || _phase == PH_READY || _phase == PH_CLOSING)
            {
                _dnum_ready = false;
                for(DmgNum& d : _dnums) { d.spr.clear(); d.life = 0; }
                return;
            }
            if(!_dnum_ready)
            {
                for(int i = 0; i < MAX_FIGHTERS; ++i) { _dnum_prev[i] = _fight.f[i].hp; }
                _dnum_ready = true;
            }
            else
            {
                for(int i = 0; i < MAX_FIGHTERS; ++i)
                {
                    const int hp = _fight.f[i].hp;
                    if(_fight.f[i].active && hp < _dnum_prev[i]) { spawn_dmg_num(i, _dnum_prev[i] - hp); }
                    _dnum_prev[i] = hp;
                }
            }
            for(DmgNum& d : _dnums)
            {
                if(d.life <= 0) { continue; }
                --d.life;
                for(bn::sprite_ptr& sp : d.spr)
                {
                    sp.set_y(sp.y() - d.vy);
                    sp.set_visible(d.life > 14 || (d.life % 4) < 2);        // blinks away at the end
                }
                d.vy = d.vy * bn::fixed(0.93);                              // it slows down as it rises
                if(d.life == 0) { d.spr.clear(); }
            }
        }
