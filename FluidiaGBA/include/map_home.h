#ifndef MAP_HOME_H
#define MAP_HOME_H

// THE HOUSE INTERIOR. All 7 NPC houses share this layout (each one is its own MapId so it can have its own
// warp back to the right door in town). Want a unique interior? Copy this file, change the rows, and point
// that house's MapDef (game_map_gfx.h) at the new tilemap.

namespace map_home
{
    constexpr int tiles_w = 16, tiles_h = 12;
    constexpr const char* rows[] =
    {
        "xWWWWWWWWWWWWWWx",
        "xwwqwwwwwwwqwwwx",
        "x_BB_-_____hhh_x",
        "x_NN-______-_v_x",
        "x__-______-____x",
        "x_-___uuuu__a__x",
        "x-____uuuu_____x",
        "x_____uuuu____-x",
        "x_p___-______p_x",
        "x____-______-__x",
        "x___-__mm__-___x",
        "xxxxxxxEExxxxxxx",
    };

    constexpr auto grid = build_map<tiles_w, tiles_h>(rows);
    constexpr TileMapDef tilemap = { &bn::regular_bg_items::fl_tileset, grid.ground, grid.over, tiles_w, tiles_h, grid.elev };

    // The exit is the 2-tile doorway at the bottom. Leaving drops you on the doorstep of that house in town.
    // `i` = the house's index in map_town::stamps (0 Waffles, 1 Filip, 2 Umbreon, 3 bar, 4 Harue, 5 Dain, 6 Rodgey, 7 Dhenzel).
    constexpr Warp exit_to(int i)
    {
        return strip_warp(7, tiles_h - 1, 2, 1, MAP_TOWN, stamp_door_x(map_town::stamps[i]), stamp_door_y(map_town::stamps[i]) + 1);
    }
    constexpr Warp w_waffles[] = { exit_to(0) };
    constexpr Warp w_filip[]   = { exit_to(1) };
    constexpr Warp w_umbreon[] = { exit_to(2) };
    constexpr Warp w_harue[]   = { exit_to(4) };
    constexpr Warp w_dain[]    = { exit_to(5) };
    constexpr Warp w_rodgey[]  = { exit_to(6) };
    constexpr Warp w_dhenzel[] = { exit_to(7) };
    constexpr auto warps_waffles = make_warps(w_waffles);
    constexpr auto warps_filip   = make_warps(w_filip);
    constexpr auto warps_umbreon = make_warps(w_umbreon);
    constexpr auto warps_harue   = make_warps(w_harue);
    constexpr auto warps_dain    = make_warps(w_dain);
    constexpr auto warps_rodgey  = make_warps(w_rodgey);
    constexpr auto warps_dhenzel = make_warps(w_dhenzel);
}

#endif
