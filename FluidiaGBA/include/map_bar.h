#ifndef MAP_BAR_H
#define MAP_BAR_H

// THE BAR. Shuchi works behind the counter (row 4, between the counter and the bottle shelf).
// Paolo sits on the stool at tile (7,7). The shop UI is not built yet: talk to Shuchi is just dialogue for now.

namespace map_bar
{
    constexpr int tiles_w = 20, tiles_h = 13;
    constexpr const char* rows[] =
    {
        "xWWWWWWWWWWWWWWWWWWx",
        "xwqwwqwwqwwqwwqwwqwx",
        "x-gggggggggggggggg_x",
        "x_p_-_-_-_-_-_-_-p-x",
        "x-_-_-_-_-_-_-_-_-_x",
        "x_-cCCCCCCCCCD-_-_-x",
        "x-_-_-_-_-_-_-_zaz_x",
        "x_-_-z-z-z-z-_-_-_-x",
        "x-_-_-_-_-_-_-_-_-_x",
        "x_-_-_uuuuuu-_-zaz-x",
        "x-kk_-uuuuuu_-_-_-_x",
        "x_-_-_-_-mm_-_-_-_-x",
        "xxxxxxxxxEExxxxxxxxx",
    };

    constexpr auto grid = build_map<tiles_w, tiles_h>(rows);
    constexpr Warp extra[] = { strip_warp(9, tiles_h - 1, 2, 1, MAP_TOWN, stamp_door_x(map_town::stamps[3]), stamp_door_y(map_town::stamps[3]) + 1) };
    constexpr auto warps = make_warps(extra);
    constexpr TileMapDef tilemap = { &bn::regular_bg_items::fl_tileset, grid.ground, grid.over, tiles_w, tiles_h, grid.elev };
}

#endif
