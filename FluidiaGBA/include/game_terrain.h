#ifndef GAME_TERRAIN_H
#define GAME_TERRAIN_H

#include "bn_regular_bg_item.h"

namespace
{
    enum MetatileId : uint8_t
    {
        MT_EMPTY = 0,
        MT_GRASS = 1,
        MT_FLOWER = 2,
        MT_PATH = 3,
        MT_STONE = 4,
        MT_WATER = 5,
        MT_FENCE_FLAT = 6,
        MT_SIGN = 7,
        MT_CLIFF_WALL_L = 8,
        MT_CLIFF_WALL_M = 9,
        MT_CLIFF_WALL_R = 10,
        MT_CLIFF_SIDE_L = 11,
        MT_CLIFF_SIDE_R = 12,
        MT_CLIFF_TOP_N = 13,
        MT_CLIFF_GRASS_1 = 14,
        MT_CLIFF_GRASS_2 = 15,
        MT_CLIFF_GRASS_3 = 16,
        MT_STAIRS_0_1 = 17,
        MT_STAIRS_1_2 = 18,
        MT_STAIRS_2_3 = 19,
        MT_RAMP_E_0_1 = 20,
        MT_RAMP_W_0_1 = 21,
        MT_RAMP_E_1_2 = 22,
        MT_RAMP_W_1_2 = 23,
        MT_BRIDGE_L = 24,
        MT_BRIDGE_M = 25,
        MT_BRIDGE_R = 26,
        MT_BRIDGE_SHADE = 27,
        MT_RAMP_E_2_3 = 28,
        MT_RAMP_W_2_3 = 29,
        MT_WARP_PAD = 30,
        MT_CLIFF_PATH_1 = 31,
        MT_ROOF_TL = 32,
        MT_ROOF_TM = 33,
        MT_ROOF_TR = 34,
        MT_ROOF_CHIM = 35,
        MT_ROOF_BL = 36,
        MT_ROOF_BM = 37,
        MT_ROOF_BR = 38,
        MT_ROOF_WIN = 39,
        MT_HOUSE_WL = 40,
        MT_HOUSE_DOOR = 41,
        MT_HOUSE_WR = 42,
        MT_HOUSE_TRIM = 43,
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
            case MT_EMPTY: return { TK_SOLID, 0 };
            case MT_GRASS: return { TK_FLAT, 0 };
            case MT_FLOWER: return { TK_FLAT, 0 };
            case MT_PATH: return { TK_FLAT, 0 };
            case MT_STONE: return { TK_FLAT, 0 };
            case MT_WATER: return { TK_SOLID, 0 };
            case MT_FENCE_FLAT: return { TK_SOLID, 0 };
            case MT_SIGN: return { TK_SOLID, 0 };
            case MT_CLIFF_WALL_L: return { TK_SOLID, 0 };
            case MT_CLIFF_WALL_M: return { TK_SOLID, 0 };
            case MT_CLIFF_WALL_R: return { TK_SOLID, 0 };
            case MT_CLIFF_SIDE_L: return { TK_SOLID, 0 };
            case MT_CLIFF_SIDE_R: return { TK_SOLID, 0 };
            case MT_CLIFF_TOP_N: return { TK_SOLID, 0 };
            case MT_CLIFF_GRASS_1: return { TK_FLAT, 1 };
            case MT_CLIFF_GRASS_2: return { TK_FLAT, 2 };
            case MT_CLIFF_GRASS_3: return { TK_FLAT, 3 };
            case MT_STAIRS_0_1: return { TK_STAIRS, 0 };
            case MT_STAIRS_1_2: return { TK_STAIRS, 1 };
            case MT_STAIRS_2_3: return { TK_STAIRS, 2 };
            case MT_RAMP_E_0_1: return { TK_STAIRS, 0 };
            case MT_RAMP_W_0_1: return { TK_STAIRS, 0 };
            case MT_RAMP_E_1_2: return { TK_STAIRS, 1 };
            case MT_RAMP_W_1_2: return { TK_STAIRS, 1 };
            case MT_BRIDGE_L: return { TK_BRIDGE, 1 };
            case MT_BRIDGE_M: return { TK_BRIDGE, 1 };
            case MT_BRIDGE_R: return { TK_BRIDGE, 1 };
            case MT_BRIDGE_SHADE: return { TK_FLAT, 0 };
            case MT_RAMP_E_2_3: return { TK_STAIRS, 2 };
            case MT_RAMP_W_2_3: return { TK_STAIRS, 2 };
            case MT_WARP_PAD: return { TK_FLAT, 0 };
            case MT_CLIFF_PATH_1: return { TK_FLAT, 1 };
            case MT_ROOF_TL: return { TK_ROOF, 0 };
            case MT_ROOF_TM: return { TK_ROOF, 0 };
            case MT_ROOF_TR: return { TK_ROOF, 0 };
            case MT_ROOF_CHIM: return { TK_ROOF, 0 };
            case MT_ROOF_BL: return { TK_SOLID, 0 };
            case MT_ROOF_BM: return { TK_SOLID, 0 };
            case MT_ROOF_BR: return { TK_SOLID, 0 };
            case MT_ROOF_WIN: return { TK_SOLID, 0 };
            case MT_HOUSE_WL: return { TK_SOLID, 0 };
            case MT_HOUSE_DOOR: return { TK_FLAT, 0 };
            case MT_HOUSE_WR: return { TK_SOLID, 0 };
            case MT_HOUSE_TRIM: return { TK_SOLID, 0 };
            default: return { TK_SOLID, 0 };
        }
    }

    struct TileMapDef
    {
        const bn::regular_bg_item* tileset;
        const uint8_t* ground;
        const uint8_t* over;
        int tiles_w;
        int tiles_h;
        const uint8_t* elev = nullptr; // low nibble: 0..3=flat, 4=solid, 5..7=stairs; high nibble: bridge lvl (0=none, 1..3)
    };

    struct TreeDef
    {
        int16_t x;
        int16_t y;
        uint8_t kind;
        uint8_t level;
    };

    inline void tm_cell_info(const TileMapDef& tm, int idx, uint8_t& g_kind, uint8_t& g_lvl, uint8_t& b_lvl)
    {
        if(tm.elev)
        {
            const uint8_t e = tm.elev[idx];
            b_lvl = (e >> 4) & 0xF;
            const uint8_t lo = e & 0xF;
            if(lo <= 3)      { g_kind = TK_FLAT;   g_lvl = lo; }
            else if(lo == 4) { g_kind = TK_SOLID;  g_lvl = 0; }
            else if(lo <= 7) { g_kind = TK_STAIRS; g_lvl = lo - 5; }
            else             { g_kind = TK_SOLID;  g_lvl = 0; }
        }
        else
        {
            const MetatileInfo g = metatile_info(tm.ground[idx]);
            const MetatileInfo o = metatile_info(tm.over[idx]);
            g_kind = g.kind;
            g_lvl  = g.level;
            b_lvl  = (o.kind == TK_BRIDGE) ? o.level : 0;
        }
    }

    inline bool tm_point_ok(const TileMapDef& tm, int cur_level, const MetatileInfo& cur_g, int px, int py)
    {
        if(px < 0 || py < 0 || px >= tm.tiles_w * T || py >= tm.tiles_h * T) { return false; }
        const int idx = (py / T) * tm.tiles_w + (px / T);
        uint8_t g_kind = 0, g_lvl = 0, b_lvl = 0;
        tm_cell_info(tm, idx, g_kind, g_lvl, b_lvl);

        if(b_lvl > 0)
        {
            if(cur_level == b_lvl) { return true; }
            if(cur_level > b_lvl)  { return false; }
        }

        if(g_kind == TK_SOLID) { return false; }

        if(g_kind == TK_STAIRS)
        {
            return cur_level == g_lvl || cur_level == g_lvl + 1;
        }

        if(g_lvl == cur_level) { return true; }

        if(cur_g.kind == TK_STAIRS && (g_lvl == cur_g.level || g_lvl == cur_g.level + 1))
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
            uint8_t gk = 0, gl = 0, bl = 0;
            tm_cell_info(tm, (fy / T) * tm.tiles_w + (fx / T), gk, gl, bl);
            cur_g = { gk, gl };
        }

        const int nfy = ny + FEET;
        return tm_point_ok(tm, cur_level, cur_g, nx - FOOT_HW, nfy) &&
               tm_point_ok(tm, cur_level, cur_g, nx + FOOT_HW, nfy);
    }

    inline int tm_resolve_level(const TileMapDef& tm, int cur_level, int px, int py_feet)
    {
        if(px < 0 || py_feet < 0 || px >= tm.tiles_w * T || py_feet >= tm.tiles_h * T) { return cur_level; }
        const int idx = (py_feet / T) * tm.tiles_w + (px / T);
        uint8_t g_kind = 0, g_lvl = 0, b_lvl = 0;
        tm_cell_info(tm, idx, g_kind, g_lvl, b_lvl);

        if(b_lvl > 0 && cur_level == b_lvl) { return b_lvl; }
        if(g_kind == TK_FLAT) { return g_lvl; }
        return cur_level;
    }

    inline int tm_default_level(const TileMapDef& tm, int px, int py_feet)
    {
        if(px < 0 || py_feet < 0 || px >= tm.tiles_w * T || py_feet >= tm.tiles_h * T) { return 0; }
        const int idx = (py_feet / T) * tm.tiles_w + (px / T);
        uint8_t g_kind = 0, g_lvl = 0, b_lvl = 0;
        tm_cell_info(tm, idx, g_kind, g_lvl, b_lvl);

        if(g_kind == TK_FLAT || g_kind == TK_STAIRS) { return g_lvl; }
        if(b_lvl > 0) { return b_lvl; }
        return 0;
    }

    inline int tm_bg_priority(const TileMapDef& tm, int px, int py_feet, int cur_level)
    {
        // Check feet tile and 12px above feet so sprite body passing under a higher bridge stays behind `over` (prio 1)
        for(int dy = 0; dy <= 12; dy += 12)
        {
            const int py = py_feet - dy;
            if(px >= 0 && py >= 0 && px < tm.tiles_w * T && py < tm.tiles_h * T)
            {
                const int idx = (py / T) * tm.tiles_w + (px / T);
                uint8_t gk = 0, gl = 0, bl = 0;
                tm_cell_info(tm, idx, gk, gl, bl);
                if(bl > 0 && cur_level < bl) { return 2; }
            }
        }
        return cur_level >= 1 ? 1 : 2;
    }
}

#endif
