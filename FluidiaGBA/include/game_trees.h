#ifndef GAME_TREES_H
#define GAME_TREES_H

namespace
{
    constexpr int MAX_VISIBLE_TREES = 20;
    constexpr int TREE_ANCHOR_Y = 26;
    constexpr int TREE_TRUNK_HW = 9;
    constexpr int TREE_TRUNK_UP = 8;
    constexpr int TREE_TRUNK_DN = 4;

    class TreePool
    {
    public:
        void set_tint(bn::color col, bn::fixed intensity)
        {
            const int rgb = col.red() | (col.green() << 5) | (col.blue() << 10);
            const int amt = intensity.data();
            if(rgb == _tint_rgb && amt == _tint_amt) { return; }
            if(_pal)
            {
                _pal->set_fade(col, intensity);
                _tint_rgb = rgb;
                _tint_amt = amt;
            }
        }

        void clear()
        {
            for(Slot& s : _slots)
            {
                s.sprite.reset();
                s.tree_idx = -1;
                s.sx = -9999;
                s.sy = -9999;
            }
            if(_pal) { _pal->set_fade(bn::color(0, 0, 0), 0); _pal.reset(); }
            _last_map = -1;
            _last_cx = -9999;
            _last_cy = -9999;
            _tint_rgb = -1;
            _tint_amt = -1;
        }

        void update(int map_id, int cam_x, int cam_y)
        {
            const MapDef& m = map_def(map_id);
            const TreeDef* trees = m.trees;
            const int count = m.tree_count;
            if(!trees || count <= 0)
            {
                if(_last_map >= 0) { clear(); }
                return;
            }

            if(!_pal)
            {
                if(bn::sprite_palettes::available_colors_count() >= 32)
                {
                    _pal = bn::sprite_items::ow_tree.palette_item().create_palette();
                    _tint_rgb = -1;
                    _tint_amt = -1;
                }
                else
                {
                    return;
                }
            }

            const bool rescan = (map_id != _last_map) || cam_x != _last_cx || cam_y != _last_cy;
            if(rescan)
            {
                _last_map = map_id;
                _last_cx = cam_x;
                _last_cy = cam_y;

                for(Slot& s : _slots)
                {
                    if(s.tree_idx < 0) { continue; }
                    if(s.tree_idx >= count || !onscreen(trees[s.tree_idx], cam_x, cam_y))
                    {
                        s.sprite.reset();
                        s.tree_idx = -1;
                        s.sx = -9999;
                    }
                }

                for(int i = 0; i < count; ++i)
                {
                    const TreeDef& tr = trees[i];
                    if(!onscreen(tr, cam_x, cam_y)) { continue; }

                    if(find_slot(i) < 0)
                    {
                        const int slot_idx = free_slot();
                        if(slot_idx < 0) { break; }
                        Slot& s = _slots[slot_idx];
                        s.tree_idx = i;
                        const int t_cnt = bn::sprite_items::ow_tree.tiles_item().graphics_count();
                        const int t_kind = (t_cnt > 0 && tr.kind < t_cnt) ? tr.kind : 0;
                        s.sprite = bn::sprite_ptr::create(
                            bn::sprite_items::ow_tree.shape_size(),
                            bn::sprite_items::ow_tree.tiles_item().create_tiles(t_kind),
                            *_pal);
                        s.sprite->set_bg_priority(tr.level >= 1 ? 1 : 2);
                        s.sprite->set_z_order(-tr.y);
                        s.sx = -9999;
                    }
                }
            }

            for(Slot& s : _slots)
            {
                if(s.tree_idx >= 0 && s.sprite)
                {
                    const TreeDef& tr = trees[s.tree_idx];
                    const int nsx = tr.x - cam_x;
                    const int nsy = tr.y - TREE_ANCHOR_Y - cam_y;
                    if(nsx != s.sx || nsy != s.sy)
                    {
                        s.sx = int16_t(nsx);
                        s.sy = int16_t(nsy);
                        s.sprite->set_position(nsx, nsy);
                    }
                }
            }
        }

    private:
        struct Slot
        {
            int tree_idx = -1;
            int16_t sx = -9999, sy = -9999;
            bn::optional<bn::sprite_ptr> sprite;
        };

        Slot _slots[MAX_VISIBLE_TREES];
        bn::optional<bn::sprite_palette_ptr> _pal;
        int _last_map = -1;
        int _last_cx = -9999, _last_cy = -9999;
        int _tint_rgb = -1, _tint_amt = -1;

        static bool onscreen(const TreeDef& tr, int cam_x, int cam_y)
        {
            return abs_int(tr.x - cam_x) <= 137 &&
                   abs_int((tr.y - TREE_ANCHOR_Y) - cam_y) <= 113;
        }

        int find_slot(int tree_idx) const
        {
            for(int i = 0; i < MAX_VISIBLE_TREES; ++i)
            {
                if(_slots[i].tree_idx == tree_idx) { return i; }
            }
            return -1;
        }

        int free_slot() const
        {
            for(int i = 0; i < MAX_VISIBLE_TREES; ++i)
            {
                if(_slots[i].tree_idx < 0) { return i; }
            }
            return -1;
        }
    };

    inline bool trees_block(int map_id, int level, int cx, int cy, int nx, int ny)
    {
        const MapDef& m = map_def(map_id);
        if(!m.trees || m.tree_count <= 0) { return false; }

        const int cfy = cy + FEET;
        const int nfy = ny + FEET;
        for(int i = 0; i < m.tree_count; ++i)
        {
            const TreeDef& tr = m.trees[i];
            if(tr.level != level) { continue; }
            if(abs_int(nx - tr.x) >= (TREE_TRUNK_HW + FOOT_HW)) { continue; }
            const bool inside_now = nfy >= tr.y - TREE_TRUNK_UP && nfy <= tr.y + TREE_TRUNK_DN;
            if(!inside_now) { continue; }
            const bool was_inside = abs_int(cx - tr.x) < (TREE_TRUNK_HW + FOOT_HW) &&
                                    cfy >= tr.y - TREE_TRUNK_UP && cfy <= tr.y + TREE_TRUNK_DN;
            if(!was_inside) { return true; }
        }
        return false;
    }
}

#endif
