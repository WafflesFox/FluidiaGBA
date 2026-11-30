#ifndef GAME_TERRAIN_H
#define GAME_TERRAIN_H

#include "bn_regular_bg_item.h"

namespace
{
    enum MetatileId : uint8_t
    {
        MT_EMPTY = 0,
        MT_GRASS,
        MT_GRASS_FLOWER,
        MT_PATH,
        MT_PATH_STONE,
        MT_WATER,
        MT_FENCE_H,
        MT_SIGN,

        MT_CLIFF_WALL_L = 8,
        MT_CLIFF_WALL_M,
        MT_CLIFF_WALL_R,
        MT_CLIFF_SIDE_L,
        MT_CLIFF_SIDE_R,
        MT_CLIFF_TOP_N,
        MT_CLIFF_GRASS_1,
        MT_CLIFF_GRASS_2,

        MT_CLIFF_GRASS_3 = 16,
        MT_STAIRS_01,
        MT_STAIRS_12,
        MT_STAIRS_23,
        MT_RAMP_E_01,
        MT_RAMP_W_01,
        MT_RAMP_E_12,
        MT_RAMP_W_12,

        MT_BRIDGE_L = 24,
        MT_BRIDGE_M,
        MT_BRIDGE_R,
        MT_BRIDGE_SHADE,
        MT_RAMP_E_23,
        MT_RAMP_W_23,
        MT_WARP_PAD,
        MT_CLIFF_PATH_1,

        MT_ROOF_TL = 32,
        MT_ROOF_TM,
        MT_ROOF_TR,
        MT_ROOF_CHIM,
        MT_ROOF_BL,
        MT_ROOF_BM,
        MT_ROOF_BR,
        MT_ROOF_WIN,
        MT_HOUSE_WL,
        MT_HOUSE_DOOR,
        MT_HOUSE_WR,
        MT_HOUSE_TRIM,
    };

    enum TileKind : uint8_t
    {
        TK_SOLID = 0,
        TK_FLAT,
        TK_STAIRS,
        TK_BRIDGE,
        TK_ROOF,
    };

    struct MetatileInfo
    {
        uint8_t kind;
        uint8_t level;
    };

    constexpr MetatileInfo metatile_info(uint8_t id)
    {
        switch(id)
        {
            case MT_EMPTY:
                return { TK_SOLID, 0 };

            case MT_GRASS:
            case MT_GRASS_FLOWER:
            case MT_PATH:
            case MT_PATH_STONE:
            case MT_BRIDGE_SHADE:
            case MT_WARP_PAD:
            case MT_HOUSE_DOOR:
                return { TK_FLAT, 0 };

            case MT_CLIFF_GRASS_1:
            case MT_CLIFF_PATH_1:
                return { TK_FLAT, 1 };

            case MT_CLIFF_GRASS_2:
                return { TK_FLAT, 2 };

            case MT_CLIFF_GRASS_3:
                return { TK_FLAT, 3 };

            case MT_STAIRS_01:
            case MT_RAMP_E_01:
            case MT_RAMP_W_01:
                return { TK_STAIRS, 0 };

            case MT_STAIRS_12:
            case MT_RAMP_E_12:
            case MT_RAMP_W_12:
                return { TK_STAIRS, 1 };

            case MT_STAIRS_23:
            case MT_RAMP_E_23:
            case MT_RAMP_W_23:
                return { TK_STAIRS, 2 };

            case MT_BRIDGE_L:
            case MT_BRIDGE_M:
            case MT_BRIDGE_R:
                return { TK_BRIDGE, 1 };

            case MT_ROOF_TL:
            case MT_ROOF_TM:
            case MT_ROOF_TR:
            case MT_ROOF_CHIM:
                return { TK_ROOF, 0 };

            default:
                return { TK_SOLID, 0 };
        }
    }

    struct TileMapDef
    {
        const bn::regular_bg_item* tileset;
        const uint8_t* ground;
        const uint8_t* over;
        int tiles_w;
        int tiles_h;
    };

    struct TreeDef
    {
        int16_t x;
        int16_t y;
        uint8_t kind;
        uint8_t level;
    };

    inline bool tm_point_ok(const TileMapDef& tm, int cur_level, const MetatileInfo& cur_g, int px, int py)
    {
        if(px < 0 || py < 0 || px >= tm.tiles_w * T || py >= tm.tiles_h * T) { return false; }
        const int idx = (py / T) * tm.tiles_w + (px / T);
        const MetatileInfo o = metatile_info(tm.over[idx]);
        const MetatileInfo g = metatile_info(tm.ground[idx]);

        if(o.kind == TK_BRIDGE)
        {
            if(cur_level == o.level) { return true; }
            if(cur_level > o.level)  { return false; }
        }

        if(g.kind == TK_SOLID) { return false; }

        if(g.kind == TK_STAIRS)
        {
            return cur_level == g.level || cur_level == g.level + 1;
        }

        if(g.level == cur_level) { return true; }

        if(cur_g.kind == TK_STAIRS && (g.level == cur_g.level || g.level == cur_g.level + 1))
        {
            return true;
        }

        return false;
    }

    inline bool tm_can_step(const TileMapDef& tm, int cur_level, int cx, int cy, int nx, int ny)
    {
        const int fx = cx;
        const int fy = cy + FEET;
        MetatileInfo cur_g = { TK_SOLID, uint8_t(cur_level) };
        if(fx >= 0 && fy >= 0 && fx < tm.tiles_w * T && fy < tm.tiles_h * T)
        {
            cur_g = metatile_info(tm.ground[(fy / T) * tm.tiles_w + (fx / T)]);
        }

        const int nfy = ny + FEET;
        return tm_point_ok(tm, cur_level, cur_g, nx - FOOT_HW, nfy) &&
               tm_point_ok(tm, cur_level, cur_g, nx + FOOT_HW, nfy);
    }

    inline int tm_resolve_level(const TileMapDef& tm, int cur_level, int px, int py_feet)
    {
        if(px < 0 || py_feet < 0 || px >= tm.tiles_w * T || py_feet >= tm.tiles_h * T) { return cur_level; }
        const int idx = (py_feet / T) * tm.tiles_w + (px / T);
        const MetatileInfo o = metatile_info(tm.over[idx]);
        if(o.kind == TK_BRIDGE && cur_level == o.level) { return o.level; }

        const MetatileInfo g = metatile_info(tm.ground[idx]);
        if(g.kind == TK_FLAT) { return g.level; }
        return cur_level;
    }

    inline int tm_default_level(const TileMapDef& tm, int px, int py_feet)
    {
        if(px < 0 || py_feet < 0 || px >= tm.tiles_w * T || py_feet >= tm.tiles_h * T) { return 0; }
        const int idx = (py_feet / T) * tm.tiles_w + (px / T);
        const MetatileInfo g = metatile_info(tm.ground[idx]);
        if(g.kind == TK_FLAT || g.kind == TK_STAIRS) { return g.level; }
        return 0;
    }
}

#endif
