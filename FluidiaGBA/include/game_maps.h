#ifndef GAME_MAPS_H
#define GAME_MAPS_H

// ================================================================================================
// MAP IDS + WARP HELPERS
//
// TO ADD A MAP:
//   1. add its name to MapId (before MAP_COUNT)
//   2. make a map file (copy map_bar.h): ASCII rows + (optional) house stamps + warps
//   3. add one entry to map_defs[] in game_map_gfx.h (name, music, battle stage...)
//   4. add the map's name to replay_stages[] in game_play.h (same order as MapId)
// ================================================================================================

namespace
{
    enum MapId
    {
        MAP_FOREST,
        MAP_TOWN,
        MAP_BAR,
        MAP_LOBBY,          // Battle Multiplayer waiting room (kept below 8: the link cable sends map ids in 3 bits)
        MAP_HOME_WAFFLES,
        MAP_HOME_FILIP,
        MAP_HOME_UMBREON,
        MAP_HOME_HARUE,
        MAP_HOME_DAIN,
        MAP_HOME_RODGEY,
        MAP_HOME_DHENZEL,
        MAP_COUNT
    };
    enum AtmKind { ATM_NONE, ATM_CLOUDS, ATM_SUNBEAMS };

    struct Warp
    {
        int tx, ty, tw, th;     // trigger box in TILES
        int dest_map;           // -1 = unused slot
        int dest_x, dest_y;     // arrival center in world pixels
    };

    // Door on tile (tx, ty) -> lands centered on tile (dtx, dty)
    constexpr Warp door_warp(int tx, int ty, int dest_map, int dtx, int dty)
    {
        return Warp{ tx, ty, 1, 1, dest_map, dtx * T + 8, dty * T };
    }

    // A strip of tiles (tw x th) -> lands centered on tile (dtx, dty).  Used for map edges and wide doorways.
    constexpr Warp strip_warp(int tx, int ty, int tw, int th, int dest_map, int dtx, int dty)
    {
        return Warp{ tx, ty, tw, th, dest_map, dtx * T + 8, dty * T + 4 };
    }

    constexpr Warp no_warps[1] = { Warp{ 0, 0, 0, 0, -1, 0, 0 } };
}

#endif
