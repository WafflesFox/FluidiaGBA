#ifndef BATTLE_REPLAY_H
#define BATTLE_REPLAY_H

#include <stdint.h>
#include "bn_sram.h"

namespace battle
{
    // SRAM Layout (32 KB total):
    //   0x0000 .. 0x0FFF (4 KB)  : SaveData + reserved for future save expansion
    //   0x1000 .. 0x3FFF (12 KB) : 3 Replay slots x 4096 bytes each
    //   0x4000 .. 0x7FFF (16 KB) : Free for future updates!
    constexpr int REPLAY_SLOT_COUNT   = 3;
    constexpr int REPLAY_SRAM_BASE    = 4096;
    constexpr int REPLAY_SLOT_BYTES   = 4096;
    constexpr int REPLAY_HEADER_BYTES = 64;
    constexpr int MAX_DBG_EVENTS      = 16;  // debug-menu actions logged per replay
    constexpr int MAX_REPLAY_RUNS     = (REPLAY_SLOT_BYTES - REPLAY_HEADER_BYTES - MAX_DBG_EVENTS * 4) / 4; // 992 RLE runs
    constexpr int HIGHLIGHT_FRAMES    = 600; // 10 seconds at 60 fps
    constexpr uint32_t REPLAY_MAGIC   = 0x52504C59u; // "RPLY"
    constexpr uint16_t REPLAY_VERSION = 2;

    // Debug-menu actions (AI off, forced move, target switch...) that change the simulation, so playback can redo them
    enum DbgEventKind { DBGE_AI_MODE, DBGE_FORCE_SLOT, DBGE_TARGET, DBGE_SKILL, DBGE_FILL_SMASH, DBGE_HEAL_ALL };
    struct DbgEvent { uint16_t frame; uint8_t kind; int8_t value; };
    static_assert(sizeof(DbgEvent) == 4, "DbgEvent must be 4 bytes");

    struct ReplayHeader
    {
        uint32_t magic;
        uint16_t version;
        uint16_t run_count;
        uint32_t total_frames;
        uint32_t seed;
        uint16_t highlight_start;
        uint16_t highlight_frames;
        int8_t   p1_idx;
        int8_t   foe_idx;
        int8_t   partner_idx;
        int8_t   foe2_idx;
        int8_t   stage_idx;
        int8_t   ctrl_idx;
        int8_t   net_mode;
        int8_t   winner;
        int8_t   cpu_skill;
        int8_t   tod;
        int16_t  buff_phys;
        int16_t  buff_magic;
        int16_t  buff_speed;
        int16_t  buff_jump;
        int16_t  buff_def;
        uint32_t checksum;
        uint16_t init_h0;
        uint8_t  dbg_count;
        uint8_t  pad[17];
    };
    static_assert(sizeof(ReplayHeader) == REPLAY_HEADER_BYTES, "ReplayHeader must be 64 bytes");

    struct ReplayData
    {
        ReplayHeader header;
        DbgEvent dbg[MAX_DBG_EVENTS];
        uint32_t runs[MAX_REPLAY_RUNS];
    };
    static_assert(sizeof(ReplayData) == REPLAY_SLOT_BYTES, "ReplayData must be 4096 bytes");

    inline uint32_t pack_run(uint16_t p0, uint16_t p1, uint16_t len)
    {
        return (uint32_t(p0 & 0x1FFu)) |
               (uint32_t(p1 & 0x1FFu) << 9) |
               (uint32_t(len & 0x3FFFu) << 18);
    }

    inline uint16_t run_p0(uint32_t r)  { return uint16_t(r & 0x1FFu); }
    inline uint16_t run_p1(uint32_t r)  { return uint16_t((r >> 9) & 0x1FFu); }
    inline uint16_t run_len(uint32_t r) { return uint16_t((r >> 18) & 0x3FFFu); }

    inline uint32_t replay_checksum(const ReplayData& d)
    {
        uint32_t h = 2166136261u;
        auto mix = [&h](uint32_t v) { h = (h ^ v) * 16777619u; };
        mix(d.header.magic);
        mix(d.header.version);
        mix(d.header.run_count);
        mix(d.header.total_frames);
        mix(d.header.seed);
        mix(d.header.highlight_start);
        mix(uint32_t(d.header.p1_idx) | (uint32_t(d.header.foe_idx) << 8) |
            (uint32_t(d.header.stage_idx) << 16) | (uint32_t(d.header.winner) << 24));
        const int n = d.header.run_count <= MAX_REPLAY_RUNS ? d.header.run_count : MAX_REPLAY_RUNS;
        for(int i = 0; i < n; ++i) { mix(d.runs[i]); }
        const int ne = d.header.dbg_count <= MAX_DBG_EVENTS ? d.header.dbg_count : MAX_DBG_EVENTS;
        for(int i = 0; i < ne; ++i)
        {
            mix(uint32_t(d.dbg[i].frame) | (uint32_t(d.dbg[i].kind) << 16) | (uint32_t(uint8_t(d.dbg[i].value)) << 24));
        }
        return h;
    }

    inline bool load_replay_header(int slot, ReplayHeader& dst)
    {
        if(slot < 0 || slot >= REPLAY_SLOT_COUNT) { return false; }
        const int offset = REPLAY_SRAM_BASE + slot * REPLAY_SLOT_BYTES;
        bn::sram::read_offset(dst, offset);
        return dst.magic == REPLAY_MAGIC && dst.version == REPLAY_VERSION &&
               dst.total_frames > 0 && dst.run_count <= MAX_REPLAY_RUNS &&
               dst.dbg_count <= MAX_DBG_EVENTS;
    }

    inline bool load_replay_slot(int slot, ReplayData& dst)
    {
        if(slot < 0 || slot >= REPLAY_SLOT_COUNT) { return false; }
        const int offset = REPLAY_SRAM_BASE + slot * REPLAY_SLOT_BYTES;
        bn::sram::read_offset(dst, offset);
        if(dst.header.magic != REPLAY_MAGIC || dst.header.version != REPLAY_VERSION ||
           dst.header.total_frames == 0 || dst.header.run_count > MAX_REPLAY_RUNS ||
           dst.header.dbg_count > MAX_DBG_EVENTS)
        {
            return false;
        }
        return dst.header.checksum == replay_checksum(dst);
    }

    inline void save_replay_slot(int slot, ReplayData& src)
    {
        if(slot < 0 || slot >= REPLAY_SLOT_COUNT) { return; }
        src.header.magic = REPLAY_MAGIC;
        src.header.version = REPLAY_VERSION;
        src.header.checksum = replay_checksum(src);
        const int offset = REPLAY_SRAM_BASE + slot * REPLAY_SLOT_BYTES;
        bn::sram::write_offset(src, offset);
    }

    inline void erase_replay_slot(int slot)
    {
        if(slot < 0 || slot >= REPLAY_SLOT_COUNT) { return; }
        ReplayHeader src = {};
        const int offset = REPLAY_SRAM_BASE + slot * REPLAY_SLOT_BYTES;
        bn::sram::write_offset(src, offset);
    }

    struct ReplayRecorder
    {
        ReplayData data = {};
        uint8_t score_ring[HIGHLIGHT_FRAMES] = {};
        bool block_ring[HIGHLIGHT_FRAMES] = {};
        int cur_sum = 0;
        int best_sum = -1;
        uint32_t best_start = 0;
        bool active = false;

        void begin(int p1_idx, int foe_idx, int partner_idx, int foe2_idx, int stage_idx,
                   unsigned seed, int ctrl_idx, int net_mode, int cpu_skill, int tod,
                   int b_phys, int b_magic, int b_spd, int b_jmp, int b_def)
        {
            data = ReplayData();
            data.header.magic = REPLAY_MAGIC;
            data.header.version = REPLAY_VERSION;
            data.header.seed = seed;
            data.header.p1_idx = int8_t(p1_idx);
            data.header.foe_idx = int8_t(foe_idx);
            data.header.partner_idx = int8_t(partner_idx);
            data.header.foe2_idx = int8_t(foe2_idx);
            data.header.stage_idx = int8_t(stage_idx);
            data.header.ctrl_idx = int8_t(ctrl_idx);
            data.header.net_mode = int8_t(net_mode);
            data.header.cpu_skill = int8_t(cpu_skill);
            data.header.tod = int8_t(tod);
            data.header.buff_phys = int16_t(b_phys);
            data.header.buff_magic = int16_t(b_magic);
            data.header.buff_speed = int16_t(b_spd);
            data.header.buff_jump = int16_t(b_jmp);
            data.header.buff_def = int16_t(b_def);
            for(int i = 0; i < HIGHLIGHT_FRAMES; ++i) { score_ring[i] = 0; block_ring[i] = false; }
            cur_sum = 0;
            best_sum = -1;
            best_start = 0;
            active = (p1_idx >= 0 && foe_idx >= 0 && stage_idx >= 0);
        }

        // a debug-menu action, stamped with the frame it happens before
        void log_debug(int kind, int value)
        {
            if(!active) { return; }
            const uint16_t fr = uint16_t(data.header.total_frames > 65535u ? 65535u : data.header.total_frames);
            const int n = data.header.dbg_count;
            if(n > 0 && kind <= DBGE_SKILL && data.dbg[n - 1].frame == fr && data.dbg[n - 1].kind == kind)
            {
                data.dbg[n - 1].value = int8_t(value);      // same setting changed again on the same frame
                return;
            }
            if(n >= MAX_DBG_EVENTS) { active = false; return; }   // too many tweaks: no replay for this fight
            data.dbg[n] = DbgEvent{ fr, uint8_t(kind), int8_t(value) };
            data.header.dbg_count = uint8_t(n + 1);
        }

        void record(uint16_t p0, uint16_t p1, int frame_score, bool unsafe_start)
        {
            if(!active) { return; }
            p0 &= 0x1FFu;
            p1 &= 0x1FFu;
            const int f = int(data.header.total_frames);
            const int r = data.header.run_count;
            if(r > 0 && run_p0(data.runs[r - 1]) == p0 && run_p1(data.runs[r - 1]) == p1 &&
               run_len(data.runs[r - 1]) < 16383)
            {
                const uint16_t nl = uint16_t(run_len(data.runs[r - 1]) + 1);
                data.runs[r - 1] = pack_run(p0, p1, nl);
            }
            else if(r < MAX_REPLAY_RUNS)
            {
                data.runs[r] = pack_run(p0, p1, 1);
                data.header.run_count = uint16_t(r + 1);
            }
            else
            {
                return;
            }

            const int slot = f % HIGHLIGHT_FRAMES;
            const uint8_t sc = uint8_t(frame_score > 255 ? 255 : (frame_score < 0 ? 0 : frame_score));
            cur_sum += int(sc) - int(score_ring[slot]);
            score_ring[slot] = sc;
            block_ring[slot] = unsafe_start;

            const uint32_t cand = (f >= HIGHLIGHT_FRAMES - 1) ? uint32_t(f - (HIGHLIGHT_FRAMES - 1)) : 0u;
            const bool cand_blocked = block_ring[cand % HIGHLIGHT_FRAMES];
            if(!cand_blocked && cur_sum >= best_sum)
            {
                best_sum = cur_sum;
                best_start = cand;
            }
            data.header.total_frames = uint32_t(f + 1);
        }

        void finalize(int winner)
        {
            data.header.winner = int8_t(winner);
            data.header.highlight_start = uint16_t(best_start > 65535u ? 65535u : best_start);
            const uint32_t rem = (data.header.total_frames > best_start)
                                 ? (data.header.total_frames - best_start) : 0u;
            data.header.highlight_frames = uint16_t(rem < HIGHLIGHT_FRAMES ? rem : HIGHLIGHT_FRAMES);
        }

        bool can_highlight() const
        {
            return active && data.header.total_frames >= 60;
        }
    };

    struct ReplayPlayer
    {
        int run_idx = 0;
        int run_off = 0;
        int dbg_idx = 0;
        uint32_t frame = 0;

        void reset()
        {
            run_idx = 0;
            run_off = 0;
            dbg_idx = 0;
            frame = 0;
        }

        // calls fn(event) for every debug action due at (or before) the next frame to be played
        template<class Fn>
        void apply_events(const ReplayData& d, Fn&& fn)
        {
            while(dbg_idx < d.header.dbg_count && d.dbg[dbg_idx].frame <= frame)
            {
                fn(d.dbg[dbg_idx]);
                ++dbg_idx;
            }
        }

        bool next(const ReplayData& d, uint16_t& p0, uint16_t& p1)
        {
            if(frame >= d.header.total_frames || run_idx >= d.header.run_count) { return false; }
            const uint32_t r = d.runs[run_idx];
            p0 = run_p0(r);
            p1 = run_p1(r);
            ++frame;
            if(++run_off >= int(run_len(r)))
            {
                run_off = 0;
                ++run_idx;
            }
            return true;
        }
    };
}

#endif
