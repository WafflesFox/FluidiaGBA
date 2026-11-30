#ifndef WORLD_MAP_H
#define WORLD_MAP_H

#include "bn_regular_bg_items_ow_tileset.h"

namespace world
{
    constexpr int tile_size = 16;
    constexpr int tiles_w = 64;
    constexpr int tiles_h = 64;
    constexpr int pixel_w = tiles_w * tile_size;
    constexpr int pixel_h = tiles_h * tile_size;

    struct WorldMapData
    {
        uint8_t ground[tiles_w * tiles_h] = {};
        uint8_t over[tiles_w * tiles_h]   = {};
    };

    constexpr WorldMapData build_world_map()
    {
        WorldMapData d = {};

        auto set_g = [&](int x, int y, uint8_t mt)
        {
            if(x >= 0 && x < tiles_w && y >= 0 && y < tiles_h) { d.ground[y * tiles_w + x] = mt; }
        };
        auto set_o = [&](int x, int y, uint8_t mt)
        {
            if(x >= 0 && x < tiles_w && y >= 0 && y < tiles_h) { d.over[y * tiles_w + x] = mt; }
        };
        auto fill_g = [&](int x0, int y0, int x1, int y1, uint8_t mt)
        {
            for(int y = y0; y <= y1; ++y)
                for(int x = x0; x <= x1; ++x)
                    set_g(x, y, mt);
        };

        auto make_plateau = [&](int x0, int y0, int x1, int y1, uint8_t grass_mt)
        {
            fill_g(x0, y0, x1, y1, grass_mt);
            for(int x = x0 + 1; x <= x1 - 1; ++x)
            {
                set_g(x, y0, MT_CLIFF_TOP_N);
                set_g(x, y1, MT_CLIFF_WALL_M);
            }
            for(int y = y0 + 1; y <= y1 - 1; ++y)
            {
                set_g(x0, y, MT_CLIFF_SIDE_L);
                set_g(x1, y, MT_CLIFF_SIDE_R);
            }
            set_g(x0, y0, MT_CLIFF_SIDE_L);
            set_g(x1, y0, MT_CLIFF_SIDE_R);
            set_g(x0, y1, MT_CLIFF_WALL_L);
            set_g(x1, y1, MT_CLIFF_WALL_R);
        };

        // 1. Base meadow & flowers
        fill_g(0, 0, 63, 63, MT_GRASS);
        for(int y = 2; y < 62; y += 5)
            for(int x = 3 + (y % 7); x < 61; x += 9)
                set_g(x, y, MT_GRASS_FLOWER);

        // 2. Water border + West/East warps
        fill_g(0, 0, 63, 1, MT_WATER);
        fill_g(0, 62, 63, 63, MT_WATER);
        fill_g(0, 2, 1, 61, MT_WATER);
        fill_g(62, 2, 63, 61, MT_WATER);

        // West warp to MAP_WORLD3 (0, 32..33)
        fill_g(0, 32, 3, 33, MT_PATH);
        set_g(0, 32, MT_WARP_PAD);
        set_g(0, 33, MT_WARP_PAD);

        // East warp to MAP_WORLD2 (63, 32..33)
        fill_g(60, 32, 63, 33, MT_PATH);
        set_g(63, 32, MT_WARP_PAD);
        set_g(63, 33, MT_WARP_PAD);

        // 3. Level 0 East-West highway + Central Plaza (Filip, Waffles & Fountain)
        fill_g(4, 32, 59, 33, MT_PATH);
        fill_g(31, 30, 40, 38, MT_PATH_STONE);
        set_g(30, 31, MT_SIGN);
        set_g(19, 28, MT_SIGN);

        // 4. Level 0 Canyon Road (passes UNDER the bridge)
        fill_g(27, 17, 29, 31, MT_PATH);
        fill_g(26, 17, 30, 21, MT_PATH_STONE);

        // 5. House Clearing — Door MUST stay at (41, 41)
        fill_g(38, 36, 45, 45, MT_GRASS);
        fill_g(40, 34, 42, 38, MT_PATH);
        fill_g(41, 34, 41, 45, MT_PATH);
        fill_g(39, 42, 43, 43, MT_PATH_STONE);
        set_g(39, 41, MT_GRASS_FLOWER);
        set_g(43, 41, MT_SIGN);

        set_o(40, 39, MT_ROOF_TL);
        set_o(41, 39, MT_ROOF_TM);
        set_o(42, 39, MT_ROOF_TR);
        set_g(40, 40, MT_ROOF_BL);
        set_g(41, 40, MT_ROOF_BM);
        set_g(42, 40, MT_ROOF_BR);
        set_g(40, 41, MT_HOUSE_WL);
        set_g(41, 41, MT_HOUSE_DOOR);
        set_g(42, 41, MT_HOUSE_WR);

        // Pond
        fill_g(10, 39, 17, 44, MT_WATER);
        fill_g(11, 38, 16, 38, MT_GRASS_FLOWER);

        // 6. LEVEL 1 CLIFFS
        make_plateau(12, 17, 25, 27, MT_CLIFF_GRASS_1);
        make_plateau(31, 17, 46, 27, MT_CLIFF_GRASS_1);

        set_g(17, 27, MT_STAIRS_01);
        set_g(18, 27, MT_STAIRS_01);
        set_g(12, 23, MT_RAMP_E_01);
        set_g(12, 24, MT_RAMP_E_01);
        set_g(39, 27, MT_STAIRS_01);
        set_g(40, 27, MT_STAIRS_01);
        set_g(46, 22, MT_RAMP_W_01);
        set_g(46, 23, MT_RAMP_W_01);

        fill_g(17, 28, 18, 31, MT_PATH);
        fill_g(39, 28, 40, 31, MT_PATH);

        // 7. GRAND BRIDGE (Level 1 overpass, Level 0 underpass)
        set_g(25, 22, MT_CLIFF_PATH_1);
        set_g(25, 23, MT_CLIFF_PATH_1);
        set_g(31, 22, MT_CLIFF_PATH_1);
        set_g(31, 23, MT_CLIFF_PATH_1);
        fill_g(21, 22, 24, 23, MT_CLIFF_PATH_1);
        fill_g(32, 22, 35, 23, MT_CLIFF_PATH_1);

        for(int y = 22; y <= 23; ++y)
        {
            set_o(25, y, MT_BRIDGE_L);
            for(int x = 26; x <= 30; ++x) { set_o(x, y, MT_BRIDGE_M); }
            set_o(31, y, MT_BRIDGE_R);

            set_g(26, y, MT_CLIFF_SIDE_R);
            set_g(27, y, MT_BRIDGE_SHADE);
            set_g(28, y, MT_BRIDGE_SHADE);
            set_g(29, y, MT_BRIDGE_SHADE);
            set_g(30, y, MT_CLIFF_SIDE_L);
        }

        // 8. LEVEL 2 TERRACE
        make_plateau(18, 10, 40, 16, MT_CLIFF_GRASS_2);
        set_g(20, 17, MT_CLIFF_GRASS_1);
        set_g(21, 17, MT_CLIFF_GRASS_1);
        set_g(20, 16, MT_STAIRS_12);
        set_g(21, 16, MT_STAIRS_12);

        set_g(37, 17, MT_CLIFF_GRASS_1);
        set_g(38, 17, MT_CLIFF_GRASS_1);
        set_g(37, 16, MT_STAIRS_12);
        set_g(38, 16, MT_STAIRS_12);

        // 9. LEVEL 3 SUMMIT
        make_plateau(24, 3, 34, 9, MT_CLIFF_GRASS_3);
        set_g(28, 10, MT_CLIFF_GRASS_2);
        set_g(29, 10, MT_CLIFF_GRASS_2);
        set_g(28, 9, MT_STAIRS_23);
        set_g(29, 9, MT_STAIRS_23);
        set_g(34, 6, MT_RAMP_W_23);
        set_g(34, 7, MT_RAMP_W_23);
        fill_g(35, 6, 37, 11, MT_CLIFF_GRASS_2);
        set_g(35, 10, MT_CLIFF_GRASS_2);

        // Plaza perimeter uses Z-layered sprite fences instead of flat tiles

        return d;
    }

    constexpr WorldMapData data = build_world_map();

    constexpr TreeDef trees[] =
    {
        {  5 * T, 28 * T, 0, 0 }, {  8 * T, 26 * T, 0, 0 }, {  6 * T, 36 * T, 0, 0 },
        {  9 * T, 35 * T, 0, 0 }, {  5 * T, 42 * T, 0, 0 }, {  8 * T, 47 * T, 0, 0 },
        {  7 * T, 19 * T, 1, 0 }, { 10 * T, 14 * T, 1, 0 }, {  6 * T, 10 * T, 1, 0 },

        { 20 * T, 36 * T, 0, 0 }, { 23 * T, 39 * T, 0, 0 }, { 21 * T, 44 * T, 0, 0 },
        { 26 * T, 42 * T, 0, 0 }, { 30 * T, 40 * T, 0, 0 }, { 34 * T, 43 * T, 0, 0 },
        { 36 * T, 39 * T, 0, 0 }, { 46 * T, 38 * T, 0, 0 }, { 48 * T, 42 * T, 0, 0 },
        { 45 * T, 46 * T, 0, 0 }, { 39 * T, 48 * T, 0, 0 }, { 32 * T, 49 * T, 0, 0 },
        { 22 * T, 52 * T, 0, 0 }, { 14 * T, 50 * T, 0, 0 }, { 48 * T, 51 * T, 0, 0 },

        { 50 * T, 29 * T, 0, 0 }, { 54 * T, 27 * T, 0, 0 }, { 57 * T, 30 * T, 0, 0 },
        { 52 * T, 36 * T, 0, 0 }, { 56 * T, 38 * T, 0, 0 }, { 59 * T, 43 * T, 0, 0 },
        { 53 * T, 46 * T, 0, 0 }, { 51 * T, 20 * T, 1, 0 }, { 56 * T, 15 * T, 1, 0 },
        { 52 * T, 10 * T, 1, 0 }, { 47 * T, 11 * T, 1, 0 },

        { 15 * T, 21 * T, 0, 1 }, { 19 * T, 20 * T, 0, 1 }, { 15 * T, 25 * T, 0, 1 },
        { 34 * T, 20 * T, 0, 1 }, { 42 * T, 21 * T, 0, 1 }, { 44 * T, 25 * T, 0, 1 },
        { 36 * T, 25 * T, 0, 1 },

        { 22 * T, 13 * T, 1, 2 }, { 25 * T, 14 * T, 1, 2 }, { 33 * T, 14 * T, 1, 2 },
        { 37 * T, 13 * T, 1, 2 },

        { 26 * T,  6 * T, 1, 3 }, { 32 * T,  6 * T, 1, 3 },
    };
    constexpr int tree_count = sizeof(trees) / sizeof(trees[0]);

    constexpr TileMapDef tilemap =
    {
        &bn::regular_bg_items::ow_tileset,
        data.ground,
        data.over,
        tiles_w,
        tiles_h,
    };

    inline bool is_walkable(int px, int py)
    {
        if(px < 0 || py < 0 || px >= pixel_w || py >= pixel_h) { return false; }
        return metatile_info(data.ground[(py / tile_size) * tiles_w + (px / tile_size)]).kind != TK_SOLID;
    }
}

#endif
