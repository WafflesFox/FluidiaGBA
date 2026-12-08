#ifndef MAP_LOBBY_H
#define MAP_LOBBY_H

// THE BATTLE LOBBY (Continue -> Battle Multiplayer). Link two consoles, walk next to the other player and press A.
// Nothing here is saved and no story happens here.

namespace map_lobby
{
    constexpr int tiles_w = 20, tiles_h = 12;
    constexpr const char* rows[] =
    {
        "xWWWWWWWWWWWWWWWWWWx",
        "xwqwwwqwwwqwwwqwwwwx",
        "x____-___i__-______x",
        "x__p-______-____p_-x",
        "x__-__uuuuuuuu___-_x",
        "x_-___uuUUUUuu__-__x",
        "x-____uuUUUUuu_-___x",
        "x_____uuUUUUuu-____x",
        "x__p__uuuuuuuu__p__x",
        "x____-______-______x",
        "x___-____mm-______-x",
        "xxxxxxxxxEExxxxxxxxx",
    };

    constexpr auto grid = build_map<tiles_w, tiles_h>(rows);
    constexpr TileMapDef tilemap = { &bn::regular_bg_items::fl_tileset, grid.ground, grid.over, tiles_w, tiles_h, grid.elev };
}

#endif
