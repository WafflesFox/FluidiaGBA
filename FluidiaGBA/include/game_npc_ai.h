#ifndef GAME_NPC_AI_H
#define GAME_NPC_AI_H

namespace
{
    bool boxes_touch(int ax, int ay, int bx, int by)
    {
        return abs_int(ax - bx) < 16 && abs_int(ay - by) < 12;
    }

    bool bumps(int cx, int cy, int nx, int ny, int ox, int oy)
    {
        return boxes_touch(nx, ny, ox, oy) && !boxes_touch(cx, cy, ox, oy);
    }

    int pick_companion(const bn::ivector<Npc>& npcs, int foe_id)
    {
        int best = -1;
        for(const Npc& n : npcs)
        {
            if(!n.following || n.id == foe_id) { continue; }
            if(best < 0 || (!npc_defs[best].fight && n.def->fight)) { best = n.id; }
        }
        return best;
    }

    bool blocked_by_npc(const bn::ivector<Npc>& npcs, int cx, int cy, int nx, int ny, int player_level)
    {
        for(const Npc& n : npcs)
        {
            if(n.level == player_level && bumps(cx, cy, nx, ny, n.x.integer(), n.y.integer())) { return true; }
        }
        return false;
    }

    Npc* npc_in_reach(bn::ivector<Npc>& npcs, int player_x, int player_y, int player_level)
    {
        Npc* best = nullptr;
        int best_dist = 0;
        for(Npc& n : npcs)
        {
            if(abs_int(n.level - player_level) > 1) { continue; }
            const int dx = abs_int(player_x - n.x.integer());
            const int dy = abs_int(player_y - n.y.integer());
            if(dx < 28 && dy < 28 && (best == nullptr || dx + dy < best_dist))
            {
                best = &n;
                best_dist = dx + dy;
            }
        }
        return best;
    }

    int pick_wander_dir(const Npc& npc, int player_x, int player_y)
    {
        const int dx = player_x - npc.x.integer();
        const int dy = player_y - npc.y.integer();
        const int dist = abs_int(dx) + abs_int(dy);
        const int toward = abs_int(dx) > abs_int(dy) ? (dx < 0 ? LEFT : RIGHT) : (dy < 0 ? UP : DOWN);
        const int traits = npc.def->traits;

        if((traits & TRAIT_INTROVERT) && dist < 80 && random_int(100) < 70) { return toward ^ 1; }
        if((traits & TRAIT_EXTROVERT) && dist > 48 && random_int(100) < 65) { return toward; }
        return random_int(4);
    }

    bool npc_step(Npc& npc, const bn::ivector<Npc>& all_npcs, int dir, bn::fixed speed,
                  int player_x, int player_y, int player_level, bool stay_near_home)
    {
        bn::fixed next_x = npc.x;
        bn::fixed next_y = npc.y;
        switch(dir)
        {
            case UP:    next_y -= speed; break;
            case DOWN:  next_y += speed; break;
            case LEFT:  next_x -= speed; break;
            default:    next_x += speed; break;
        }

        const int cx = npc.x.integer();
        const int cy = npc.y.integer();
        const int nx = next_x.integer();
        const int ny = next_y.integer();

        if(!map_can_step(npc.map, npc.level, cx, cy, nx, ny)) { return false; }
        if(trees_block(npc.map, npc.level, cx, cy, nx, ny))   { return false; }
        if(objects_block(npc.map, npc.level, cx, cy, nx, ny)) { return false; }

        if(stay_near_home)
        {
            const int radius = npc.def->wander_radius;
            if(abs_int(nx - npc.home_x) > radius || abs_int(ny - npc.home_y) > radius) { return false; }
        }

        if(npc.level == player_level && bumps(cx, cy, nx, ny, player_x, player_y)) { return false; }

        for(const Npc& other : all_npcs)
        {
            if(&other != &npc && other.level == npc.level &&
               bumps(cx, cy, nx, ny, other.x.integer(), other.y.integer())) { return false; }
        }

        npc.x = next_x;
        npc.y = next_y;
        npc.level = map_resolve_level(npc.map, npc.level, nx, ny + FEET);
        npc.dir = dir;
        return true;
    }

    void begin_walk(Npc& npc, int player_x, int player_y)
    {
        const Temperament t = temperament_of(npc.def->traits);
        npc.dir = pick_wander_dir(npc, player_x, player_y);
        npc.state = NPC_WALK;
        npc.timer = t.walk_min + random_int(t.walk_range);
        npc.running = random_int(100) < t.run_chance;
    }

    void begin_wait(Npc& npc)
    {
        const Temperament t = temperament_of(npc.def->traits);
        npc.state = NPC_WAIT;
        npc.timer = t.wait_min + random_int(t.wait_range);
        npc.running = false;
    }

    void update_npc(Npc& npc, const bn::ivector<Npc>& all_npcs, int player_x, int player_y, int player_level)
    {
        bool moving = false;

        if(npc.errand >= 0)
        {
            int wc = 0;
            const Warp* ws = map_warps(npc.map, wc);
            if(npc.errand < wc)
            {
                const Warp& w = ws[npc.errand];
                const int gx = w.tx * T + w.tw * T / 2;
                const int gy = w.ty * T + w.th * T / 2 - FEET;
                const int dx = gx - npc.x.integer();
                const int dy = gy - npc.y.integer();
                if(abs_int(dx) > 2 || abs_int(dy) > 2)
                {
                    const bool horizontal_first = abs_int(dx) > abs_int(dy);
                    const int dir_x = dx < 0 ? LEFT : RIGHT;
                    const int dir_y = dy < 0 ? UP : DOWN;
                    npc.running = false;
                    moving = npc_step(npc, all_npcs, horizontal_first ? dir_x : dir_y, 1, player_x, player_y, player_level, false);
                    if(!moving) { moving = npc_step(npc, all_npcs, horizontal_first ? dir_y : dir_x, 1, player_x, player_y, player_level, false); }
                }
            }
        }
        else if(npc.following)
        {
            const int dx = player_x - npc.x.integer();
            const int dy = player_y - npc.y.integer();
            const int adx = abs_int(dx);
            const int ady = abs_int(dy);
            const int farthest = adx > ady ? adx : ady;

            if(farthest > FOLLOW_RUN_FAR)       { npc.running = true; }
            else if(farthest < FOLLOW_RUN_NEAR) { npc.running = false; }

            if(adx >= FOLLOW_GAP || ady >= FOLLOW_GAP)
            {
                const bn::fixed speed = npc.running ? 1.75 : 1;
                const bool horizontal_first = (npc.dir == LEFT || npc.dir == RIGHT) ? (adx + 6 > ady) : (adx > ady + 6);
                const int dir_x = dx < 0 ? LEFT : RIGHT;
                const int dir_y = dy < 0 ? UP : DOWN;

                moving = npc_step(npc, all_npcs, horizontal_first ? dir_x : dir_y, speed, player_x, player_y, player_level, false);
                if(!moving)
                {
                    moving = npc_step(npc, all_npcs, horizontal_first ? dir_y : dir_x, speed, player_x, player_y, player_level, false);
                }
                if(!moving && adx + ady > 160)
                {
                    npc.x = player_x;
                    npc.y = player_y;
                    npc.level = player_level;
                }
            }
        }
        else if(npc.def->wander_radius > 0)
        {
            const bool walker  = npc.def->traits & TRAIT_WALKER;
            const bool leashed = !(npc.def->traits & TRAIT_EXTROVERT);

            if(npc.state == NPC_WAIT)
            {
                if(--npc.timer <= 0) { begin_walk(npc, player_x, player_y); }
            }
            else
            {
                const Temperament t = temperament_of(npc.def->traits);
                const bn::fixed speed = npc.running ? t.speed * bn::fixed(1.75) : t.speed;

                moving = npc_step(npc, all_npcs, npc.dir, speed, player_x, player_y, player_level, leashed);

                if(!moving && walker)
                {
                    for(int tries = 0; tries < 4 && !moving; ++tries)
                    {
                        begin_walk(npc, player_x, player_y);
                        moving = npc_step(npc, all_npcs, npc.dir, speed, player_x, player_y, player_level, leashed);
                    }
                }
                else if(!moving)
                {
                    begin_wait(npc);
                }

                if(moving && --npc.timer <= 0)
                {
                    if(walker) { begin_walk(npc, player_x, player_y); }
                    else       { begin_wait(npc); }
                }
            }
        }
        else
        {
            return;
        }

        const bool run_frames = moving && npc.running;
        if(moving)
        {
            if(++npc.anim_timer >= (run_frames ? 5 : 8)) { npc.anim_timer = 0; npc.step = (npc.step + 1) % 4; }
        }
        else
        {
            npc.step = 0;
            npc.anim_timer = 0;
        }

        const int wanted = first_frame(npc.dir, run_frames) + walk_cycle[npc.step];
        if(wanted != npc.shown)
        {
            npc.shown = wanted;
            if(npc.sprite) { npc.sprite->set_tiles(npc.def->sprite_item->tiles_item(), wanted); }
        }
    }

    void face_player(Npc& npc, int player_x, int player_y)
    {
        const int dx = player_x - npc.x.integer();
        const int dy = player_y - npc.y.integer();
        if(abs_int(dx) > abs_int(dy)) { npc.dir = dx < 0 ? LEFT : RIGHT; }
        else                          { npc.dir = dy < 0 ? UP : DOWN; }

        npc.step = 0;
        npc.shown = first_frame(npc.dir, false);
        if(npc.sprite) { npc.sprite->set_tiles(npc.def->sprite_item->tiles_item(), npc.shown); }
    }
}

#endif
