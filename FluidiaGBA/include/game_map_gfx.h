#ifndef GAME_MAP_GFX_H
#define GAME_MAP_GFX_H

// ================================================================================================
// map_defs[]: ONE entry per MapId (same order as the enum in game_maps.h).
//   name, tilemap (from the map file), warps (from the map file), music (nullptr = time-of-day music),
//   battle stage, battle music (nullptr = default), atmosphere (clouds / sunbeams), night_affected.
// ================================================================================================

namespace
{
    struct MapDef
    {
        const char* name;
        const TileMapDef* tilemap;
        const Warp* warps;
        int warp_count;
        const MusicTrack* music;
        const battle::StageDef* stage;
        const MusicTrack* btl_music;
        int atmosphere;
        bool night_affected;
        const TreeDef* trees = nullptr;     // (old tree sprites - the new maps draw trees with tiles)
        int tree_count = 0;
        const bn::regular_bg_item* ground_bg = nullptr;     // (old whole-picture maps, unused)
        const bn::regular_bg_item* top_bg = nullptr;
    };

    // (a house interior: all seven share one layout, but each has its own warp back to the right door)
#define HOME_MAP(label, warpset) \
        { label, &map_home::tilemap, warpset.w, warpset.count, &house_track, &interior_stage, nullptr, ATM_SUNBEAMS, false }

    constexpr MapDef map_defs[MAP_COUNT] =
    {
        { "Whisper Woods", &map_forest::tilemap, map_forest::warps.w, map_forest::warps.count, nullptr, &forest_stage, nullptr, ATM_CLOUDS, true, map_forest::trees, map_forest::tree_count },
        { "Fluidia Town",  &map_town::tilemap,   map_town::warps.w,   map_town::warps.count,   nullptr, &town_stage,   nullptr, ATM_CLOUDS, true, map_town::trees, map_town::tree_count },
        { "The Bar",       &map_bar::tilemap,    map_bar::warps.w,    map_bar::warps.count,    &house_track, &interior_stage, nullptr, ATM_SUNBEAMS, false },
        { "Battle Lobby",  &map_lobby::tilemap,  nullptr, 0, &house_track, &interior_stage, nullptr, ATM_NONE, false },
        HOME_MAP("Waffles' House", map_home::warps_waffles),
        HOME_MAP("Filip's House",  map_home::warps_filip),
        HOME_MAP("Umbreon's House",map_home::warps_umbreon),
        HOME_MAP("Harue's House",  map_home::warps_harue),
        HOME_MAP("Dain's House",   map_home::warps_dain),
        HOME_MAP("Rodgey's House", map_home::warps_rodgey),
        HOME_MAP("Dhenzel's House",map_home::warps_dhenzel),
    };

    inline const MapDef& map_def(int id)
    {
        return map_defs[(id >= 0 && id < MAP_COUNT) ? id : MAP_FOREST];
    }

    inline int map_width(int id)  { return map_def(id).tilemap->tiles_w * T; }
    inline int map_height(int id) { return map_def(id).tilemap->tiles_h * T; }
    inline const char* map_name(int id) { return map_def(id).name; }
    inline const battle::StageDef& map_stage(int id) { return *map_def(id).stage; }

    inline void play_battle_music(MusicPlayer& music, int map_id, int mood = 0)
    {
        const MapDef& m = map_def(map_id);
        if(m.btl_music == nullptr)
        {
            if(mood == 1)      { music.play_xm(bn::music_items::battle_winning); }
            else if(mood == 2) { music.play_xm(bn::music_items::battle_losing);  }
            else               { music.play_xm(bn::music_items::battle_normal);  }
        }
        else
        {
            music.play(*m.btl_music);
        }
    }
    inline bool map_is_tilemap(int) { return true; }
    inline bool map_night_affected(int id) { return map_def(id).night_affected; }

    inline bool map_walkable(int id, int px, int py)
    {
        const TileMapDef& tm = *map_def(id).tilemap;
        if(px < 0 || py < 0 || px >= tm.tiles_w * T || py >= tm.tiles_h * T) { return false; }
        uint8_t gk = 0, gl = 0, bl = 0;
        tm_cell_info(tm, (py / T) * tm.tiles_w + (px / T), gk, gl, bl);
        return gk != TK_SOLID;
    }

    inline bool map_can_step(int id, int cur_level, int cx, int cy, int nx, int ny)
    {
        return tm_can_step(*map_def(id).tilemap, cur_level, cx, cy, nx, ny);
    }
    inline int map_resolve_level(int id, int cur_level, int px, int py_feet)
    {
        return tm_resolve_level(*map_def(id).tilemap, cur_level, px, py_feet);
    }
    inline int map_default_level(int id, int px, int py_feet)
    {
        return tm_default_level(*map_def(id).tilemap, px, py_feet);
    }
    inline int map_bg_priority(int, int level) { return level >= 1 ? 1 : 2; }
    inline int map_bg_priority(int id, int px, int py_feet, int level)
    {
        return tm_bg_priority(*map_def(id).tilemap, px, py_feet, level);
    }

    inline const Warp* map_warps(int id, int& count)
    {
        const MapDef& m = map_def(id);
        count = m.warp_count;
        return m.warps;
    }

    inline void play_overworld_music(MusicPlayer& music, int map_id, int tod)
    {
        const MapDef& m = map_def(map_id);
        if(m.music == nullptr)
        {
            if(tod == phone::TOD_DUSK)       { music.play_xm(bn::music_items::overworld_dusk); }
            else if(tod == phone::TOD_NIGHT) { music.play_xm(bn::music_items::overworld_night); }
            else                             { music.play_xm(bn::music_items::overworld_day); }
        }
        else
        {
            music.play(*m.music);
        }
    }
}

#endif
