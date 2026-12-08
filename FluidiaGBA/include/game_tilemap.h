#ifndef GAME_TILEMAP_H
#define GAME_TILEMAP_H

#include "bn_optional.h"
#include "bn_regular_bg_item.h"
#include "bn_regular_bg_map_cell.h"
#include "bn_regular_bg_map_item.h"
#include "bn_regular_bg_map_ptr.h"
#include "bn_regular_bg_ptr.h"
#include "bn_size.h"

namespace
{
    class StreamingTileLayer
    {
    public:
        void init(const bn::regular_bg_item& tileset, const uint8_t* grid, int map_w, int map_h, int priority)
        {
            unload();
            _tileset = &tileset;
            _grid = grid;
            _map_w = map_w;
            _map_h = map_h;
            _last_cx = -9999;
            _last_cy = -9999;

            for(int i = 0; i < 32 * 32; ++i) { _cells[i] = 0; }

            bn::regular_bg_map_item map_item(_cells[0], bn::size(32, 32));
            bn::regular_bg_item bg_item(tileset.tiles_item(), tileset.palette_item(), map_item);
            _bg = bg_item.create_bg(0, 0);
            _bg->set_priority(priority);
            _map = _bg->map();
        }

        void unload()
        {
            _map.reset();
            _bg.reset();
            _tileset = nullptr;
            _grid = nullptr;
            _last_cx = -9999;
            _last_cy = -9999;
        }

        void update(int cam_x, int cam_y, bool force = false)
        {
            if(!_bg || !_tileset || !_grid) { return; }

            const int left_px = cam_x - 120;
            const int top_px  = cam_y - 80;
            const int cx0 = left_px >= 0 ? (left_px >> 3) : 0;
            const int cy0 = top_px  >= 0 ? (top_px  >> 3) : 0;

            if(force || cx0 != _last_cx || cy0 != _last_cy)
            {
                _last_cx = cx0;
                _last_cy = cy0;

                const int max_cx = _map_w * 2;
                const int max_cy = _map_h * 2;
                const bn::regular_bg_map_item& ts_map = _tileset->map_item();
                const bn::regular_bg_map_cell empty_cell = ts_map.cell(0, 0);

                for(int row = 0; row < 22; ++row)
                {
                    const int wy = cy0 + row;
                    const int dst_row = (wy & 31) * 32;
                    if(wy < 0 || wy >= max_cy)
                    {
                        for(int col = 0; col < 32; ++col) { _cells[dst_row + ((cx0 + col) & 31)] = empty_cell; }
                        continue;
                    }

                    const int my = wy >> 1;
                    const int sy = wy & 1;
                    const uint8_t* grid_row = _grid + my * _map_w;

                    for(int col = 0; col < 32; ++col)
                    {
                        const int wx = cx0 + col;
                        const int dst_idx = dst_row + (wx & 31);
                        if(wx < 0 || wx >= max_cx)
                        {
                            _cells[dst_idx] = empty_cell;
                            continue;
                        }

                        const uint8_t mt = grid_row[wx >> 1];
                        if(mt == 0)
                        {
                            _cells[dst_idx] = empty_cell;
                        }
                        else
                        {
                            const int sx = wx & 1;
                            const int mt_col = (mt & 7) + ((mt >> 7) * 8);
                            const int mt_row = (mt >> 3) & 15;
                            const int tx = mt_col * 2 + sx;
                            const int ty = mt_row * 2 + sy;
                            _cells[dst_idx] = ts_map.cell(tx, ty);
                        }
                    }
                }
                _map->reload_cells_ref();
            }

            _bg->set_position(128 - cam_x, 128 - cam_y);
        }

    private:
        bn::regular_bg_map_cell _cells[32 * 32] = {};
        bn::optional<bn::regular_bg_ptr> _bg;
        bn::optional<bn::regular_bg_map_ptr> _map;
        const bn::regular_bg_item* _tileset = nullptr;
        const uint8_t* _grid = nullptr;
        int _map_w = 0;
        int _map_h = 0;
        int _last_cx = -9999;
        int _last_cy = -9999;
    };

    class OverworldMap
    {
    public:
        void load(int map_id, int cam_x, int cam_y)
        {
            unload();
            const MapDef& m = map_def(map_id);
            _map_w = m.tilemap->tiles_w * T;
            _map_h = m.tilemap->tiles_h * T;

            if(m.tilemap)
            {
                _is_tilemap = true;
                _ground_stream.init(*m.tilemap->tileset, m.tilemap->ground, m.tilemap->tiles_w, m.tilemap->tiles_h, 2);
                _top_stream.init(*m.tilemap->tileset, m.tilemap->over, m.tilemap->tiles_w, m.tilemap->tiles_h, 1);
                update(cam_x, cam_y, true);
            }
            else
            {
                _is_tilemap = false;
                _static_ground = m.ground_bg->create_bg(0, 0);
                _static_ground->set_priority(2);
                if(m.top_bg)
                {
                    _static_top = m.top_bg->create_bg(0, 0);
                    _static_top->set_priority(0);
                }
                update(cam_x, cam_y, true);
            }
        }

        void unload()
        {
            _ground_stream.unload();
            _top_stream.unload();
            _static_ground.reset();
            _static_top.reset();
            _is_tilemap = false;
        }

        void update(int cam_x, int cam_y, bool force = false)
        {
            if(_is_tilemap)
            {
                _ground_stream.update(cam_x, cam_y, force);
                _top_stream.update(cam_x, cam_y, force);
            }
            else if(_static_ground)
            {
                const bn::fixed bx = bn::fixed(_map_w / 2) - cam_x;
                const bn::fixed by = bn::fixed(_map_h / 2) - cam_y;
                _static_ground->set_position(bx, by);
                if(_static_top) { _static_top->set_position(bx, by); }
            }
        }

    private:
        StreamingTileLayer _ground_stream;
        StreamingTileLayer _top_stream;
        bn::optional<bn::regular_bg_ptr> _static_ground;
        bn::optional<bn::regular_bg_ptr> _static_top;
        bool _is_tilemap = false;
        int _map_w = 0;
        int _map_h = 0;
    };
}

#endif
