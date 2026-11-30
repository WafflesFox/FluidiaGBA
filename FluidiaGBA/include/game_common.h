#ifndef GAME_COMMON_H
#define GAME_COMMON_H

namespace
{
    constexpr int T = 16;          // one map tile, in pixels
    constexpr int FEET = 12;       // offset from sprite center to feet
    constexpr int FOOT_HW = 4;     // half-width of foot collision box (9px wide)

    inline int abs_int(int v) { return v < 0 ? -v : v; }

    constexpr int walk_cycle[4] = {0,1,0,2};
    enum Dir {UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3};

    int first_frame(int dir, bool running)
    {
        return (running ? 12 : 0) + dir * 3;
    }

    bn::fixed clamp_fixed(bn::fixed v, bn::fixed lo, bn::fixed hi)
    {
        if(v < lo) { return lo; }
        if(v > hi) { return hi; }
        return v;
    }
}

#endif
