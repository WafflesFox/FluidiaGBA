#ifndef CHANGELOG_H
#define CHANGELOG_H

namespace phone
{
    constexpr const char* changelog_entries[] =
    {
        "0.7.0a: Added the Story Mode, and tutorial",
        "0.6.5a: Added a Highlight and Savable Reply feature!",
        "0.6.3a: Added RODGEY as a fighter!.",
        "0.6.2a: FluidiaGBA now has its own original OST, made with Signal MIDI!",
        "0.6.1a: Added dynamic lighting system and Day Night cycle.",
        "0.6.0a: Huge MAP system and chat system overhaul",
        "0.5.5a: Added Dain as a fighter! with all new mechanics",
        "0.5.3a: Balance Changes: Harue now has more end lag and startup lag. Umbreon has more defense and TNT damage, aswell as DIAMOND buff",
        "0.5.2a: Massive AI update, the AI will now adapt to the moves they have.",
        "0.5.1a: Bug Fixes!: Fixed an issue where Dimensional Slice does not slice the enemy... Fixed an issue where the slice animation for Harue's final smash is inverted.",
        "0.5.0a: Fixed Color Palette Crash when cloning Umbreon when Waffles and Harue are fighting alongside each other.",
        "0.4.9a: Added Harue as a fighter!",
        "0.4.8a: Fixed most of the Multiplayer Desync!",
        "0.4.7a: Added Umbreon as a fighter.",
        "0.4.5a: Added Experimental Multiplayer Support! (and a debug menu)",
        "0.4.4p: Added 3D environment for battle scenes.",
        "0.4.2p: Almost Finshed adding Filip as a fighter.",
        "0.4.1p: Working on Filip as a fighter.",
        "0.4.0p: Finished Waffles as fighter.",
        "0.3.9p: Added more sprites and moveset to Waffles.",
        "0.3.8p: Fixed the Background music getting fucked up when three audio plays at once.",
        "0.3.7p: Added a third map to test the Map specific Battle field",
        "0.3.6p: Added a simple Battle System",
        "0.3.4p: Added a stop watch app",
        "0.3.1p: Added the phone (press L): calculator, flappy bird and this changelog.",
        "0.3.0p: Added traits to the NPC's that changes how they behave.",
        "0.2.9: NPCs can follow you, ask you questions and remember where they stand.",
        "0.2.0: House interior, a second world and the sliding screen transition.",
        "0.1.0: Title screen with parallax mountains and music.",
    };

    constexpr int changelog_count = sizeof(changelog_entries) / sizeof(changelog_entries[0]);
}

#endif
