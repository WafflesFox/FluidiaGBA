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
            if(!_pal)
            {
                for(Slot& s : _slots)
                {
                    if(s.sprite) { _pal = s.sprite->palette(); break; }
                }
            }
            if(_pal) { _pal->set_fade(col, intensity); }
        }

        void clear()
        {
            if(_pal) { _pal->set_fade(bn::color(0, 0, 0), 0); _pal.reset(); }
            for(Slot& s : _slots)
            {
                s.sprite.reset();
                s.tree_idx = -1;
            }
        }

        void update(int map_id, int cam_x, int cam_y)
        {
            const MapDef& m = map_def(map_id);
            const TreeDef* trees = m.trees;
            const int count = m.tree_count;
            if(!trees || count <= 0)
            {
                clear();
                return;
            }

            for(Slot& s : _slots)
            {
                if(s.tree_idx < 0) { continue; }
                if(s.tree_idx >= count || !onscreen(trees[s.tree_idx], cam_x, cam_y))
                {
                    s.sprite.reset();
                    s.tree_idx = -1;
                }
            }

            for(int i = 0; i < count; ++i)
            {
                const TreeDef& tr = trees[i];
                if(!onscreen(tr, cam_x, cam_y)) { continue; }

                int slot_idx = find_slot(i);
                if(slot_idx < 0)
                {
                    slot_idx = free_slot();
                    if(slot_idx < 0) { break; }
                    Slot& s = _slots[slot_idx];
                    s.tree_idx = i;
                    s.sprite = bn::sprite_items::ow_tree.create_sprite(0, 0, tr.kind);
                    s.sprite->set_bg_priority(tr.level >= 1 ? 1 : 2);
                    s.sprite->set_z_order(-tr.y);
                }
            }

            for(Slot& s : _slots)
            {
                if(s.tree_idx >= 0 && s.sprite)
                {
                    const TreeDef& tr = trees[s.tree_idx];
                    s.sprite->set_position(tr.x - cam_x, tr.y - TREE_ANCHOR_Y - cam_y);
                }
            }
        }

    private:
        struct Slot
        {
            int tree_idx = -1;
            bn::optional<bn::sprite_ptr> sprite;
        };

        Slot _slots[MAX_VISIBLE_TREES];
        bn::optional<bn::sprite_palette_ptr> _pal;

        static bool onscreen(const TreeDef& tr, int cam_x, int cam_y)
        {
            return abs_int(tr.x - cam_x) <= 144 &&
                   tr.y >= cam_y - 96 &&
                   tr.y <= cam_y + 144;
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
            const bool inside_now = abs_int(nx - tr.x) < (TREE_TRUNK_HW + FOOT_HW) &&
                                    nfy >= tr.y - TREE_TRUNK_UP && nfy <= tr.y + TREE_TRUNK_DN;
            if(!inside_now) { continue; }
            const bool was_inside = abs_int(cx - tr.x) < (TREE_TRUNK_HW + FOOT_HW) &&
                                    cfy >= tr.y - TREE_TRUNK_UP && cfy <= tr.y + TREE_TRUNK_DN;
            if(!was_inside) { return true; }
        }
        return false;
    }
}

#endif
