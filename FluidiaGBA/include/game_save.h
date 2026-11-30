#include "bn_sram.h"

namespace
{
    constexpr uint32_t SAVE_MAGIC   = 0x464C5544;   // "FLUD"
    constexpr uint32_t SAVE_VERSION = 5;
    constexpr int MAX_SAVE_OBJECTS  = 128;

    struct SaveData
    {
        uint32_t magic;
        uint32_t version;
        int map;
        int player_x, player_y;
        int player_level;
        int clock_minutes;
        NpcSave npcs[npc_count];
        uint8_t obj_starts[MAX_SAVE_OBJECTS];
        uint32_t checksum;
    };

    uint32_t save_checksum(const SaveData& d)
    {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(&d);
        uint32_t sum = 0;
        for(int i = 0; i < int(sizeof(SaveData) - sizeof(uint32_t)); ++i) { sum = sum * 31 + p[i]; }
        return sum;
    }

    void save_game(int map, int px, int py, int p_level, int clock_minutes)
    {
        SaveData d = {};
        d.magic = SAVE_MAGIC;
        d.version = SAVE_VERSION;
        d.map = map;
        d.player_x = px;
        d.player_y = py;
        d.player_level = p_level;
        d.clock_minutes = clock_minutes;
        for(int i = 0; i < npc_count; ++i) { d.npcs[i] = npc_save[i]; }
        const int n_obj = object_count < MAX_SAVE_OBJECTS ? object_count : MAX_SAVE_OBJECTS;
        for(int i = 0; i < n_obj; ++i) { d.obj_starts[i] = obj_start_node[i]; }
        d.checksum = save_checksum(d);
        bn::sram::write(d);
    }

    bool load_game(int& map, int& px, int& py, int& p_level, int& clock_minutes)
    {
        SaveData d;
        bn::sram::read(d);
        if(d.magic != SAVE_MAGIC || d.version != SAVE_VERSION || d.checksum != save_checksum(d)) { return false; }
        map = d.map;
        px = d.player_x;
        py = d.player_y;
        p_level = d.player_level;
        clock_minutes = (d.clock_minutes >= 0 && d.clock_minutes < 24 * 60) ? d.clock_minutes : (8 * 60);
        for(int i = 0; i < npc_count; ++i) { npc_save[i] = d.npcs[i]; }
        const int n_obj = object_count < MAX_SAVE_OBJECTS ? object_count : MAX_SAVE_OBJECTS;
        for(int i = 0; i < n_obj; ++i) { obj_start_node[i] = d.obj_starts[i]; }
        return true;
    }
}
