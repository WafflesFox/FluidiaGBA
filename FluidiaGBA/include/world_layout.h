#ifndef WORLD_LAYOUT_H
#define WORLD_LAYOUT_H

// MAP_WORLD described in code (replaces the generated world_map.h).
// KEEP: the road on rows 32..33 across the whole map (east/west warps) and the house door tile (41,41),
//       with walkable ground at its landing (41,42).

namespace world
{
    constexpr int tile_size = 16;
    constexpr int tiles_w = 64;
    constexpr int tiles_h = 64;
    constexpr int pixel_w = tiles_w * tile_size;
    constexpr int pixel_h = tiles_h * tile_size;

    enum Mat : unsigned char { M_GRASS, M_DARK, M_PATH, M_STONE, M_SAND, M_WATER };

    struct TreeTile { int tx, ty; };
    constexpr TreeTile trees[] =
    {
        { 5, 42 }, { 8, 44 }, { 11, 43 }, { 6, 48 }, { 10, 50 }, { 13, 47 }, { 5, 54 }, { 9, 56 }, { 12, 53 }, { 7, 58 },
        { 50, 8 }, { 54, 10 }, { 58, 9 }, { 52, 14 }, { 56, 16 }, { 59, 13 }, { 50, 20 }, { 55, 22 }, { 58, 24 }, { 52, 25 },
        { 20, 20 }, { 22, 26 }, { 14, 26 }, { 36, 12 }, { 38, 20 }, { 44, 14 }, { 46, 26 }, { 24, 12 }, { 18, 14 },
        { 35, 40 }, { 35, 44 }, { 46, 42 }, { 46, 45 }, { 48, 39 }, { 34, 36 }, { 44, 36 },
        { 24, 44 }, { 20, 52 }, { 36, 54 }, { 56, 40 }, { 58, 50 },
    };
    constexpr int tree_count = sizeof(trees) / sizeof(trees[0]);

    constexpr bool in_rect(int x, int y, int x0, int y0, int x1, int y1)
    {
        return x >= x0 && x < x1 && y >= y0 && y < y1;
    }

    // what the ground looks like on a tile
    constexpr int mat_of(int tx, int ty)
    {
        if(tx >= 28 && tx < 32) { return M_WATER; }                     // the river (also under the bridge)
        if(ty == 32 || ty == 33) { return M_STONE; }                    // the road
        if(tx < 2 || tx >= 62 || ty < 2 || ty >= 62) { return M_DARK; }
        const int ex = tx - 46, ey = ty - 50;                           // the lake
        const int e = ex * ex * 25 + ey * ey * 49;
        if(e < 1225) { return M_WATER; }
        if(e < 1900) { return M_SAND; }
        if(tx == 27 || tx == 32) { return M_SAND; }                     // river banks
        if(in_rect(tx, ty, 37, 34, 39, 46) || in_rect(tx, ty, 37, 42, 44, 46)) { return M_PATH; }   // dirt to the house
        if(in_rect(tx, ty, 4, 40, 14, 60) || in_rect(tx, ty, 48, 6, 60, 26)) { return M_DARK; }     // forests
        return M_GRASS;
    }

    // what you can NOT walk on
    constexpr bool blocked_at(int tx, int ty)
    {
        if(ty == 32 || ty == 33) { return false; }                      // road: warps + the bridge deck
        if(tx < 2 || tx >= 62 || ty < 2 || ty >= 62) { return true; }
        if(mat_of(tx, ty) == M_WATER) { return true; }
        if(in_rect(tx, ty, 40, 38, 44, 41)) { return true; }            // the house
        if(ty == 41 && tx >= 40 && tx < 44 && tx != 41) { return true; }   // (41,41) = the door
        if(in_rect(tx, ty, 16, 40, 20, 43) || in_rect(tx, ty, 50, 27, 54, 30)) { return true; }   // rock outcrops
        for(int i = 0; i < tree_count; ++i)
        {
            if(trees[i].tx == tx && trees[i].ty == ty) { return true; }
        }
        return false;
    }

    struct Grid
    {
        unsigned char walk[tiles_w * tiles_h];
        unsigned char mat[tiles_w * tiles_h];
    };

    constexpr Grid build_grid()
    {
        Grid g = {};
        for(int ty = 0; ty < tiles_h; ++ty)
        {
            for(int tx = 0; tx < tiles_w; ++tx)
            {
                g.walk[ty * tiles_w + tx] = blocked_at(tx, ty) ? 0 : 1;
                g.mat[ty * tiles_w + tx] = (unsigned char)mat_of(tx, ty);
            }
        }
        return g;
    }

    constexpr Grid grid = build_grid();
    constexpr const unsigned char* walkable = grid.walk;      // same name the rest of the game already uses

    inline int mat_at(int tx, int ty)
    {
        if(tx < 0) { tx = 0; } else if(tx >= tiles_w) { tx = tiles_w - 1; }
        if(ty < 0) { ty = 0; } else if(ty >= tiles_h) { ty = tiles_h - 1; }
        return grid.mat[ty * tiles_w + tx];
    }

    inline bool is_walkable(int px, int py)
    {
        if(px < 0 || py < 0 || px >= pixel_w || py >= pixel_h) { return false; }
        return grid.walk[(py / tile_size) * tiles_w + (px / tile_size)] != 0;
    }
}

#endif
