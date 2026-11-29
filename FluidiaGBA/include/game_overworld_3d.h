#ifndef GAME_OVERWORLD_3D_H
#define GAME_OVERWORLD_3D_H

// ================================================================================================
// 3D Overworld v2
//   * FLOOR  = hardware Mode 7: an affine BG whose pa/dx/dy are rewritten every scanline (HBlank).
//              The CPU only fills ~160 numbers per frame, and only when the camera moved.
//   * SHAPES = cliffs, ramps, bridges, house: polygons in a small 120x80 framebuffer shown as a second
//              affine BG (scaled 2x), rebuilt only when something moved.
//   * Characters/trees = scaled sprites, as before.
// Two affine BGs means Butano uses display mode 2, so there is no regular sky BG in 3D any more.
// ================================================================================================

#include "bn_assert.h"
#include "bn_display.h"
#include "bn_affine_bg_pa_register_hbe_ptr.h"
#include "bn_affine_bg_dx_register_hbe_ptr.h"
#include "bn_affine_bg_dy_register_hbe_ptr.h"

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
        int cam_back;   // pixels south of the player
        int cam_h;      // height above ground
        int sin_p;      // Q8 sin(pitch)
        int cos_p;      // Q8 cos(pitch)
        int focal;      // perspective focal length
        int cy;         // horizon row in the 120x80 buffer
    };

    constexpr Cam3D map_cam3d(int map_id)
    {
        switch(map_id)
        {
            case MAP_HOUSE:  return Cam3D{ 66, 56, 158, 201, 96, 42 };
            case MAP_WORLD2: return Cam3D{ 78, 46, 115, 229, 92, 44 };
            case MAP_WORLD3:  return Cam3D{ 72, 64, 178, 184, 96, 40 };
            default:         return Cam3D{ 82, 42,  96, 237, 92, 46 };
        }
    }

    struct Box3D
    {
        int x0, y0, x1, y1;
        int h_base, h_top;
        uint8_t kind;         // 0 = house, 1 = cliff
    };

    struct TreePos { int wx, wy; };

    constexpr Box3D world_boxes3d[] =
    {
        { 40 * T, 38 * T + 8, 44 * T, 41 * T + 8, 0, 26, 0 },       // Waffles' house
        { 35 * T, 11 * T, 54 * T, 14 * T, 0, 34, 1 },               // north cliff ridge
        { 30 * T, 26 * T, 34 * T, 29 * T, 0, 22, 1 },
        { 53 * T, 56 * T, 58 * T, 60 * T, 0, 24, 1 },
        { 0, 22 * T, 2 * T, 31 * T + 8, 0, 28, 1 },
        { 0, 34 * T + 8, 2 * T, 44 * T, 0, 28, 1 },
        { 62 * T, 22 * T, 64 * T, 31 * T + 8, 0, 28, 1 },
        { 62 * T, 34 * T + 8, 64 * T, 44 * T, 0, 28, 1 },
    };

    constexpr TreePos world_trees3d[] =
    {
        { 36 * T, 41 * T }, { 38 * T, 43 * T }, { 46 * T, 42 * T }, { 48 * T, 39 * T },
        { 28 * T, 38 * T }, { 24 * T, 35 * T }, { 20 * T, 30 * T }, { 24 * T, 27 * T },
        { 14 * T, 30 * T }, { 14 * T, 36 * T }, { 18 * T, 44 * T }, { 29 * T, 45 * T },
        { 34 * T, 22 * T }, { 56 * T, 20 * T }, { 58 * T, 28 * T }, { 55 * T, 36 * T },
        { 58 * T, 42 * T }, { 40 * T, 52 * T }, { 46 * T, 50 * T }, { 32 * T, 54 * T },
        { 12 * T, 42 * T }, { 8  * T, 35 * T }, { 49 * T, 31 * T }, { 26 * T, 19 * T },
    };

    class Overworld3D
    {
    public:
        static constexpr int FB_W = 120;
        static constexpr int FB_H = 80;
        static constexpr int CX = 60;
        static constexpr int MAX_TREES = 14;
        static constexpr int SCALE_BUCKETS = 8;
        static constexpr int FLOOR_TILES = 8;      // distinct 8x8 floor tiles (0 = empty)
        static constexpr int FAR_LIMIT = 380;      // the floor stops this far away (like before)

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

            // ONE palette shared by the floor and the shape layer (8bpp BGs share the whole palette)
            _pal = bn::affine_bg_items::ow_3d_canvas.palette_item().create_palette();
            static constexpr bn::color pal3d[30] =
            {
                bn::color( 0,  0,  0), bn::color(13, 24, 10), bn::color(11, 21,  9), bn::color( 9, 19,  7),
                bn::color(14, 22, 17), bn::color(26, 22, 15), bn::color(23, 19, 12), bn::color(21, 19, 16),
                bn::color( 8, 19, 28), bn::color( 5, 16, 24), bn::color(17, 26, 31), bn::color(30, 29, 26),
                bn::color(27, 25, 22), bn::color(22, 19, 17), bn::color(13, 10,  7), bn::color(26,  9,  7),
                bn::color(22,  6,  5), bn::color(16,  4,  4), bn::color(15,  9,  5), bn::color(16, 28, 31),
                bn::color( 4,  7,  5), bn::color(19, 17, 14), bn::color(16, 13, 11), bn::color(12, 10,  8),
                bn::color(12, 23, 10),
                bn::color(23, 17, 10),   // 25 plank light
                bn::color(15, 10,  6),   // 26 plank front
                bn::color(24, 20, 13),   // 27 ramp top (dirt)
                bn::color(17, 14, 10),   // 28 ramp side
                bn::color(21, 15,  9),   // 29 plank alt
            };
            for(int i = 0; i < 30; ++i) { _pal->set_color(i, pal3d[i]); }

            build_fb_layer();
            build_floor_layer();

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

        // Call BEFORE clear() when going back to a 2D map: takes the shrink mats off the NPC sprites.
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
            _cam_z += (bn::fixed(player_z) - _cam_z) / 6;     // the camera climbs with the player

            const int cwx = _cam_x.integer();
            const int cwy = _cam_y.integer() + _cam.cam_back;
            const int ch  = _cam.cam_h + _cam_z.integer();

            const bool rows_dirty = _first || ch != _ch;
            const bool cam_moved  = rows_dirty || cwx != _cwx || cwy != _cwy;
            _cwx = cwx; _cwy = cwy; _ch = ch;
            ++_frame;

            // anything that is drawn INTO the framebuffer (shadows) and moved?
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

            // cheap water shimmer: wiggle one palette entry
            if((_frame & 15) == 0 && _pal)
            {
                _pal->set_color(9, ((_frame >> 4) & 1) ? bn::color(7, 18, 26) : bn::color(5, 16, 24));
            }

            // ---------------- sprites ----------------
            int sx = 0, sy = 0, sz = 0;
            const int feet_y = py.integer() + 12;
            const bool player_ok = project(px.integer(), feet_y, player_z, sx, sy, sz);
            const int pvz = (sz > 0) ? sz : 100;                         // the player's depth = scale 1.0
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
                int bucket = (pvz * 100 / csz - 50) / 10;                // scale 0.5 .. 1.2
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
            const int tree_count = sizeof(world_trees3d) / sizeof(world_trees3d[0]);
            for(int i = 0; i < tree_count && used_trees < MAX_TREES; ++i)
            {
                const TreePos& tp = world_trees3d[i];
                const int dy_m = _cwy - tp.wy;
                if(dy_m < 8 || dy_m > 340) { continue; }
                if(abs_int(tp.wx - _cwx) > dy_m + 32) { continue; }
                if(!project(tp.wx, tp.wy, 0, sx, sy, sz)) { continue; }
                if(hidden_behind(tp.wx, tp.wy, 0)) { continue; }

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
        struct DrawItem { uint8_t type; uint8_t idx; int far; };     // type: 0 box, 1 plateau, 2 ramp, 3 bridge

        static inline bool s_dither = false;     // true = only every other pixel is written (soft shadows)

        // ---------------------------------------------------------------- the floor (hardware Mode 7)

        // 8x8 floor cell -> tile id (1,2 grass checker, 3 dark/blocked, 4,5 road, 6,7 water)
        static int floor_tile(int cx, int cy)
        {
            const int tx = cx >> 1;
            const int ty = cy >> 1;
            const bool walk = world::walkable[ty * world::tiles_w + tx] != 0;
            const int par = (cx ^ cy) & 1;
            if(ty >= 12 && ty <= 22 && !walk && tx >= 34 && tx <= 53) { return 6 + par; }
            if((walk && (ty == 32 || ty == 33)) || (ty >= 42 && ty <= 44 && tx >= 40 && tx <= 42)) { return 4 + par; }
            return walk ? 1 + par : 3;
        }

        void build_floor_layer()
        {
            static constexpr uint8_t tile_color[FLOOR_TILES] = { 0, 1, 2, 3, 5, 6, 8, 9 };

            _fl_tiles = bn::affine_bg_tiles_ptr::allocate(FLOOR_TILES * 2);   // 8bpp tile = 2 bn::tile
            auto tv = _fl_tiles->vram();
            BN_ASSERT(tv, "no vram for floor tiles");
            bn::span<bn::tile> s = *tv;
            for(int t = 0; t < FLOOR_TILES; ++t)
            {
                const uint32_t w = uint32_t(tile_color[t]) * 0x01010101u;
                for(int i = 0; i < 8; ++i) { s[t * 2].data[i] = w; s[t * 2 + 1].data[i] = w; }
            }
            // map cells are CHARBLOCK-absolute (see the old sync_map): tile position inside its 16KB charblock
            const int base = int((reinterpret_cast<uintptr_t>(tv->data()) & 0x3FFF) >> 6);
            BN_ASSERT(base + FLOOR_TILES <= 256, "floor tiles landed too high in the charblock");

            _fl_map = bn::affine_bg_map_ptr::allocate(bn::size(128, 128), *_fl_tiles, *_pal);
            auto mv = _fl_map->vram();
            BN_ASSERT(mv, "no vram for floor map");
            uint16_t* m16 = reinterpret_cast<uint16_t*>(mv->data());         // VRAM: 16-bit writes only
            for(int cy = 0; cy < 128; ++cy)
            {
                for(int cx = 0; cx < 128; cx += 2)
                {
                    m16[(cy * 128 + cx) / 2] = uint16_t((base + floor_tile(cx, cy)) |
                    ((base + floor_tile(cx + 1, cy)) << 8));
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
            _floor_bg->set_wrapping_enabled(false);        // outside the map = transparent (also hides the sky rows)
            _fl_pa_hbe = bn::affine_bg_pa_register_hbe_ptr::create(*_floor_bg, detail3d::floor_pa);
            _fl_dx_hbe = bn::affine_bg_dx_register_hbe_ptr::create(*_floor_bg, detail3d::floor_dx);
            _fl_dy_hbe = bn::affine_bg_dy_register_hbe_ptr::create(*_floor_bg, detail3d::floor_dy);
        }

        // For every framebuffer row: how far away the floor is there, and how many world pixels one screen pixel covers.
        // Only depends on the camera HEIGHT, so it is redone only when that changes (climbing).
        void rebuild_rows()
        {
            for(int r = 0; r < FB_H; ++r)
            {
                _row_ok[r] = false;
                const int dy_s = _cam.cy - r;
                const int denom = _cam.sin_p * _cam.focal - dy_s * _cam.cos_p;
                if(denom <= 8) { continue; }
                const int ry_m = _ch * (_cam.cos_p * _cam.focal + dy_s * _cam.sin_p) / denom;
                if(ry_m < 0 || ry_m > FAR_LIMIT) { continue; }
                const int vz = (ry_m * _cam.cos_p + _ch * _cam.sin_p) >> 8;
                const int du = (vz << 8) / _cam.focal;            // world px per framebuffer px (8.8)
                _row_ry[r] = int16_t(ry_m);
                _row_pa[r] = int16_t(du / 2);                     // the framebuffer is shown 2x, so per SCREEN px
                _row_ok[r] = true;
            }
        }

        // Per frame: only a multiply per row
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
                    dx = cx256 - 120 * pa;                        // screen x = 120 is the camera's column
                    dy = (_cwy - _row_ry[r]) * 256;
                }
                const int l = r * 2;                              // one framebuffer row = two screen lines
                detail3d::floor_pa[l] = detail3d::floor_pa[l + 1] = int16_t(pa);
                detail3d::floor_dx[l] = detail3d::floor_dx[l + 1] = dx;
                detail3d::floor_dy[l] = detail3d::floor_dy[l + 1] = dy;
            }
            if(rows_dirty) { _fl_pa_hbe->reload_values_ref(); }
            _fl_dx_hbe->reload_values_ref();
            _fl_dy_hbe->reload_values_ref();
        }

        // ---------------------------------------------------------------- the shape layer (framebuffer BG)

        void build_fb_layer()
        {
            _fb_tiles = bn::affine_bg_tiles_ptr::allocate(302);      // 151 8bpp tiles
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

        // sprite projection: screen position (centre origin, 2x) + depth. false = off screen
        bool project(int wx, int wy, int wh, int& out_sx, int& out_sy, int& out_z) const
        {
            const int rx_w = wx - _cwx;
            const int ry_m = _cwy - wy;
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

        // Is a point hidden behind a house / cliff / plateau, as seen from the camera?
        bool hidden_behind(int wx, int wy, int wz) const
        {
            auto test = [&](int x0, int x1, int y1, int h_top, int margin) -> bool
            {
                if(wy >= y1 || wx < x0 - margin || wx > x1 + margin || wz >= h_top) { return false; }
                const int hr = h_top - wz;
                const int D = _cwy - y1;
                if(D <= 0) { return false; }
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

        // 16.16 edge stepping: 3 divisions per triangle instead of 2 per scanline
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

        // ---------------------------------------------------------------- scene drawing

        void draw_shadow(int wx, int wy, int wh, int rad)
        {
            const int ry_m = _cwy - wy;
            if(ry_m < 14 || ry_m > 260) { return; }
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

            const uint8_t c_front = (b.kind == 0) ? 11 : 21;
            const uint8_t c_side  = (b.kind == 0) ? 13 : 23;
            const uint8_t c_cap   = (b.kind == 0) ? 16 : 24;

            if(_cwx < b.x0) { fill_quad(c[3], c[0], c[4], c[7], c_side); }
            if(_cwx > b.x1) { fill_quad(c[1], c[2], c[6], c[5], c_side); }
            if(_cwy > b.y1)
            {
                fill_quad(c[0], c[1], c[5], c[4], c_front);
                if(b.kind == 0)
                {
                    fill_quad(pt(41 * T + 2, b.y1, 0), pt(41 * T + 14, b.y1, 0),
                              pt(41 * T + 14, b.y1, 15), pt(41 * T + 2, b.y1, 15), 18);          // door
                    const int wxs[2] = { b.x0 + 5, b.x1 - 14 };
                    for(int wx_off : wxs)                                                        // windows
                    {
                        fill_quad(pt(wx_off, b.y1, 10), pt(wx_off + 9, b.y1, 10),
                                  pt(wx_off + 9, b.y1, 19), pt(wx_off, b.y1, 19), 19);
                    }
                }
            }

            if(b.kind == 0)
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
                fill_quad(o0, o1, r1, r0, 15);
            }
            else
            {
                fill_quad(c[4], c[5], c[6], c[7], c_cap);
            }
        }

        // a SLOPE: the top surface climbs from height 0 to LEVEL_H toward `up`; the exposed side is a triangle
        void draw_ramp(const TRamp& r)
        {
            const int X0 = r.tx0 * T, X1 = r.tx1 * T, Y0 = r.ty0 * T, Y1 = r.ty1 * T, L = LEVEL_H;
            const uint8_t TOP = 27, SIDE = 28;
            switch(r.up)
            {
                case RIGHT:
                    if(_cwy > Y1) { fill_tri(pt(X0, Y1, 0), pt(X1, Y1, 0), pt(X1, Y1, L), SIDE); }
                    fill_quad(pt(X0, Y1, 0), pt(X0, Y0, 0), pt(X1, Y0, L), pt(X1, Y1, L), TOP);
                    break;
                case LEFT:
                    if(_cwy > Y1) { fill_tri(pt(X1, Y1, 0), pt(X0, Y1, 0), pt(X0, Y1, L), SIDE); }
                    fill_quad(pt(X1, Y1, 0), pt(X1, Y0, 0), pt(X0, Y0, L), pt(X0, Y1, L), TOP);
                    break;
                case UP:
                    if(_cwx < X0) { fill_tri(pt(X0, Y1, 0), pt(X0, Y0, 0), pt(X0, Y0, L), SIDE); }
                    if(_cwx > X1) { fill_tri(pt(X1, Y1, 0), pt(X1, Y0, 0), pt(X1, Y0, L), SIDE); }
                    fill_quad(pt(X0, Y1, 0), pt(X1, Y1, 0), pt(X1, Y0, L), pt(X0, Y0, L), TOP);
                    break;
                default:    // DOWN
                    if(_cwx < X0) { fill_tri(pt(X0, Y0, 0), pt(X0, Y1, 0), pt(X0, Y1, L), SIDE); }
                    if(_cwx > X1) { fill_tri(pt(X1, Y0, 0), pt(X1, Y1, 0), pt(X1, Y1, L), SIDE); }
                    fill_quad(pt(X0, Y0, 0), pt(X1, Y0, 0), pt(X1, Y1, L), pt(X0, Y1, L), TOP);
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

        // a bridge deck at LEVEL_H: dithered shadow on the ground, planks, front face and rails
        void draw_bridge(const TBridge& b)
        {
            const int X0 = b.tx0 * T, X1 = b.tx1 * T, Y0 = b.ty0 * T, Y1 = b.ty1 * T, H = LEVEL_H, TH = 5;

            s_dither = true;
            fill_quad(pt(X0, Y1, 0), pt(X1, Y1, 0), pt(X1, Y0, 0), pt(X0, Y0, 0), 20);
            s_dither = false;

            draw_rail(X0, X1, Y0, H);                                  // back rail

            const int n = (X1 - X0) / 8 < 16 ? (X1 - X0) / 8 : 16;     // planks, 8 px wide
            P south[17], north[17];
            for(int i = 0; i <= n; ++i)
            {
                south[i] = pt(X0 + i * 8, Y1, H);
                north[i] = pt(X0 + i * 8, Y0, H);
            }
            for(int i = 0; i < n; ++i) { fill_quad(south[i], south[i + 1], north[i + 1], north[i], (i & 1) ? 29 : 25); }

            if(_cwy > Y1) { fill_quad(pt(X0, Y1, H), pt(X1, Y1, H), pt(X1, Y1, H - TH), pt(X0, Y1, H - TH), 26); }
            draw_rail(X0, X1, Y1, H);                                  // front rail
        }

        bool cull(int x0, int y0, int x1, int y1) const
        {
            const int dy_near = _cwy - y1;
            const int dy_far  = _cwy - y0;
            if(dy_far < 14 || dy_near > 360) { return true; }
            const int d_ref = dy_near > 16 ? dy_near : 16;
            return abs_int((x0 + x1) / 2 - _cwx) > d_ref * 13 / 10 + (x1 - x0) / 2 + 20;
        }

        void render_fb(const bn::ivector<Npc>& npcs, bool has_remote, int rx, int ry, int px, int py, int pz)
        {
            uint32_t* p = reinterpret_cast<uint32_t*>(&detail3d::fb[0][0]);
            for(int i = 0; i < FB_W * FB_H / 4; ++i) { p[i] = 0; }

            // shadows of things standing on the ground go UNDER the shapes
            if(pz < 2) { draw_shadow(px, py + 12, 0, 6); }
            for(const Npc& n : npcs) { draw_shadow(n.x.integer(), n.y.integer() + 12, 0, 6); }
            if(has_remote) { draw_shadow(rx, ry + 12, 0, 6); }

            // collect what is on screen, then draw it far -> near
            DrawItem items[24];
            int count = 0;
            const int box_count = sizeof(world_boxes3d) / sizeof(world_boxes3d[0]);
            for(int i = 0; i < box_count && count < 24; ++i)
            {
                const Box3D& b = world_boxes3d[i];
                if(!cull(b.x0, b.y0, b.x1, b.y1)) { items[count++] = DrawItem{ 0, uint8_t(i), _cwy - b.y0 }; }
            }
            if(_terrain)
            {
                for(int i = 0; i < _terrain->plateau_count && count < 24; ++i)
                {
                    const TPlateau& q = _terrain->plateaus[i];
                    if(!cull(q.tx0 * T, q.ty0 * T, q.tx1 * T, q.ty1 * T)) { items[count++] = DrawItem{ 1, uint8_t(i), _cwy - q.ty0 * T }; }
                }
                for(int i = 0; i < _terrain->ramp_count && count < 24; ++i)
                {
                    const TRamp& q = _terrain->ramps[i];
                    if(!cull(q.tx0 * T, q.ty0 * T, q.tx1 * T, q.ty1 * T)) { items[count++] = DrawItem{ 2, uint8_t(i), _cwy - q.ty0 * T }; }
                }
                for(int i = 0; i < _terrain->bridge_count && count < 24; ++i)
                {
                    const TBridge& q = _terrain->bridges[i];
                    if(!cull(q.tx0 * T, q.ty0 * T, q.tx1 * T, q.ty1 * T)) { items[count++] = DrawItem{ 3, uint8_t(i), _cwy - q.ty0 * T }; }
                }
            }
            for(int a = 1; a < count; ++a)                              // insertion sort, biggest distance first
            {
                const DrawItem k = items[a];
                int b = a - 1;
                while(b >= 0 && items[b].far < k.far) { items[b + 1] = items[b]; --b; }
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

            if(pz >= 2) { draw_shadow(px, py + 12, pz, 6); }            // standing on a plateau / deck: on top of the shapes
        }

        // ---------------------------------------------------------------- data

        static constexpr int SKY_DY = -(2000 * 256);     // far outside the map = transparent

        bool _active = false;
        bool _first = true;
        int _fb_base = -1;
        int _frame = 0;
        int _sig = 0;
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
