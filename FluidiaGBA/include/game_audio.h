#ifndef GAME_AUDIO_H
#define GAME_AUDIO_H

// ================================================================================================
// Music (chunked tracks + MusicPlayer) and sound effects (sfx)
//
// Part of main.cpp. Include it ONLY from main.cpp, after main.cpp's own #includes and in the order
// listed there: it uses everything main.cpp has declared before it.
// ================================================================================================

namespace
{
    constexpr int FRAME_US = 16743;   // one GBA frame is ~16.743 ms

    struct MusicTrack
    {
        const bn::sound_item* chunks;
        const int* chunk_us;            // length of each chunk in microseconds
        int count;
        bn::fixed volume;
    };

    template<int N>
    constexpr MusicTrack make_track(const bn::sound_item (&chunks)[N], const int (&lengths_us)[N], bn::fixed volume = 1)
    {
        return MusicTrack{ chunks, lengths_us, N, volume };
    }
    constexpr bn::sound_item house_chunks[] = { bn::sound_items::house_00, bn::sound_items::house_01,bn::sound_items::house_02,bn::sound_items::house_03,bn::sound_items::house_04,bn::sound_items::house_05,bn::sound_items::house_06};

    constexpr int house_us[] = { 18023500, 17998375, 17998312, 17998375, 17998375, 17998375, 6688375 };   // 7 chunks
    constexpr MusicTrack house_track = make_track(house_chunks, house_us);

    constexpr int BATTLE_NORMAL_ORDERS  = 8;
    constexpr int BATTLE_WINNING_ORDERS = 8;
    constexpr int BATTLE_LOSING_ORDERS  = 8;

    struct MusicPlayer
    {
        static constexpr bn::fixed XM_VOLUME = 0.4;
        static constexpr int FADE_FRAMES = 10;

        const MusicTrack* track = nullptr;
        bn::optional<bn::music_item> xm_track;
        bn::optional<bn::music_item> pending_xm;
        int pending_orders = 0;
        int fade_step = 0;
        bn::fixed xm_vol = XM_VOLUME;
        int chunk = 0;
        int elapsed_us = 0;
        bn::optional<bn::sound_handle> handle;

        void start_chunk(int carry_us)
        {
            handle = bn::sound::play_with_priority(100, track->chunks[chunk], track->volume);
            elapsed_us = carry_us;
        }

        void play(const MusicTrack& new_track)
        {
            if(!xm_track && !pending_xm && track == &new_track) { return; }
            stop();
            track = &new_track;
            chunk = 0;
            start_chunk(0);
        }

        void play_xm(const bn::music_item& item, bn::fixed volume = XM_VOLUME)
        {
            if(!pending_xm && fade_step == 0 && xm_track && *xm_track == item && bn::music::playing()) { return; }
            stop();
            xm_vol = volume;
            xm_track = item;
            item.play(volume);
        }

        void switch_xm_smooth(const bn::music_item& item, int target_orders, bn::fixed volume = XM_VOLUME)
        {
            if(pending_xm && *pending_xm == item) { return; }
            if(!pending_xm && xm_track && *xm_track == item && fade_step <= 0 && bn::music::playing()) { return; }
            if(!xm_track || !bn::music::playing())
            {
                play_xm(item, volume);
                return;
            }
            pending_xm = item;
            pending_orders = target_orders;
            xm_vol = volume;
            if(fade_step < 0)
            {
                const int cur = FADE_FRAMES + fade_step;
                fade_step = cur > 1 ? cur : 1;
            }
            else if(fade_step == 0)
            {
                fade_step = FADE_FRAMES;
            }
        }

        void update()
        {
            if(fade_step > 0)
            {
                --fade_step;
                if(bn::music::playing())
                {
                    bn::music::set_volume(xm_vol * fade_step / FADE_FRAMES);
                }
                if(fade_step == 0 && pending_xm)
                {
                    int pos = bn::music::playing() ? bn::music::position() : 0;
                    if(pending_orders > 0) { pos %= pending_orders; }
                    else                   { pos = 0; }
                    xm_track = *pending_xm;
                    pending_xm.reset();
                    xm_track->play(bn::fixed(0.05));
                    if(pos > 0) { bn::music::set_position(pos); }
                    fade_step = -FADE_FRAMES;
                }
            }
            else if(fade_step < 0)
            {
                ++fade_step;
                if(bn::music::playing())
                {
                    const int prog = FADE_FRAMES + fade_step;
                    bn::music::set_volume(xm_vol * prog / FADE_FRAMES);
                }
            }

            if(!track) { return; }

            elapsed_us += FRAME_US;
            if(elapsed_us >= track->chunk_us[chunk])
            {
                const int carry = elapsed_us - track->chunk_us[chunk];
                chunk = (chunk + 1) % track->count;
                start_chunk(carry);
            }
        }

        void stop()
        {
            if(handle) { handle->stop(); handle.reset(); }
            if(xm_track || bn::music::playing()) { bn::music::stop(); }
            xm_track.reset();
            pending_xm.reset();
            pending_orders = 0;
            fade_step = 0;
            track = nullptr;
        }
    };
    void sfx(int id){
        switch (id){
            case 1:
                bn::sound_items::pick.play();
                break;
            case 2:
                bn::sound_items::pick2.play();
                break;
            case 3:
                bn::sound_items::step.play();
                break;
            case 4:
                bn::sound_items::punch.play();
                break;
            case 5:
                bn::sound_items::punch_s.play();
                break;
            case 6:
                bn::sound_items::punch_h.play();
                break;
            case 7:
                bn::sound_items::swing.play();
                break;
            case 8:
                bn::sound_items::shieldhit.play();
                break;
            case 9:
                bn::sound_items::nar_go.play();
                break;
            case 10:
                bn::sound_items::gay.play();
                break;
            case 11:
                bn::sound_items::critical.play();
                break;
            case 12:
                bn::sound_items::shieldon.play();
                break;
            case 13:
                bn::sound_items::slam.play();
                break;
            case 14:
                bn::sound_items::slam2.play();
                break;
            case 15:
                bn::sound_items::yoink.play();
                break;
            case 16:
                bn::sound_items::grab.play();
                break;
            case 17:
                bn::sound_items::mining.play();
                break;
            case 18:
                bn::sound_items::final_smash.play();
                break;
            case 19:
                bn::sound_items::death.play();
                break;
            case 20:
                bn::sound_items::charged.play();
                break;
            case 21:
                bn::sound_items::magic_hit.play();
                break;
            case 22:
                bn::sound_items::aqua_jet.play();
                break;
            case 23:
                bn::sound_items::eat.play();
                break;
            case 24:
                bn::sound_items::deflect.play();
                break;
            case 25:
                bn::sound_items::electric_hit_s.play();
                break;
            case 26:
                bn::sound_items::electric_hit_m.play();
                break;
            case 27:
                bn::sound_items::electric_hit_h.play();
                break;
            default:
                bn::sound_items::meow.play();
                break;
        }
    }
}

#endif
