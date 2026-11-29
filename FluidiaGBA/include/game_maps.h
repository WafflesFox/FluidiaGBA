#ifndef GAME_MAPS_H
#define GAME_MAPS_H

// ================================================================================================
// Maps & Warps: MapId, tile-based Warp helpers, and atmospheric presets
// ================================================================================================

namespace
{
    constexpr int T = 16;   // one map tile, in pixels

    enum MapId { MAP_WORLD, MAP_WORLD2, MAP_HOUSE, MAP_WORLD3, MAP_COUNT };
    enum AtmKind { ATM_NONE, ATM_CLOUDS, ATM_SUNBEAMS };

    struct Warp
    {
        int tx, ty, tw, th;     // trigger box in TILES
        int dest_map;
        int dest_x, dest_y;     // arrival center in world pixels
    };

    // Door on tile (tx, ty) -> lands centered on tile (dtx, dty)
    constexpr Warp door_warp(int tx, int ty, int dest_map, int dtx, int dty)
    {
        return Warp{ tx, ty, 1, 1, dest_map, dtx * T + 8, dty * T };
    }

    // Edge strip at tile column tx, rows ty..ty+th-1 -> lands on tile (dtx, dty)
    constexpr Warp edge_warp(int tx, int ty, int th, int dest_map, int dtx, int dty)
    {
        return Warp{ tx, ty, 1, th, dest_map, dtx * T + 8, dty * T + 8 };
    }

    constexpr Warp world_warps[] =
    {
        door_warp(41, 41, MAP_HOUSE,  7, 11),
        edge_warp(world::tiles_w - 1, 32, 2, MAP_WORLD2, 3, 32),
        edge_warp(0,                  32, 2, MAP_WORLD3, world::tiles_w - 3, 32),
    };

    constexpr Warp world3_warps[] =
    {
        edge_warp(demo::tiles_w - 1, 32, 2, MAP_WORLD, 3, 32),
    };

    constexpr Warp world2_warps[] =
    {
        edge_warp(0, 32, 2, MAP_WORLD, world::tiles_w - 3, 32),
    };

    constexpr Warp house_warps[] =
    {
        door_warp(7, 12, MAP_WORLD, 41, 42),
    };
}

#endif
