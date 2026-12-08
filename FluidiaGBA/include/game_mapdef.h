#ifndef GAME_MAPDEF_H
#define GAME_MAPDEF_H

// ================================================================================================
// THE MAP BUILDER
//
// A map is a list of text rows. Each character is one 16x16 tile. The rows are turned into tile data
// when the game is COMPILED (zero cost at runtime), and a row with the wrong width is a compile error.
//
//   constexpr const char* my_rows[] = { "####", "#..#", "####" };
//   constexpr auto my_map = build_map<4, 3>(my_rows);                 // <width, height>
//   constexpr auto my_map = build_map<4, 3>(my_rows, my_stamps);      // + houses (see "stamps")
//
// THE TILE LEGEND (one place to look things up; add your own in glyphs[] below)
//   OUTSIDE   .  grass          ,  tall grass        *  red flowers      +  yellow flowers
//             =  dirt path      :  cobblestone       ~  water (solid)
//             ;  forest floor   `  forest floor 2    #  dense tree wall (solid)
//             [] tree top (walk behind it)           () tree trunk (solid)  -> a tree is:  []
//                                                                                          ()
//             f  fence   b  bush   o  rock   s  stump   i  sign post   l  lamp post   (all solid)
//   INSIDE    _  floor   -  floor 2   W  wall top   w  wall face   q  window wall   x  void/outside (solid)
//             u  rug     U  rug 2     m  door mat   E  doorway (put a warp on it)
//             B  bed head   N  bed foot   a  table   h  shelf   p  plant   v  stove   k  barrel
//             c C D  bar counter left / middle / right     z  stool     g  bottle shelf
//
// STAMPS = prefab buildings. house(x, y, color, inside_map, door_x_inside, door_y_inside) puts a 5x4 house
// with its top-left corner on tile (x, y) and AUTOMATICALLY makes the door warp. bar(...) is the 7x4 tavern.
// color 0..7 picks the roof (red, blue, green, purple, orange, yellow, teal, brown).
// ================================================================================================

#include "bn_regular_bg_items_fl_tileset.h"

namespace
{
    enum FlTile : uint8_t
    {
        FL_EMPTY = 0, FL_GRASS = 1, FL_GRASS2, FL_FLOWER_R, FL_FLOWER_Y, FL_DIRT, FL_COBBLE, FL_WATER,
        FL_FOREST = 9, FL_FOREST2 = 10,
        FL_CANOPY_L = 12, FL_CANOPY_R, FL_TRUNK_L, FL_TRUNK_R, FL_CANOPY,
        FL_FENCE = 18, FL_BUSH, FL_ROCK, FL_STUMP, FL_SIGN, FL_LAMP,
        FL_ROOF_BASE = 32,                      // + color * 6 + (0..2 roof top L/M/R, 3..5 eave L/M/R)
        FL_WALL = 80, FL_WALL_WINDOW, FL_DOOR, FL_DOORMAT, FL_BAR_SIGN, FL_BAR_WALL, FL_BAR_WINDOW,
        FL_FLOOR = 88, FL_FLOOR2, FL_IWALL_TOP, FL_IWALL, FL_RUG_A, FL_RUG_B, FL_BED_HEAD, FL_BED_FOOT,
        FL_TABLE, FL_SHELF, FL_COUNTER_L = 99, FL_COUNTER_M, FL_COUNTER_R, FL_STOOL, FL_BARREL, FL_BOTTLES,
        FL_IWINDOW, FL_PLANT, FL_STOVE, FL_VOID, FL_MAT = 110, FL_EXIT,
    };

    struct Glyph { char ch; uint8_t ground; uint8_t over; bool solid; };
    // ground = the tile under the player, over = the tile drawn in FRONT of the player (roofs, tree tops)
    constexpr Glyph glyphs[] =
    {
        { '.', FL_GRASS, 0, false }, { ',', FL_GRASS2, 0, false }, { '*', FL_FLOWER_R, 0, false }, { '+', FL_FLOWER_Y, 0, false },
        { '=', FL_DIRT, 0, false },  { ':', FL_COBBLE, 0, false }, { '~', FL_WATER, 0, true },
        { ';', FL_FOREST, 0, false }, { '`', FL_FOREST2, 0, false }, { '#', FL_FOREST, FL_CANOPY, true },
        { '[', FL_GRASS, FL_CANOPY_L, false }, { ']', FL_GRASS, FL_CANOPY_R, false },
        { '(', FL_TRUNK_L, 0, true }, { ')', FL_TRUNK_R, 0, true },
        { 'f', FL_FENCE, 0, true }, { 'b', FL_BUSH, 0, true }, { 'o', FL_ROCK, 0, true }, { 's', FL_STUMP, 0, true },
        { 'i', FL_SIGN, 0, true },  { 'l', FL_LAMP, 0, true },
        { '_', FL_FLOOR, 0, false }, { '-', FL_FLOOR2, 0, false }, { 'W', FL_IWALL_TOP, 0, true }, { 'w', FL_IWALL, 0, true },
        { 'q', FL_IWINDOW, 0, true }, { 'x', FL_VOID, 0, true },
        { 'u', FL_RUG_A, 0, false }, { 'U', FL_RUG_B, 0, false }, { 'm', FL_MAT, 0, false }, { 'E', FL_EXIT, 0, false },
        { 'B', FL_BED_HEAD, 0, true }, { 'N', FL_BED_FOOT, 0, true }, { 'a', FL_TABLE, 0, true }, { 'h', FL_SHELF, 0, true },
        { 'p', FL_PLANT, 0, true }, { 'v', FL_STOVE, 0, true }, { 'k', FL_BARREL, 0, true },
        { 'c', FL_COUNTER_L, 0, true }, { 'C', FL_COUNTER_M, 0, true }, { 'D', FL_COUNTER_R, 0, true },
        { 'z', FL_STOOL, 0, true }, { 'g', FL_BOTTLES, 0, true },
    };

    // never defined on purpose: calling it while the map is compiled is what makes a typo a compile error
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
    void map_row_has_wrong_width();
    void map_has_unknown_character();
#pragma GCC diagnostic pop

    constexpr const Glyph& glyph_for(char c)
    {
        for(const Glyph& g : glyphs) { if(g.ch == c) { return g; } }
        map_has_unknown_character();
        return glyphs[0];
    }

    template<int W, int H>
    struct TileGrid
    {
        uint8_t ground[W * H];
        uint8_t over[W * H];
        uint8_t elev[W * H];        // 0 = walkable, 4 = solid (see game_terrain.h)
    };

    // ---- stamps (prefab buildings) ----
    enum StampKind : uint8_t { STAMP_NONE, STAMP_HOUSE, STAMP_BAR };
    struct Stamp { int x, y; uint8_t kind; uint8_t color; int dest_map; int dest_tx, dest_ty; };

    constexpr Stamp house(int x, int y, int color, int dest_map, int dtx, int dty)
    {
        return Stamp{ x, y, STAMP_HOUSE, uint8_t(color), dest_map, dtx, dty };
    }
    constexpr Stamp bar(int x, int y, int dest_map, int dtx, int dty)
    {
        return Stamp{ x, y, STAMP_BAR, 7, dest_map, dtx, dty };
    }
    constexpr Stamp no_stamps[1] = { Stamp{ 0, 0, STAMP_NONE, 0, 0, 0, 0 } };

    constexpr int stamp_w(const Stamp& s) { return s.kind == STAMP_BAR ? 7 : 5; }
    constexpr int stamp_door_x(const Stamp& s) { return s.x + (s.kind == STAMP_BAR ? 3 : 2); }
    constexpr int stamp_door_y(const Stamp& s) { return s.y + 2; }

    template<int W, int H>
    constexpr void put_tile(TileGrid<W, H>& m, int x, int y, int ground, int over, bool solid)
    {
        if(x < 0 || y < 0 || x >= W || y >= H) { return; }
        m.ground[y * W + x] = uint8_t(ground);
        m.over[y * W + x] = uint8_t(over);
        m.elev[y * W + x] = solid ? 4 : 0;
    }

    template<int W, int H>
    constexpr void apply_stamp(TileGrid<W, H>& m, const Stamp& s)
    {
        const bool is_bar = s.kind == STAMP_BAR;
        const int w = stamp_w(s);
        const int roof = FL_ROOF_BASE + s.color * 6;
        for(int i = 0; i < w; ++i)
        {
            const int k = (i == 0) ? 0 : ((i == w - 1) ? 2 : 1);
            put_tile(m, s.x + i, s.y,     FL_GRASS,        roof + k, true);       // roof: drawn in front of the player
            put_tile(m, s.x + i, s.y + 1, roof + 3 + k,    0,        true);       // eaves
            put_tile(m, s.x + i, s.y + 2, is_bar ? FL_BAR_WALL : FL_WALL, 0, true);
            put_tile(m, s.x + i, s.y + 3, FL_GRASS,        0,        false);
        }
        if(is_bar)
        {
            put_tile(m, s.x + 1, s.y + 2, FL_BAR_WINDOW, 0, true);
            put_tile(m, s.x + 2, s.y + 2, FL_BAR_SIGN,   0, true);
            put_tile(m, s.x + 3, s.y + 2, FL_DOOR,       0, false);
            put_tile(m, s.x + 3, s.y + 3, FL_DOORMAT,    0, false);
            put_tile(m, s.x + 5, s.y + 2, FL_BAR_WINDOW, 0, true);
        }
        else
        {
            put_tile(m, s.x + 1, s.y + 2, FL_WALL_WINDOW, 0, true);
            put_tile(m, s.x + 2, s.y + 2, FL_DOOR,        0, false);
            put_tile(m, s.x + 3, s.y + 2, FL_WALL_WINDOW, 0, true);
            put_tile(m, s.x + 2, s.y + 3, FL_DOORMAT,     0, false);
        }
    }

    template<int W, int H, int NS>
    constexpr TileGrid<W, H> build_map(const char* const (&rows)[H], const Stamp (&stamps)[NS])
    {
        TileGrid<W, H> m = {};
        for(int y = 0; y < H; ++y)
        {
            const char* r = rows[y];
            int len = 0;
            while(r[len] != 0) { ++len; }
            if(len != W) { map_row_has_wrong_width(); }
            for(int x = 0; x < W; ++x)
            {
                const Glyph& g = glyph_for(r[x]);
                m.ground[y * W + x] = g.ground;
                m.over[y * W + x] = g.over;
                m.elev[y * W + x] = g.solid ? 4 : 0;
            }
        }
        for(const Stamp& s : stamps) { if(s.kind != STAMP_NONE) { apply_stamp(m, s); } }
        return m;
    }

    template<int W, int H>
    constexpr TileGrid<W, H> build_map(const char* const (&rows)[H]) { return build_map<W, H>(rows, no_stamps); }

    // ---- warps: the door warps of every stamp + your own extra warps (map edges, interior doorways) ----
    template<int N> struct WarpSet { Warp w[N]; int count; };

    template<int NS, int NE>
    constexpr WarpSet<NS + NE> make_warps(const Stamp (&stamps)[NS], const Warp (&extra)[NE])
    {
        WarpSet<NS + NE> set = {};
        for(const Stamp& s : stamps)
        {
            if(s.kind == STAMP_NONE) { continue; }
            set.w[set.count++] = door_warp(stamp_door_x(s), stamp_door_y(s), s.dest_map, s.dest_tx, s.dest_ty);
        }
        for(const Warp& e : extra) { if(e.dest_map >= 0) { set.w[set.count++] = e; } }
        return set;
    }
    template<int NE>
    constexpr WarpSet<1 + NE> make_warps(const Warp (&extra)[NE]) { return make_warps(no_stamps, extra); }
}

#endif
