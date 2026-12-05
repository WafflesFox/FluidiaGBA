// ================================================================================================
// Impact frames for heavy physical hits (runs right after draw() in Battle::update())
//
// NOT a normal header: these are member functions of `class Battle` (battle.h), and battle.h #includes
// this file INSIDE the class body. Do not include it anywhere else.
// ================================================================================================

        void impact_reset_palettes()
        {
            if(_phase == PH_FIGHT && _fs_flash == 0)
            {
                bn::sprite_palettes::set_fade(bn::color(0, 0, 0), 0);
            }
            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                if(!_views[i] || !_views[i]->pal) { continue; }
                if(_views[i]->tint_mode == 1)      { _views[i]->pal->set_fade(bn::color(31, 6, 6), bn::fixed(0.35)); }
                else if(_views[i]->tint_mode == 2) { _views[i]->pal->set_fade(bn::color(6, 12, 31), bn::fixed(0.35)); }
                else if(_views[i]->tint_mode == 4) { _views[i]->pal->set_fade(bn::color(0, 0, 0), 0); }
            }
        }

        void impact_post_draw()
        {
            if(_phase != PH_FIGHT)
            {
                _impact_timer = 0;
                if(_impact_live)
                {
                    _impact_live = false;
                    impact_reset_palettes();
                }
                return;
            }

            if(_impact_timer <= 0)
            {
                if(_impact_live)
                {
                    _impact_live = false;
                    impact_reset_palettes();
                }
                return;
            }

            const bool dark_phase = (_impact_timer % 2) == 1;
            const bn::color bg_col = dark_phase ? bn::color(0, 0, 0) : bn::color(31, 31, 31);
            const bn::color fg_col = dark_phase ? bn::color(31, 31, 31) : bn::color(0, 0, 0);
            const bn::fixed bg_amt = dark_phase ? bn::fixed(0.95) : bn::fixed(0.90);

            bn::bg_palettes::set_fade(bg_col, bg_amt);
            bn::sprite_palettes::set_fade(bg_col, bg_amt);

            for(int i = 0; i < MAX_FIGHTERS; ++i)
            {
                if(_views[i] && _views[i]->pal)
                {
                    _views[i]->pal->set_fade(fg_col, bn::fixed(0.95));
                }
            }

            _impact_live = true;
            --_impact_timer;
        }