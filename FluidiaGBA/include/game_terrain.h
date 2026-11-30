#ifndef GAME_TERRAIN_H
#define GAME_TERRAIN_H

// Heights, ramps and bridges for the 3D overworld. Tile rects are [tx0,tx1) x [ty0,ty1).
// Bridges run west-east. A ramp's `up` is the Dir (UP/DOWN/LEFT/RIGHT) of its HIGH side.

namespace
{
    constexpr int LEVEL_H  = 24;    // height of a plateau / bridge deck, in pixels
    constexpr int STEP_TOL = 6;     // biggest height change allowed in one step

    struct TPlateau { int tx0, ty0, tx1, ty1; };
    struct TRamp    { int tx0, ty0, tx1, ty1; int up; };
    struct TBridge  { int tx0, ty0, tx1, ty1; bool solid_under = false; };   // solid_under = water below, can't walk beneath

    struct TerrainDef
    {
        const TPlateau* plateaus; int plateau_count;
        const TRamp*    ramps;    int ramp_count;
        const TBridge*  bridges;  int bridge_count;
    };

    enum SurfKind { SK_GROUND, SK_PLATEAU, SK_RAMP, SK_BRIDGE };

    // ---- the scene (MAP_WORLD, see world_layout.h) ----
    constexpr TPlateau world_plateaus[] = { { 8, 8, 11, 12 }, { 14, 8, 17, 12 } };
    constexpr TRamp world_ramps[] =
    {
        { 6, 9, 8, 11, RIGHT }, { 17, 9, 19, 11, LEFT },          // up to / down from the plateau bridge
        { 26, 32, 28, 34, RIGHT }, { 32, 32, 34, 34, LEFT },      // up to / down from the river bridge
    };
    constexpr TBridge world_bridges[] = { { 11, 9, 14, 11, false }, { 28, 32, 32, 34, true } };

    constexpr TerrainDef world_terrain =
    {
        world_plateaus, int(sizeof(world_plateaus) / sizeof(world_plateaus[0])),
        world_ramps,    int(sizeof(world_ramps) / sizeof(world_ramps[0])),
        world_bridges,  int(sizeof(world_bridges) / sizeof(world_bridges[0])),
    };

    inline const TerrainDef* map_terrain(int map_id)
    {
        return map_id == MAP_WORLD ? &world_terrain : nullptr;
    }

    // Height of the surface at a world pixel for someone on `layer` (0 = ground level, 1 = on top).
    inline int terrain_height(const TerrainDef* t, int layer, int px, int py, int* kind = nullptr)
    {
        int k = SK_GROUND;
        int h = 0;
        if(t && px >= 0 && py >= 0)
        {
            const int tx = px / T;
            const int ty = py / T;
            bool found = false;

            for(int i = 0; i < t->ramp_count && !found; ++i)
            {
                const TRamp& r = t->ramps[i];
                if(tx >= r.tx0 && tx < r.tx1 && ty >= r.ty0 && ty < r.ty1)
                {
                    const int x0 = r.tx0 * T, x1 = r.tx1 * T, y0 = r.ty0 * T, y1 = r.ty1 * T;
                    int num, len;
                    switch(r.up)
                    {
                        case RIGHT: num = px - x0;      len = x1 - x0; break;
                        case LEFT:  num = x1 - 1 - px;  len = x1 - x0; break;
                        case UP:    num = y1 - 1 - py;  len = y1 - y0; break;
                        default:    num = py - y0;      len = y1 - y0; break;
                    }
                    h = LEVEL_H * num / (len - 1);
                    if(h < 0) { h = 0; }
                    if(h > LEVEL_H) { h = LEVEL_H; }
                    k = SK_RAMP;
                    found = true;
                }
            }
            for(int i = 0; i < t->bridge_count && !found; ++i)
            {
                const TBridge& b = t->bridges[i];
                if(tx >= b.tx0 && tx < b.tx1 && ty >= b.ty0 && ty < b.ty1)
                {
                    k = SK_BRIDGE;
                    h = layer ? LEVEL_H : (b.solid_under ? 999 : 0);   // 999 = water below: can't walk under it
                    found = true;
                }
            }
            for(int i = 0; i < t->plateau_count && !found; ++i)
            {
                const TPlateau& p = t->plateaus[i];
                if(tx >= p.tx0 && tx < p.tx1 && ty >= p.ty0 && ty < p.ty1)
                {
                    k = SK_PLATEAU;
                    h = LEVEL_H;
                    found = true;
                }
            }
        }
        if(kind) { *kind = k; }
        return h;
    }

    // Can a walker at height z step onto this pixel?
    inline bool terrain_step_ok(const TerrainDef* t, int layer, int z, int px, int py)
    {
        if(!t) { return true; }
        const int h = terrain_height(t, layer, px, py);
        return (h > z ? h - z : z - h) <= STEP_TOL;
    }

    // After a step: take the surface height and work out which layer we are on now.
    inline void terrain_land(const TerrainDef* t, int& layer, int& z, int px, int py)
    {
        int kind = SK_GROUND;
        z = terrain_height(t, layer, px, py, &kind);
        if(z > LEVEL_H) { z = 0; }          // (the 999 "water under the bridge" value is never a real height)
        if(kind == SK_PLATEAU)     { layer = 1; }
        else if(kind == SK_GROUND) { layer = 0; }
        else if(kind == SK_RAMP)   { layer = (z * 2 >= LEVEL_H) ? 1 : 0; }
        // SK_BRIDGE: keep the layer (deck vs underneath)
    }

    // Is a ground-level walker standing under a bridge deck? (the renderer puts him behind the deck)
    inline bool terrain_under_bridge(const TerrainDef* t, int px, int py, int z)
    {
        if(!t || z >= LEVEL_H / 2) { return false; }
        for(int i = 0; i < t->bridge_count; ++i)
        {
            const TBridge& b = t->bridges[i];
            if(b.solid_under) { continue; }                 // water under it: nobody walks there
            if(px >= b.tx0 * T && px < b.tx1 * T && py >= b.ty0 * T - 2 && py < b.ty1 * T + 6) { return true; }
        }
        return false;
    }

    // NPCs stay on the ground: no plateaus, no ramps, no river bridge
    inline bool terrain_npc_ok(int map_id, int px, int py)
    {
        const TerrainDef* t = map_terrain(map_id);
        return !t || terrain_height(t, 0, px, py) == 0;
    }
}

#endif
