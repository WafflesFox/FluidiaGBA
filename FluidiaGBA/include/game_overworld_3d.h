#ifndef GAME_OVERWORLD_3D_H
#define GAME_OVERWORLD_3D_H

// 3D Overworld v3: hardware Mode 7 floor with real tile textures, polygon shapes in a small framebuffer,
// scaled sprites for characters/trees, and a frustum + bounding-box cull tuned to what the camera really sees.

#include "bn_assert.h"
#include "bn_display.h"
#include "bn_affine_bg_pa_register_hbe_ptr.h"
#include "bn_affine_bg_dx_register_hbe_ptr.h"
#include "bn_affine_bg_dy_register_hbe_ptr.h"
#include "bn_span.h"
#include "bn_bpp_mode.h"

namespace
{
    namespace detail3d
    {
        alignas(4) BN_DATA_EWRAM uint8_t fb[80][120] = {};
        BN_DATA_EWRAM int16_t floor_pa[bn::display::height()] = {};
        BN_DATA_EWRAM int     floor_dx[bn::display::height()] = {};
        BN_DATA_EWRAM int     floor_dy[bn::display::height()] = {};
    }

    struct Cam3D
    {
        int cam_back, cam_h, sin_p, cos_p, focal, cy;
    };

    constexpr Cam3D map_cam3d(int map_id)
    {
        switch(map_id)
        {
            case MAP_HOUSE:  return Cam3D{ 66, 56, 158, 201, 96, 42 };
            case MAP_WORLD2: return Cam3D{ 78, 46, 115, 229, 92, 44 };
            case MAP_WORLD:  return Cam3D{ 72, 64, 178, 184, 96, 40 };      // 44 degrees
            default:         return Cam3D{ 82, 42,  96, 237, 92, 46 };
        }
    }

    struct Box3D
    {
        int x0, y0, x1, y1;
        int h_base, h_top;
        uint8_t kind;         // 0 = house, 1 = rock / grassy block
    };

    constexpr Box3D world_boxes3d[] =
    {
        { 40 * T, 38 * T + 8, 44 * T, 41 * T + 8, 0, 26, 0 },       // the house (door at tile 41,41)
        { 0, 0, 64 * T, 2 * T, 0, 34, 1 },                          // north / south border cliffs
        { 0, 62 * T, 64 * T, 64 * T, 0, 34, 1 },
        { 0, 2 * T, 2 * T, 31 * T + 8, 0, 28, 1 },                  // west / east, with a gap for the road (warps!)
        { 0, 34 * T + 8, 2 * T, 62 * T, 0, 28, 1 },
        { 62 * T, 2 * T, 64 * T, 31 * T + 8, 0, 28, 1 },
        { 62 * T, 34 * T + 8, 64 * T, 62 * T, 0, 28, 1 },
        { 16 * T, 40 * T, 20 * T, 43 * T, 0, 22, 1 },               // rock outcrops (blocked in world_layout.h)
        { 50 * T, 27 * T, 54 * T, 30 * T, 0, 24, 1 },
    };

    class Overworld3D
    {
    public:
        static constexpr int FB_W = 120;
        static constexpr int FB_H = 80;
        static constexpr int CX = 60;
        static constexpr int MAX_TREES = 14;
        static constexpr int SCALE_BUCKETS = 8;
        static constexpr int FLOOR_TILES = 35;     // see make_tile(): 0 empty, 1-8 grass, 9-12 dark, 13-18 dirt, 19-20 grass edge,
        //                  21-24 cobble, 25-28 sand, 29-34 water (animated)
        static constexpr int FAR_CAP = 380;
        static constexpr int WATER_FIRST = 29;

        bool active() const { return _active; }

        void start(int map_id = MAP_WORLD)
        {
            _cam = map_cam3d(map_id);
            _terrain = map_terrain(map_id);
            if(_active) { return; }
            _active = true;
            _frame = 0;
            _first = true;
            _sig = 0;
            _cwx = _cwy = 0;
            _ch = _cam.cam_h;
            _cam_z = 0;
            _far = FAR_CAP;
            _water_t = 0;

            _pal = bn::affine_bg_items::ow_3d_canvas.palette_item().create_palette();
            static constexpr bn::color pal3d[] =
            {
                bn::color( 0,  0,  0), bn::color(13, 24, 10), bn::color(11, 21,  9), bn::color( 9, 19,  7),
                bn::color(14, 22, 17), bn::color(26, 22, 15), bn::color(23, 19, 12), bn::color(21, 19, 16),
                bn::color( 8, 19, 28), bn::color( 5, 16, 24), bn::color(17, 26, 31), bn::color(30, 29, 26),
                bn::color(27, 25, 22), bn::color(22, 19, 17), bn::color(13, 10,  7), bn::color(26,  9,  7),
                bn::color(22,  6,  5), bn::color(16,  4,  4), bn::color(15,  9,  5), bn::color(16, 28, 31),
                bn::color( 4,  7,  5), bn::color(19, 17, 14), bn::color(16, 13, 11), bn::color(12, 10,  8),
                bn::color(12, 23, 10), bn::color(23, 17, 10), bn::color(15, 10,  6), bn::color(24, 20, 13),
                bn::color(17, 14, 10), bn::color(21, 15,  9),
                bn::color( 0,  0,  0), bn::color( 0,  0,  0),                                           // 30, 31 spare
                bn::color(11, 22,  8), bn::color(13, 25,  9), bn::color( 8, 18,  6), bn::color(17, 28, 11),   // 32-35 grass
                bn::color( 0,  0,  0),                                                                  // 36 spare
                bn::color(22, 17, 10), bn::color(25, 20, 12), bn::color(19, 14,  8), bn::color(28, 24, 16), bn::color(14, 11, 8),  // 37-41 dirt
                bn::color(20, 20, 19), bn::color(17, 17, 17), bn::color(14, 14, 14), bn::color( 9,  9, 10),    // 42-45 cobble
                bn::color(29, 26, 17), bn::color(27, 23, 14), bn::color(24, 20, 11), bn::color(31, 29, 21),    // 46-49 sand
                bn::color( 3, 12, 22), bn::color( 5, 16, 26), bn::color( 9, 22, 30), bn::color(22, 30, 31), bn::color(26, 30, 31),  // 50-54 water, foam
                bn::color(30,  6,  6), bn::color(31, 27,  4), bn::color(31, 31, 31), bn::color(30, 14, 22),    // 55-58 flowers
                bn::color( 8, 17,  6), bn::color( 6, 14,  5), bn::color(10, 20,  8),                           // 59-61 forest floor
                bn::color( 0,  0,  0), bn::color( 0,  0,  0),
            };
            static_assert(sizeof(pal3d) / sizeof(pal3d[0]) % 16 == 0, "pal3d must be a multiple of 16 colors");
            bn::bg_palette_item pal3d_item(bn::span<const bn::color>(pal3d), bn::bpp_mode::BPP_8);
            _pal = bn::bg_palette_ptr::create(pal3d_item);
            // for(int i = 0; i < 62; ++i) { _pal->set_color(i, pal3d[i]); }

            build_floor_layer();      // first: its tiles want the low part of the charblock
            build_fb_layer();

            for(int b = 0; b < SCALE_BUCKETS; ++b)
            {
                _tree_mats.push_back(bn::sprite_affine_mat_ptr::create());
                _tree_mats.back().set_scale(bn::fixed(0.55) + bn::fixed(b) * bn::fixed(0.10));
            }
            for(int b = 0; b < SCALE_BUCKETS; ++b)
            {
                _char_mats.push_back(bn::sprite_affine_mat_ptr::create());
                _char_mats.back().set_scale(bn::fixed(0.5) + bn::fixed(b) * bn::fixed(0.1));
            }
            for(int i = 0; i < MAX_TREES; ++i)
            {
                bn::sprite_ptr sp = bn::sprite_items::ow_tree.create_sprite(0, 0);
                sp.set_bg_priority(1);
                sp.set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                sp.set_visible(false);
                _trees.push_back(sp);
            }
        }

        void clear()
        {
            if(!_active) { return; }
            _active = false;
            _trees.clear();
            _tree_mats.clear();
            _char_mats.clear();
            _fl_pa_hbe.reset();
            _fl_dx_hbe.reset();
            _fl_dy_hbe.reset();
            _floor_bg.reset();
            _fl_map.reset();
            _fl_tiles.reset();
            _fb_bg.reset();
            _fb_map.reset();
            _fb_tiles.reset();
            _pal.reset();
            _fb_base = -1;
        }

        void restore_sprites(bn::ivector<Npc>& npcs)
        {
            for(Npc& n : npcs) { restore_sprite(n.sprite); }
        }

        static void restore_sprite(bn::sprite_ptr& sp)
        {
            if(sp.affine_mat())
            {
                sp.remove_affine_mat();
                sp.set_double_size_mode(bn::sprite_double_size_mode::DISABLED);
            }
            sp.set_bg_priority(1);
        }

        void snap_camera(bn::fixed px, bn::fixed py, int pz = 0)
        {
            _cam_x = px;
            _cam_y = py;
            _cam_z = pz;
            _first = true;
        }

        void update(bn::fixed px, bn::fixed py, int dir, bool moving,
                    bn::sprite_ptr& waffle, bn::ivector<Npc>& npcs,
                    bool has_remote, bn::sprite_ptr& remote_sp, bn::fixed rx, bn::fixed ry,
                    bool paused_or_busy, int player_z = 0)
        {
            if(!_active) { return; }
            (void)paused_or_busy;

            bn::fixed lead_x = 0, lead_y = 0;
            if(moving)
            {
                if(dir == LEFT)       { lead_x = -10; }
                else if(dir == RIGHT) { lead_x =  10; }
                else if(dir == UP)    { lead_y = -8;  }
                else                  { lead_y =  8;  }
            }
            _cam_x += (px + lead_x - _cam_x) / 5;
            _cam_y += (py + lead_y - _cam_y) / 5;
            _cam_z += (bn::fixed(player_z) - _cam_z) / 6;

            const int cwx = _cam_x.integer();
            const int cwy = _cam_y.integer() + _cam.cam_back;
            const int ch  = _cam.cam_h + _cam_z.integer();

            const bool rows_dirty = _first || ch != _ch;
            const bool cam_moved  = rows_dirty || cwx != _cwx || cwy != _cwy;
            _cwx = cwx; _cwy = cwy; _ch = ch;
            ++_frame;

            int sig = px.integer() * 7 + py.integer() * 13 + player_z * 3 + (has_remote ? rx.integer() * 5 + ry.integer() : 0);
            for(const Npc& n : npcs) { sig += n.x.integer() * 5 + n.y.integer() * 11; }

            if(cam_moved) { update_floor(rows_dirty); }
            if(cam_moved || sig != _sig)
            {
                _sig = sig;
                render_fb(npcs, has_remote, rx.integer(), ry.integer(), px.integer(), py.integer(), player_z);
                upload_fb();
            }
            _first = false;

            if(_frame % 6 == 0) { animate_water(); }

            // ---------------- sprites ----------------
            int sx = 0, sy = 0, sz = 0;
            const int feet_y = py.integer() + 12;
            const bool player_ok = project(px.integer(), feet_y, player_z, sx, sy, sz);
            const int pvz = (sz > 0) ? sz : 100;
            if(player_ok && !hidden_behind(px.integer(), feet_y, player_z))
            {
                waffle.set_visible(true);
                waffle.set_bg_priority(terrain_under_bridge(_terrain, px.integer(), feet_y, player_z) ? 3 : 1);
                waffle.set_position(sx, sy - 14);
                waffle.set_z_order(sz);
            }
            else { waffle.set_visible(false); }

            auto place_char = [&](bn::sprite_ptr& sp, int wx, int wy)
            {
                int csx = 0, csy = 0, csz = 0;
                if(!project(wx, wy + 12, 0, csx, csy, csz) || hidden_behind(wx, wy + 12, 0))
                {
                    sp.set_visible(false);
                    return;
                }
                int bucket = (pvz * 100 / csz - 50) / 10;
                if(bucket < 0) { bucket = 0; }
                if(bucket >= SCALE_BUCKETS) { bucket = SCALE_BUCKETS - 1; }
                const bn::fixed sc = bn::fixed(0.5) + bn::fixed(bucket) * bn::fixed(0.1);
                sp.set_affine_mat(_char_mats[bucket]);
                sp.set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                sp.set_bg_priority(terrain_under_bridge(_terrain, wx, wy + 12, 0) ? 3 : 1);
                sp.set_position(bn::fixed(csx), bn::fixed(csy) - 14 * sc);
                sp.set_z_order(csz);
                sp.set_visible(true);
            };
            for(Npc& n : npcs) { place_char(n.sprite, n.x.integer(), n.y.integer()); }
            if(has_remote) { place_char(remote_sp, rx.integer(), ry.integer()); }
            else { remote_sp.set_visible(false); }

            int used_trees = 0;
            for(int i = 0; i < world::tree_count && used_trees < MAX_TREES; ++i)
            {
                const int twx = world::trees[i].tx * T + 8;
                const int twy = world::trees[i].ty * T + 8;
                const int dy_m = _cwy - twy;
                if(dy_m < 8 || dy_m > _far + 16) { continue; }               // behind us / past the last visible floor row
                if(abs_int(twx - _cwx) > dy_m * 3 / 5 + 24) { continue; }    // outside the view cone
                if(!project(twx, twy, 0, sx, sy, sz)) { continue; }
                if(hidden_behind(twx, twy, 0)) { continue; }

                bn::sprite_ptr& sp = _trees[used_trees++];
                int bucket = (160 - sz) * SCALE_BUCKETS / 150;
                if(bucket < 0) { bucket = 0; }
                if(bucket >= SCALE_BUCKETS) { bucket = SCALE_BUCKETS - 1; }
                sp.set_affine_mat(_tree_mats[bucket]);
                sp.set_position(sx, sy - (13 + bucket * 2));
                sp.set_z_order(sz);
                sp.set_visible(true);
            }
            for(int k = used_trees; k < MAX_TREES; ++k) { _trees[k].set_visible(false); }
        }

    private:
        struct P { int x, y; };
        struct DrawItem { uint8_t type; uint8_t idx; int dist; };     // 0 box, 1 plateau, 2 ramp, 3 bridge

        static inline bool s_dither = false;

        // ---------------------------------------------------------------- textures

        static uint32_t hash2(int x, int y, int s)
        {
            uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(s) * 2246822519u + 1013904223u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return h ^ (h >> 16);
        }

        // one 8x8 8bpp tile, drawn pixel by pixel from palette indices (see the palette in start())
        static void make_tile(uint8_t* o, int id, int frame)
        {
            for(int y = 0; y < 8; ++y)
            {
                for(int x = 0; x < 8; ++x)
                {
                    const int r = int(hash2(x, y, id) % 100);
                    uint8_t c = 0;
                    if(id >= 1 && id <= 8)                 // grass
                    {
                        c = 32;
                        if(r < 22) { c = 33; } else if(r < 30) { c = 34; }
                        if(r >= 95) { c = 35; }
                    }
                    else if(id <= 12)                      // forest floor
                    {
                        c = 60;
                        if(r < 25) { c = 59; } else if(r < 45) { c = 61; }
                        if(r >= 96) { c = 33; }
                    }
                    else if(id <= 16)                      // dirt
                    {
                        c = 38;
                        if(r < 20) { c = 37; } else if(r < 34) { c = 39; } else if(r >= 96) { c = 41; }
                    }
                    else if(id <= 18)                      // dirt with grass specks (path edge)
                    {
                        c = 38;
                        if(r < 20) { c = 37; } else if(r < 34) { c = 39; }
                        if(hash2(x, y, id + 50) % 100 < 16) { c = (r & 1) ? 33 : 32; }
                    }
                    else if(id <= 20)                      // grass with dirt specks (next to a path)
                    {
                        c = 32;
                        if(r < 22) { c = 33; } else if(r < 30) { c = 34; }
                        if(hash2(x, y, id + 50) % 100 < 14) { c = (r & 1) ? 37 : 38; }
                    }
                    else if(id <= 24)                      // cobblestones
                    {
                        const int j = (id - 21) % 3;
                        const int jx = (y >= 4) ? ((1 + j + 4) & 7) : ((1 + j) & 7);
                        c = 42;
                        if(r < 28) { c = 43; } else if(r < 38) { c = 44; }
                        if(y == 0 || y == 4 || x == jx) { c = 45; }
                    }
                    else if(id <= 28)                      // sand
                    {
                        c = 47;
                        if(r < 22) { c = 46; } else if(r < 36) { c = 48; } else if(r >= 97) { c = 49; }
                        if(((x + 2 * y + id) & 7) == 0 && r < 60) { c = 48; }
                    }
                    else                                   // water (29-32) and shoreline foam (33-34), animated
                    {
                        const int w = (x * 2 + y * 2 + frame + id * 5) & 15;
                        c = 51;
                        if(w < 2) { c = 52; } else if(w >= 12) { c = 50; }
                        if(hash2(x, y, id + (frame >> 2)) % 36 == 0) { c = 53; }
                        if(id >= 33 && hash2(x, y, id * 3 + (frame >> 1)) % 100 < 26) { c = 54; }
                    }
                    o[y * 8 + x] = c;
                }
            }
            if(id >= 6 && id <= 8)                         // flowers
            {
                static constexpr uint8_t fcol[3] = { 55, 56, 57 };
                for(int k = 0; k < 2; ++k)
                {
                    const int fx = int(hash2(k, 1, id) % 7);
                    const int fy = int(hash2(k, 2, id) % 6);
                    o[fy * 8 + fx] = fcol[(id - 6 + k) % 3];
                    o[(fy + 1) * 8 + fx] = 34;
                }
            }
            else if(id >= 1 && id <= 5)                    // a grass tuft
            {
                const int tx = int(hash2(7, 1, id) % 7);
                const int ty = int(hash2(7, 2, id) % 6);
                o[ty * 8 + tx] = 35;
                o[(ty + 1) * 8 + tx] = 34;
                o[(ty + 1) * 8 + tx + 1] = 33;
            }
        }

        static void write_floor_tile(bn::span<bn::tile> s, int id, int frame)
        {
            alignas(4) uint8_t px[64];
            make_tile(px, id, frame);
            const uint32_t* w = reinterpret_cast<const uint32_t*>(px);
            for(int i = 0; i < 8; ++i) { s[id * 2].data[i] = w[i]; s[id * 2 + 1].data[i] = w[8 + i]; }
        }

        // which tile goes on an 8x8 cell: material + a per-cell hash for variety + the neighbours for edges
        static int tile_for(int cx, int cy)
        {
            const uint32_t h = hash2(cx, cy, 99);
            const int m = world::mat_at(cx >> 1, cy >> 1);
            const int n0 = world::mat_at((cx - 1) >> 1, cy >> 1);
            const int n1 = world::mat_at((cx + 1) >> 1, cy >> 1);
            const int n2 = world::mat_at(cx >> 1, (cy - 1) >> 1);
            const int n3 = world::mat_at(cx >> 1, (cy + 1) >> 1);
            switch(m)
            {
                case world::M_DARK:  return 9 + int(h % 4);
                case world::M_PATH:
                    if(n0 == world::M_GRASS || n1 == world::M_GRASS || n2 == world::M_GRASS || n3 == world::M_GRASS) { return 17 + int(h & 1); }
                    return 13 + int(h % 4);
                case world::M_STONE: return 21 + int(h % 4);
                case world::M_SAND:  return 25 + int(h % 4);
                case world::M_WATER:
                    if(n0 != world::M_WATER || n1 != world::M_WATER || n2 != world::M_WATER || n3 != world::M_WATER) { return 33 + int(h & 1); }
                    return 29 + int(h % 4);
                default:
                    if(n0 == world::M_PATH || n1 == world::M_PATH || n2 == world::M_PATH || n3 == world::M_PATH) { return 19 + int(h & 1); }
                    if(h % 100 < 7) { return 6 + int((h >> 8) % 3); }
                    return 1 + int((h >> 8) % 5);
            }
        }

        void animate_water()
        {
            if(!_fl_tiles) { return; }
            auto tv = _fl_tiles->vram();
            if(!tv) { return; }
            ++_water_t;
            for(int id = WATER_FIRST; id < FLOOR_TILES; ++id) { write_floor_tile(*tv, id, _water_t); }
        }

        // ---------------------------------------------------------------- the floor (hardware Mode 7)

        void build_floor_layer()
        {
            _fl_tiles = bn::affine_bg_tiles_ptr::allocate(FLOOR_TILES * 2);
            auto tv = _fl_tiles->vram();
            BN_ASSERT(tv, "no vram for floor tiles");
            for(int id = 0; id < FLOOR_TILES; ++id)
            {
                if(id == 0)
                {
                    bn::span<bn::tile> s = *tv;
                    for(int i = 0; i < 8; ++i) { s[0].data[i] = 0; s[1].data[i] = 0; }
                }
                else { write_floor_tile(*tv, id, 0); }
            }
            const int base = int((reinterpret_cast<uintptr_t>(tv->data()) & 0x3FFF) >> 6);
            BN_ASSERT(base + FLOOR_TILES <= 256, "floor tiles landed too high in the charblock");

            _fl_map = bn::affine_bg_map_ptr::allocate(bn::size(128, 128), *_fl_tiles, *_pal);
            auto mv = _fl_map->vram();
            BN_ASSERT(mv, "no vram for floor map");
            uint16_t* m16 = reinterpret_cast<uint16_t*>(mv->data());
            for(int cy = 0; cy < 128; ++cy)
            {
                for(int cx = 0; cx < 128; cx += 2)
                {
                    m16[(cy * 128 + cx) / 2] = uint16_t((base + tile_for(cx, cy)) | ((base + tile_for(cx + 1, cy)) << 8));
                }
            }

            for(int i = 0; i < bn::display::height(); ++i)
            {
                detail3d::floor_pa[i] = 0;
                detail3d::floor_dx[i] = 0;
                detail3d::floor_dy[i] = SKY_DY;
            }
            _floor_bg = bn::affine_bg_ptr::create(0, 0, *_fl_map);
            _floor_bg->set_priority(3);
            _floor_bg->set_wrapping_enabled(false);
            _fl_pa_hbe = bn::affine_bg_pa_register_hbe_ptr::create(*_floor_bg, detail3d::floor_pa);
            _fl_dx_hbe = bn::affine_bg_dx_register_hbe_ptr::create(*_floor_bg, detail3d::floor_dx);
            _fl_dy_hbe = bn::affine_bg_dy_register_hbe_ptr::create(*_floor_bg, detail3d::floor_dy);
        }

        // per framebuffer row: ground distance + scale. Also finds how far the camera can actually see (_far).
        void rebuild_rows()
        {
            int far = 0;
            for(int r = 0; r < FB_H; ++r)
            {
                _row_ok[r] = false;
                const int dy_s = _cam.cy - r;
                const int denom = _cam.sin_p * _cam.focal - dy_s * _cam.cos_p;
                if(denom <= 8) { continue; }
                const int ry_m = _ch * (_cam.cos_p * _cam.focal + dy_s * _cam.sin_p) / denom;
                if(ry_m < 0 || ry_m > FAR_CAP) { continue; }
                const int vz = (ry_m * _cam.cos_p + _ch * _cam.sin_p) >> 8;
                const int du = (vz << 8) / _cam.focal;
                _row_ry[r] = int16_t(ry_m);
                _row_pa[r] = int16_t(du / 2);
                _row_ok[r] = true;
                if(ry_m > far) { far = ry_m; }
            }
            _far = far + 24;          // at 44 degrees this is ~190 instead of 380
        }

        void update_floor(bool rows_dirty)
        {
            if(rows_dirty) { rebuild_rows(); }
            const int cx256 = _cwx * 256;
            for(int r = 0; r < FB_H; ++r)
            {
                int pa = 0, dx = 0, dy = SKY_DY;
                if(_row_ok[r])
                {
                    pa = _row_pa[r];
                    dx = cx256 - 120 * pa;
                    dy = (_cwy - _row_ry[r]) * 256;
                }
                const int l = r * 2;
                detail3d::floor_pa[l] = detail3d::floor_pa[l + 1] = int16_t(pa);
                detail3d::floor_dx[l] = detail3d::floor_dx[l + 1] = dx;
                detail3d::floor_dy[l] = detail3d::floor_dy[l + 1] = dy;
            }
            if(rows_dirty) { _fl_pa_hbe->reload_values_ref(); }
            _fl_dx_hbe->reload_values_ref();
            _fl_dy_hbe->reload_values_ref();
        }

        // ---------------------------------------------------------------- the shape layer

        void build_fb_layer()
        {
            _fb_tiles = bn::affine_bg_tiles_ptr::allocate(302);
            if(auto tv = _fb_tiles->vram())
            {
                bn::span<bn::tile> s = *tv;
                for(int i = 0; i < s.size(); ++i) { for(int w = 0; w < 8; ++w) { s[i].data[w] = 0; } }
            }
            _fb_map = bn::affine_bg_map_ptr::allocate(bn::size(16, 16), *_fb_tiles, *_pal);
            _fb_base = -1;
            sync_fb_map();
            _fb_bg = bn::affine_bg_ptr::create(8, 48, *_fb_map);
            _fb_bg->set_priority(2);
            _fb_bg->set_scale(2);
            _fb_bg->set_wrapping_enabled(false);
        }

        void sync_fb_map()
        {
            if(!_fb_tiles || !_fb_map) { return; }
            auto tv = _fb_tiles->vram();
            auto mv = _fb_map->vram();
            if(!tv || !mv) { return; }
            const int base = int((reinterpret_cast<uintptr_t>(tv->data()) & 0x3FFF) >> 6);
            if(base == _fb_base) { return; }
            _fb_base = base;
            uint16_t* m16 = reinterpret_cast<uint16_t*>(mv->data());
            for(int ty = 0; ty < 16; ++ty)
            {
                for(int tx = 0; tx < 16; tx += 2)
                {
                    const uint16_t c0 = (ty < 10 && tx < 15)     ? uint16_t(base + 1 + ty * 15 + tx)     : 0;
                    const uint16_t c1 = (ty < 10 && tx + 1 < 15) ? uint16_t(base + 1 + ty * 15 + tx + 1) : 0;
                    m16[(ty * 16 + tx) / 2] = c0 | uint16_t(c1 << 8);
                }
            }
        }

        void upload_fb()
        {
            auto vram_opt = _fb_tiles->vram();
            if(!vram_opt) { return; }
            sync_fb_map();
            bn::span<bn::tile> vram = *vram_opt;
            for(int ty = 0; ty < 10; ++ty)
            {
                for(int tx = 0; tx < 15; ++tx)
                {
                    uint32_t* dst = vram[(1 + ty * 15 + tx) * 2].data;
                    const uint32_t* src = reinterpret_cast<const uint32_t*>(&detail3d::fb[ty * 8][tx * 8]);
                    for(int ly = 0; ly < 8; ++ly)
                    {
                        dst[ly * 2]     = src[0];
                        dst[ly * 2 + 1] = src[1];
                        src += 30;
                    }
                }
            }
        }

        // ---------------------------------------------------------------- projection

        P pt(int wx, int wy, int wh) const
        {
            const int rx_w = wx - _cwx;
            const int ry_m = _cwy - wy;
            const int rz_u = wh - _ch;
            int vz = (ry_m * _cam.cos_p - rz_u * _cam.sin_p) >> 8;
            if(vz < 10) { vz = 10; }
            const int vy = (rz_u * _cam.cos_p + ry_m * _cam.sin_p) >> 8;
            int sx = CX + (rx_w * _cam.focal) / vz;
            int sy = _cam.cy - (vy * _cam.focal) / vz;
            if(sx < -3000) { sx = -3000; } else if(sx > 3000) { sx = 3000; }
            if(sy < -3000) { sy = -3000; } else if(sy > 3000) { sy = 3000; }
            return P{ sx, sy };
        }

        bool project(int wx, int wy, int wh, int& out_sx, int& out_sy, int& out_z) const
        {
            const int rx_w = wx - _cwx;
            const int ry_m = _cwy - wy;
            if(ry_m > _far + 24) { return false; }                       // beyond the last visible floor row
            const int rz_u = wh - _ch;
            const int vz = (ry_m * _cam.cos_p - rz_u * _cam.sin_p) >> 8;
            if(vz < 12 || vz > 360) { return false; }
            const int vy = (rz_u * _cam.cos_p + ry_m * _cam.sin_p) >> 8;
            const int sx120 = CX + (rx_w * _cam.focal) / vz;
            const int sy80  = _cam.cy - (vy * _cam.focal) / vz;
            out_sx = (sx120 - CX) * 2;
            out_sy = (sy80 - (FB_H / 2)) * 2;
            out_z  = vz;
            return (out_sx > -150 && out_sx < 150 && out_sy > -110 && out_sy < 110);
        }

        bool hidden_behind(int wx, int wy, int wz) const
        {
            auto test = [&](int x0, int x1, int y1, int h_top, int margin) -> bool
            {
                if(wy >= y1 || wx < x0 - margin || wx > x1 + margin || wz >= h_top) { return false; }
                const int D = _cwy - y1;
                if(D <= 0 || D > _far + 40) { return false; }
                const int hr = h_top - wz;
                const int Hc = _ch - wz;
                const int shadow = (hr >= Hc) ? 9999 : (hr * D / (Hc - hr));
                return (y1 - wy) <= shadow;
            };
            for(const Box3D& b : world_boxes3d)
            {
                if(test(b.x0, b.x1, b.y1, b.h_top + (b.kind == 0 ? 16 : 0), 4)) { return true; }
            }
            if(_terrain)
            {
                for(int i = 0; i < _terrain->plateau_count; ++i)
                {
                    const TPlateau& p = _terrain->plateaus[i];
                    if(test(p.tx0 * T, p.tx1 * T, p.ty1 * T, LEVEL_H, 0)) { return true; }
                }
            }
            return false;
        }

        // ---------------------------------------------------------------- polygon filling

        static void hline(int y, int x0, int x1, uint8_t col)
        {
            if(y < 0 || y >= FB_H) { return; }
            if(x0 > x1) { const int t = x0; x0 = x1; x1 = t; }
            if(x1 < 0 || x0 >= FB_W) { return; }
            if(x0 < 0) { x0 = 0; }
            if(x1 >= FB_W) { x1 = FB_W - 1; }
            uint8_t* row = detail3d::fb[y];
            if(s_dither)
            {
                for(int x = x0; x <= x1; ++x) { if(((x + y) & 1) == 0) { row[x] = col; } }
                return;
            }
            while(x0 <= x1 && (x0 & 3)) { row[x0++] = col; }
            const uint32_t w = uint32_t(col) * 0x01010101u;
            while(x0 + 3 <= x1) { *reinterpret_cast<uint32_t*>(row + x0) = w; x0 += 4; }
            while(x0 <= x1) { row[x0++] = col; }
        }

        static void fill_tri(P a, P b, P c, uint8_t col)
        {
            if(a.y > b.y) { const P t = a; a = b; b = t; }
            if(b.y > c.y) { const P t = b; b = c; c = t; }
            if(a.y > b.y) { const P t = a; a = b; b = t; }
            if(c.y < 0 || a.y >= FB_H || a.y == c.y) { return; }

            const int s02 = ((c.x - a.x) << 16) / (c.y - a.y);
            const int s01 = (b.y > a.y) ? ((b.x - a.x) << 16) / (b.y - a.y) : 0;
            const int s12 = (c.y > b.y) ? ((c.x - b.x) << 16) / (c.y - b.y) : 0;

            const int ys = a.y < 0 ? 0 : a.y;
            const int ye = c.y >= FB_H ? FB_H - 1 : c.y;
            int xa = (a.x << 16) + int((long long)s02 * (ys - a.y));
            bool first_seg = ys < b.y;
            int sb = first_seg ? s01 : s12;
            int xb = first_seg ? (a.x << 16) + int((long long)s01 * (ys - a.y))
            : (b.x << 16) + int((long long)s12 * (ys - b.y));
            for(int y = ys; y <= ye; ++y)
            {
                if(first_seg && y >= b.y) { first_seg = false; xb = b.x << 16; sb = s12; }
                hline(y, xa >> 16, xb >> 16, col);
                xa += s02;
                xb += sb;
            }
        }

        static void fill_quad(P a, P b, P c, P d, uint8_t col)
        {
            fill_tri(a, b, c, col);
            fill_tri(a, c, d, col);
        }

        // a quad with a second, dithered colour on top = a cheap texture
        static void fill_quad_tex(P a, P b, P c, P d, uint8_t col, uint8_t col2)
        {
            fill_quad(a, b, c, d, col);
            s_dither = true;
            fill_quad(a, b, c, d, col2);
            s_dither = false;
        }

        // ---------------------------------------------------------------- scene drawing

        void draw_shadow(int wx, int wy, int wh, int rad)
        {
            const int ry_m = _cwy - wy;
            if(ry_m < 14 || ry_m > _far) { return; }
            const int vz = (ry_m * _cam.cos_p - (wh - _ch) * _cam.sin_p) >> 8;
            if(vz < 12) { return; }
            const P c = pt(wx, wy, wh);
            const int r = (rad * _cam.focal) / vz;
            if(r < 1 || c.x + r < 0 || c.x - r >= FB_W || c.y < 0 || c.y >= FB_H) { return; }
            hline(c.y, c.x - r, c.x + r, 20);
            if(r >= 3) { hline(c.y - 1, c.x - r + 1, c.x + r - 1, 20); hline(c.y + 1, c.x - r + 1, c.x + r - 1, 20); }
        }

        void draw_box(const Box3D& b)
        {
            P c[8];
            c[0] = pt(b.x0, b.y1, b.h_base); c[1] = pt(b.x1, b.y1, b.h_base);
            c[2] = pt(b.x1, b.y0, b.h_base); c[3] = pt(b.x0, b.y0, b.h_base);
            c[4] = pt(b.x0, b.y1, b.h_top);  c[5] = pt(b.x1, b.y1, b.h_top);
            c[6] = pt(b.x1, b.y0, b.h_top);  c[7] = pt(b.x0, b.y0, b.h_top);

            const bool rock = (b.kind == 1);
            const uint8_t c_front = rock ? 21 : 11;
            const uint8_t c_side  = rock ? 23 : 13;
            const uint8_t c_cap   = rock ? 24 : 16;

            if(_cwx < b.x0)
            {
                if(rock) { fill_quad_tex(c[3], c[0], c[4], c[7], c_side, 22); } else { fill_quad(c[3], c[0], c[4], c[7], c_side); }
            }
            if(_cwx > b.x1)
            {
                if(rock) { fill_quad_tex(c[1], c[2], c[6], c[5], c_side, 22); } else { fill_quad(c[1], c[2], c[6], c[5], c_side); }
            }
            if(_cwy > b.y1)
            {
                if(rock) { fill_quad_tex(c[0], c[1], c[5], c[4], c_front, 22); } else { fill_quad(c[0], c[1], c[5], c[4], c_front); }
                if(!rock)
                {
                    fill_quad(pt(41 * T + 2, b.y1, 0), pt(41 * T + 14, b.y1, 0),
                              pt(41 * T + 14, b.y1, 15), pt(41 * T + 2, b.y1, 15), 18);          // door
                    const int wxs[2] = { b.x0 + 5, b.x1 - 14 };
                    for(int wx_off : wxs)
                    {
                        fill_quad(pt(wx_off, b.y1, 10), pt(wx_off + 9, b.y1, 10),
                                  pt(wx_off + 9, b.y1, 19), pt(wx_off, b.y1, 19), 19);
                    }
                }
            }

            if(!rock)
            {
                const int r_mid_y = (b.y0 + b.y1) / 2;
                const int r_peak  = b.h_top + 16;
                const P r0 = pt(b.x0 - 2, r_mid_y, r_peak);
                const P r1 = pt(b.x1 + 2, r_mid_y, r_peak);
                const P o0 = pt(b.x0 - 3, b.y1 + 2, b.h_top - 1);
                const P o1 = pt(b.x1 + 3, b.y1 + 2, b.h_top - 1);
                const P o2 = pt(b.x1 + 3, b.y0 - 2, b.h_top - 1);
                const P o3 = pt(b.x0 - 3, b.y0 - 2, b.h_top - 1);
                if(_cwx < b.x0) { fill_tri(c[7], c[4], r0, 12); }
                if(_cwx > b.x1) { fill_tri(c[5], c[6], r1, 12); }
                fill_quad(o3, o2, r1, r0, 17);
                fill_quad_tex(o0, o1, r1, r0, 15, 16);
            }
            else
            {
                fill_quad_tex(c[4], c[5], c[6], c[7], c_cap, 33);      // grassy top
            }
        }

        void draw_ramp(const TRamp& r)
        {
            const int X0 = r.tx0 * T, X1 = r.tx1 * T, Y0 = r.ty0 * T, Y1 = r.ty1 * T, L = LEVEL_H;
            const uint8_t TOP = 27, TOP2 = 39, SIDE = 28;
            switch(r.up)
            {
                case RIGHT:
                    if(_cwy > Y1) { fill_tri(pt(X0, Y1, 0), pt(X1, Y1, 0), pt(X1, Y1, L), SIDE); }
                    fill_quad_tex(pt(X0, Y1, 0), pt(X0, Y0, 0), pt(X1, Y0, L), pt(X1, Y1, L), TOP, TOP2);
                    break;
                case LEFT:
                    if(_cwy > Y1) { fill_tri(pt(X1, Y1, 0), pt(X0, Y1, 0), pt(X0, Y1, L), SIDE); }
                    fill_quad_tex(pt(X1, Y1, 0), pt(X1, Y0, 0), pt(X0, Y0, L), pt(X0, Y1, L), TOP, TOP2);
                    break;
                case UP:
                    if(_cwx < X0) { fill_tri(pt(X0, Y1, 0), pt(X0, Y0, 0), pt(X0, Y0, L), SIDE); }
                    if(_cwx > X1) { fill_tri(pt(X1, Y1, 0), pt(X1, Y0, 0), pt(X1, Y0, L), SIDE); }
                    fill_quad_tex(pt(X0, Y1, 0), pt(X1, Y1, 0), pt(X1, Y0, L), pt(X0, Y0, L), TOP, TOP2);
                    break;
                default:
                    if(_cwx < X0) { fill_tri(pt(X0, Y0, 0), pt(X0, Y1, 0), pt(X0, Y1, L), SIDE); }
                    if(_cwx > X1) { fill_tri(pt(X1, Y0, 0), pt(X1, Y1, 0), pt(X1, Y1, L), SIDE); }
                    fill_quad_tex(pt(X0, Y0, 0), pt(X1, Y0, 0), pt(X1, Y1, L), pt(X0, Y1, L), TOP, TOP2);
                    break;
            }
        }

        void draw_rail(int X0, int X1, int Y, int H)
        {
            fill_quad(pt(X0, Y, H + 7), pt(X1, Y, H + 7), pt(X1, Y, H + 5), pt(X0, Y, H + 5), 14);
            const int xs[3] = { X0 + 1, (X0 + X1) / 2 - 1, X1 - 3 };
            for(int i = 0; i < 3; ++i)
            {
                fill_quad(pt(xs[i], Y, H + 7), pt(xs[i] + 2, Y, H + 7), pt(xs[i] + 2, Y, H), pt(xs[i], Y, H), 14);
            }
        }

        void draw_bridge(const TBridge& b)
        {
            const int X0 = b.tx0 * T, X1 = b.tx1 * T, Y0 = b.ty0 * T, Y1 = b.ty1 * T, H = LEVEL_H, TH = 5;

            s_dither = true;
            fill_quad(pt(X0, Y1, 0), pt(X1, Y1, 0), pt(X1, Y0, 0), pt(X0, Y0, 0), 20);          // shadow on the ground / water
            s_dither = false;

            if(b.solid_under)                                                                      // piers for the river bridge
            {
                const int pxs[2] = { X0 + 10, X1 - 13 };
                for(int px : pxs)
                {
                    fill_quad(pt(px, Y1 - 2, H - TH), pt(px + 3, Y1 - 2, H - TH), pt(px + 3, Y1 - 2, 0), pt(px, Y1 - 2, 0), 26);
                }
            }

            draw_rail(X0, X1, Y0, H);

            const int n = (X1 - X0) / 8 < 16 ? (X1 - X0) / 8 : 16;
            P south[17], north[17];
            for(int i = 0; i <= n; ++i)
            {
                south[i] = pt(X0 + i * 8, Y1, H);
                north[i] = pt(X0 + i * 8, Y0, H);
            }
            for(int i = 0; i < n; ++i) { fill_quad(south[i], south[i + 1], north[i + 1], north[i], (i & 1) ? 29 : 25); }

            if(_cwy > Y1) { fill_quad(pt(X0, Y1, H), pt(X1, Y1, H), pt(X1, Y1, H - TH), pt(X0, Y1, H - TH), 26); }
            draw_rail(X0, X1, Y1, H);
        }

        // ---------------------------------------------------------------- culling

        // 1) frustum: behind us, past the last visible floor row, or outside the cone the screen sees at that depth
        bool cull(int x0, int y0, int x1, int y1) const
        {
            const int dy_near = _cwy - y1;
            const int dy_far  = _cwy - y0;
            if(dy_far < 14 || dy_near > _far) { return true; }
            const int d = dy_far < _far ? dy_far : _far;
            const int vz = (d * _cam.cos_p + _ch * _cam.sin_p) >> 8;
            const int half = (CX * vz) / _cam.focal + 12;
            const int dx = _cwx < x0 ? x0 - _cwx : (_cwx > x1 ? _cwx - x1 : 0);
            return dx > half;
        }

        // 2) bounding box: project the 8 corners, skip it when the whole thing lands off the framebuffer
        bool bbox_offscreen(int x0, int y0, int x1, int y1, int h) const
        {
            int minx = 9999, maxx = -9999, miny = 9999, maxy = -9999;
            const int xs[2] = { x0, x1 };
            const int ys[2] = { y0, y1 };
            const int hs[2] = { 0, h };
            for(int a = 0; a < 2; ++a)
            {
                for(int b = 0; b < 2; ++b)
                {
                    for(int c = 0; c < 2; ++c)
                    {
                        const P p = pt(xs[a], ys[b], hs[c]);
                        if(p.x < minx) { minx = p.x; }
                        if(p.x > maxx) { maxx = p.x; }
                        if(p.y < miny) { miny = p.y; }
                        if(p.y > maxy) { maxy = p.y; }
                    }
                }
            }
            return maxx < 0 || minx >= FB_W || maxy < 0 || miny >= FB_H;
        }

        bool skip_item(int x0, int y0, int x1, int y1, int h) const
        {
            return cull(x0, y0, x1, y1) || bbox_offscreen(x0, y0, x1, y1, h);
        }

        void render_fb(const bn::ivector<Npc>& npcs, bool has_remote, int rx, int ry, int px, int py, int pz)
        {
            uint32_t* p = reinterpret_cast<uint32_t*>(&detail3d::fb[0][0]);
            for(int i = 0; i < FB_W * FB_H / 4; ++i) { p[i] = 0; }

            if(pz < 2) { draw_shadow(px, py + 12, 0, 6); }
            for(const Npc& n : npcs) { draw_shadow(n.x.integer(), n.y.integer() + 12, 0, 6); }
            if(has_remote) { draw_shadow(rx, ry + 12, 0, 6); }

            DrawItem items[24];
            int count = 0;
            const int box_count = sizeof(world_boxes3d) / sizeof(world_boxes3d[0]);
            for(int i = 0; i < box_count && count < 24; ++i)
            {
                const Box3D& b = world_boxes3d[i];
                if(!skip_item(b.x0, b.y0, b.x1, b.y1, b.h_top + (b.kind == 0 ? 16 : 0))) { items[count++] = DrawItem{ 0, uint8_t(i), _cwy - b.y0 }; }
            }
            if(_terrain)
            {
                for(int i = 0; i < _terrain->plateau_count && count < 24; ++i)
                {
                    const TPlateau& q = _terrain->plateaus[i];
                    if(!skip_item(q.tx0 * T, q.ty0 * T, q.tx1 * T, q.ty1 * T, LEVEL_H)) { items[count++] = DrawItem{ 1, uint8_t(i), _cwy - q.ty0 * T }; }
                }
                for(int i = 0; i < _terrain->ramp_count && count < 24; ++i)
                {
                    const TRamp& q = _terrain->ramps[i];
                    if(!skip_item(q.tx0 * T, q.ty0 * T, q.tx1 * T, q.ty1 * T, LEVEL_H)) { items[count++] = DrawItem{ 2, uint8_t(i), _cwy - q.ty0 * T }; }
                }
                for(int i = 0; i < _terrain->bridge_count && count < 24; ++i)
                {
                    const TBridge& q = _terrain->bridges[i];
                    if(!skip_item(q.tx0 * T, q.ty0 * T, q.tx1 * T, q.ty1 * T, LEVEL_H + 7)) { items[count++] = DrawItem{ 3, uint8_t(i), _cwy - q.ty0 * T }; }
                }
            }
            for(int a = 1; a < count; ++a)
            {
                const DrawItem k = items[a];
                int b = a - 1;
                while(b >= 0 && items[b].dist < k.dist) { items[b + 1] = items[b]; --b; }
                items[b + 1] = k;
            }
            for(int i = 0; i < count; ++i)
            {
                const DrawItem& it = items[i];
                switch(it.type)
                {
                    case 0: draw_box(world_boxes3d[it.idx]); break;
                    case 1:
                    {
                        const TPlateau& q = _terrain->plateaus[it.idx];
                        draw_box(Box3D{ q.tx0 * T, q.ty0 * T, q.tx1 * T, q.ty1 * T, 0, LEVEL_H, 1 });
                        break;
                    }
                    case 2: draw_ramp(_terrain->ramps[it.idx]); break;
                    default: draw_bridge(_terrain->bridges[it.idx]); break;
                }
            }

            if(pz >= 2) { draw_shadow(px, py + 12, pz, 6); }
        }

        // ---------------------------------------------------------------- data

        static constexpr int SKY_DY = -(2000 * 256);

        bool _active = false;
        bool _first = true;
        int _fb_base = -1;
        int _frame = 0;
        int _sig = 0;
        int _water_t = 0;
        int _far = FAR_CAP;
        int _cwx = 0, _cwy = 0, _ch = 64;
        Cam3D _cam = map_cam3d(MAP_WORLD);
        const TerrainDef* _terrain = nullptr;
        bn::fixed _cam_x = 0;
        bn::fixed _cam_y = 0;
        bn::fixed _cam_z = 0;

        int16_t _row_pa[FB_H] = {};
        int16_t _row_ry[FB_H] = {};
        bool    _row_ok[FB_H] = {};

        bn::optional<bn::bg_palette_ptr> _pal;
        bn::optional<bn::affine_bg_tiles_ptr> _fl_tiles;
        bn::optional<bn::affine_bg_map_ptr>   _fl_map;
        bn::optional<bn::affine_bg_ptr>       _floor_bg;
        bn::optional<bn::affine_bg_pa_register_hbe_ptr> _fl_pa_hbe;
        bn::optional<bn::affine_bg_dx_register_hbe_ptr> _fl_dx_hbe;
        bn::optional<bn::affine_bg_dy_register_hbe_ptr> _fl_dy_hbe;
        bn::optional<bn::affine_bg_tiles_ptr> _fb_tiles;
        bn::optional<bn::affine_bg_map_ptr>   _fb_map;
        bn::optional<bn::affine_bg_ptr>       _fb_bg;
        bn::vector<bn::sprite_affine_mat_ptr, SCALE_BUCKETS> _tree_mats;
        bn::vector<bn::sprite_affine_mat_ptr, SCALE_BUCKETS> _char_mats;
        bn::vector<bn::sprite_ptr, MAX_TREES> _trees;
    };
}

#endif
