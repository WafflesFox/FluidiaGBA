#ifndef GAME_PROFILE_H
#define GAME_PROFILE_H

// ================================================================================================
// THE PLAYER (Elliot): name, fur colors, eyes, plus the story flags.
//
// STORY FLAGS: one bit each. Add your own to enum StoryFlag (up to 63), then use them anywhere:
//     set_flag(SF_HAS_PHONE);   if(has_flag(SF_HAS_PHONE)) { ... }
// They are saved automatically.
// ================================================================================================

namespace
{
    enum StoryFlag
    {
        SF_INTRO_DONE,          // the forest intro + tutorial + Kevin fight are finished
        SF_TUTORIAL_SEEN,       // the player said YES to the battle tutorial
        SF_KEVIN_BEATEN,        // Kevin was defeated (not "Game Over")
        SF_TOWN_INTRO_DONE,     // the Fluidia town panning + logo happened
        SF_HAS_PHONE,           // Waffles gave you the phone (the phone is locked until this is set)
        SF_FINAL_SMASH_OPEN,    // Final Smash is allowed for the player AND enemies (locked until the story opens it)
        SF_CHAPTER_1_DONE,
        SF_CHAPTER_2_STARTED,
        SF_FLAG_COUNT
    };

    struct Profile
    {
        char name[12];
        uint16_t fur1, fur2, fur3, eyes;     // RGB555: the orange, the cream, the brown, the eyes
        uint32_t flags[2];                   // story flags
        uint8_t chapter;
    };

    Profile g_profile = {};

    inline bool has_flag(int f) { return (g_profile.flags[f >> 5] >> (f & 31)) & 1u; }
    inline void set_flag(int f, bool on = true)
    {
        if(on) { g_profile.flags[f >> 5] |= (1u << (f & 31)); }
        else   { g_profile.flags[f >> 5] &= ~(1u << (f & 31)); }
    }

    constexpr uint16_t rgb555(int r, int g, int b) { return uint16_t(r | (g << 5) | (b << 10)); }

    // the swatches the character creator cycles through (change/add as many as you like, up to 32 each)
    struct Swatch { const char* name; uint16_t color; };
    constexpr Swatch fur1_swatches[] =
    {
        { "Orange", rgb555(29, 22, 9) }, { "Sky", rgb555(14, 20, 30) }, { "Mint", rgb555(12, 26, 16) }, { "Rose", rgb555(30, 14, 18) },
        { "Lilac", rgb555(22, 16, 30) }, { "Lemon", rgb555(30, 28, 10) }, { "Snow", rgb555(29, 29, 30) }, { "Coal", rgb555(8, 8, 10) },
        { "Red", rgb555(27, 8, 8) }, { "Teal", rgb555(6, 22, 22) },
    };
    constexpr Swatch fur2_swatches[] =
    {
        { "Cream", rgb555(31, 30, 20) }, { "White", rgb555(31, 31, 31) }, { "Peach", rgb555(31, 24, 20) }, { "Ice", rgb555(24, 29, 31) },
        { "Sand", rgb555(27, 24, 16) }, { "Pink", rgb555(31, 22, 26) }, { "Grey", rgb555(20, 20, 22) }, { "Butter", rgb555(31, 31, 16) },
    };
    constexpr Swatch fur3_swatches[] =
    {
        { "Brown", rgb555(11, 6, 1) }, { "Navy", rgb555(4, 5, 12) }, { "Plum", rgb555(10, 4, 10) }, { "Forest", rgb555(3, 9, 5) },
        { "Black", rgb555(3, 3, 4) }, { "Maroon", rgb555(11, 2, 4) }, { "Slate", rgb555(8, 9, 12) }, { "Rust", rgb555(16, 7, 2) },
    };
    constexpr Swatch eye_swatches[] =
    {
        { "Blue", rgb555(8, 16, 29) }, { "Green", rgb555(8, 26, 12) }, { "Amber", rgb555(29, 22, 4) }, { "Violet", rgb555(20, 10, 29) },
        { "Red", rgb555(29, 6, 6) }, { "Cyan", rgb555(6, 27, 27) }, { "Pink", rgb555(30, 12, 22) }, { "Grey", rgb555(18, 18, 20) },
    };
    constexpr int fur1_count = sizeof(fur1_swatches) / sizeof(Swatch);
    constexpr int fur2_count = sizeof(fur2_swatches) / sizeof(Swatch);
    constexpr int fur3_count = sizeof(fur3_swatches) / sizeof(Swatch);
    constexpr int eye_count  = sizeof(eye_swatches) / sizeof(Swatch);

    // Elliot's default look: Waffles with "different colors"
    inline void profile_defaults()
    {
        g_profile = Profile{};
        const char* n = "Elliot";
        for(int i = 0; n[i]; ++i) { g_profile.name[i] = n[i]; }
        g_profile.fur1 = fur1_swatches[1].color;     // Sky
        g_profile.fur2 = fur2_swatches[0].color;     // Cream
        g_profile.fur3 = fur3_swatches[1].color;     // Navy
        g_profile.eyes = eye_swatches[1].color;      // Green
    }

    // Recolor a palette made from the Waffles sheet. Every palette entry is matched to the nearest of the four
    // original colors (orange / cream / brown / eyes), then replaced by the chosen color with the same brightness
    // ratio, so the shading of the original art survives.
    inline void recolor_palette(bn::sprite_palette_ptr& pal, const bn::span<const bn::color>& src, const Profile& p)
    {
        struct Ref { int r, g, b; };
        static constexpr Ref refs[4] = { { 29, 22, 9 }, { 31, 30, 20 }, { 11, 6, 1 }, { 8, 16, 29 } };
        const uint16_t targets[4] = { p.fur1, p.fur2, p.fur3, p.eyes };
        for(int i = 1; i < src.size(); ++i)
        {
            const int r = src[i].red(), g = src[i].green(), b = src[i].blue();
            int best = -1, best_d = 150;
            for(int k = 0; k < 4; ++k)
            {
                const int d = (r - refs[k].r) * (r - refs[k].r) + (g - refs[k].g) * (g - refs[k].g) + (b - refs[k].b) * (b - refs[k].b);
                if(d < best_d) { best_d = d; best = k; }
            }
            if(best < 0) { continue; }
            const int rl = refs[best].r * 3 + refs[best].g * 6 + refs[best].b + 1;
            const int el = r * 3 + g * 6 + b + 1;
            int ratio = el * 256 / rl;                          // 8.8 fixed
            if(ratio < 100) { ratio = 100; } else if(ratio > 340) { ratio = 340; }
            const int tr = (targets[best] & 31), tg = (targets[best] >> 5) & 31, tb = (targets[best] >> 10) & 31;
            auto cl = [](int v) { return v < 0 ? 0 : (v > 31 ? 31 : v); };
            pal.set_color(i, bn::color(cl(tr * ratio / 256), cl(tg * ratio / 256), cl(tb * ratio / 256)));
        }
    }

    inline void recolor_fox_palette(bn::sprite_palette_ptr& pal, const Profile& p)
    {
        recolor_palette(pal, bn::sprite_items::waffle.palette_item().colors_ref(), p);
    }
    inline void recolor_portrait_palette(bn::sprite_palette_ptr& pal, const Profile& p)
    {
        recolor_palette(pal, bn::sprite_items::ow_portraits.palette_item().colors_ref(), p);
    }

    // Used by the battle screen to draw the player's fighter (Elliot) with his colors. nullptr = normal colors.
    inline void battle_player_recolor(bn::sprite_palette_ptr& pal) { recolor_fox_palette(pal, g_profile); }
}

#endif
