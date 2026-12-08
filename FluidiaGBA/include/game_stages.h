#ifndef GAME_STAGES_H
#define GAME_STAGES_H

// ================================================================================================
// Battle stages: every map points at one (game_map_gfx.h). Change `length` to make a stage longer/shorter
// (240 = one screen, anything longer scrolls).
// Platforms: { left edge, height of the surface, width }, width must be a multiple of 32.
// Backgrounds: up to 3 layers, farthest first, { picture, speed % }: 25 = slow and far, 100 = keeps up with the camera.
// ================================================================================================

namespace
{
    constexpr battle::Platform town_platforms[]     = { { 96, 88, 64 }, { 416, 88, 96 } };
    constexpr battle::Platform interior_platforms[] = { { 80, 120, 64 } };
    constexpr battle::Platform forest_platforms[]   = { { 96, 88, 64 } };

    constexpr battle::StageDef town_stage =
    {
        { 480, 128, town_platforms, 2, 0, 0 },
        { { &bn::regular_bg_items::test_bg2, 50 }, { &bn::regular_bg_items::test_bg, 100, true } }, 2,
        nullptr, nullptr,
        &bn::affine_bg_items::battle_top_grass, true, 1, 300, 96, 120,
    };
    constexpr battle::StageDef forest_stage =
    {
        { 240, 128, forest_platforms, 1, 0, 0 },
        { { &bn::regular_bg_items::layer_2_mountains, 25 }, { &bn::regular_bg_items::layer_3_hills, 50 }, { &bn::regular_bg_items::layer_4_forest, 100 } }, 3,
        nullptr, nullptr, nullptr, true, 1, 120, 96, 90,
    };
    constexpr battle::StageDef interior_stage =
    {
        { 300, 128, interior_platforms, 1, 0, 0 },
        {{ &bn::regular_bg_items::beta_house_bg, 50}}, 1,
        &bn::sprite_items::battle_floor_house, &bn::sprite_items::battle_platform_house,
        &bn::affine_bg_items::demo_battle_top_wood, false, 2,
    };
}

#endif
