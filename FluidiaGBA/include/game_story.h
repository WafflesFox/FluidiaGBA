#ifndef GAME_STORY_H
#define GAME_STORY_H

// ================================================================================================
// THE STORY: cutscenes, scripted fights and story triggers.  THIS IS THE FILE YOU WORK IN.
//
// ---- HOW TO WRITE A CUTSCENE --------------------------------------------------------------------
//   A cutscene is an array of CsStep. Each cs_...() line is one step and they run top to bottom.
//
//   constexpr CsStep my_scene[] =
//   {
//       cs_fade(true),                                   // fade to black (false = fade back in)
//       cs_place(A_PLAYER, 12, 16, DOWN),                // put an actor on tile (12,16) facing DOWN
//       cs_place(NPC_WAFFLES, 14, 16, LEFT),
//       cs_fade(false),
//       cs_say("Waffles:", "Hi {n}!", EMO_HAPPY),        // dialogue box. {n} = the player's name. "@player" as speaker = the name
//       cs_walk(NPC_WAFFLES, 20, 17),                    // walk (add true at the end to run); waits until she arrives
//       cs_walk2(NPC_WAFFLES, 20, 17,  A_PLAYER, 18, 17),// two actors walk together
//       cs_free_walk(27, 19, 20),                        // the PLAYER walks around freely; the scene continues when they get near tile (27,19)
//       cs_cam_pan(28, 22, 120),                         // slide the camera to tile (28,22) over 120 frames
//       cs_cam_follow(A_PLAYER),                         // camera back on an actor
//       cs_ask("Waffles:", "Want the tutorial?", "Yes", "No"),       // yes/no question: the answer goes to cs_if_yes / cs_if_no
//       cs_if_no(1),                                     // jump to label 1 if the answer was No
//          cs_say(...),
//       cs_label(1),
//       cs_battle(BT_KEVIN),                             // a scripted fight (see below)
//       cs_flag(SF_KEVIN_BEATEN),                        // set a story flag (profile.h)
//       cs_if_flag(SF_HAS_PHONE, 2),                     // jump to label 2 if a flag is set
//       cs_follow(NPC_WAFFLES, true),                    // an NPC starts following the player
//       cs_spawn(0, TMP_KEVIN, 30, 18, LEFT),            // temporary actors (slot 0..3): TMP_KEVIN, TMP_BUSH.  cs_remove(0) deletes it
//       cs_shake(0, 40),                                 // wiggle a temporary actor
//       cs_card("FLUIDIAGBA", "chapter 1", 240),         // big title card
//       cs_music(0) / cs_music(1),                       // 0 = silence, 1 = the map's music
//       cs_sfx(5), cs_wait(30), cs_save(),
//       cs_call(my_function),                            // run any code: int my_function(CsCtx& c) { return -1; }  (return a label to jump, -1 = continue)
//       cs_done(),
//   };
//
// Actors: A_PLAYER, any NPC_... id (game_npc.h), or a temporary actor slot (A_TEMP(0)).
// To RUN a cutscene: from another cutscene (cs_run(id)), or with a STORY TRIGGER (bottom of this file).
//
// ---- HOW TO WRITE A SCRIPTED FIGHT --------------------------------------------------------------
//   See battle_script.h (the steps/triggers list) and the tutorial + Kevin below.  Register the fight in story_battles[].
// ================================================================================================

namespace
{
    // the scripted-fight vocabulary lives in namespace battle (battle_script.h); bring the names in
    using battle::Step; using battle::StepScript; using battle::BattleScript; using battle::ScriptCtx; using battle::Trigger;
    using battle::say_; using battle::shout_; using battle::wait_; using battle::allow_; using battle::press_; using battle::freeze_;
    using battle::hide_; using battle::warp_; using battle::hp_; using battle::end_; using battle::call_;
    using battle::trig_hp; using battle::trig_magic_hit; using battle::trig_win; using battle::trig_lose;
    using battle::BTN_LEFT; using battle::BTN_RIGHT; using battle::BTN_UP; using battle::BTN_DOWN; using battle::BTN_A; using battle::BTN_B;
    using battle::BTN_JUMP; using battle::BTN_SHIELD; using battle::BTN_FS; using battle::BTN_ALL;

    // actors
    constexpr int A_PLAYER = -1;
    constexpr int A_TEMP_BASE = 100;
    constexpr int A_TEMP(int slot) { return A_TEMP_BASE + slot; }
    enum TempKind { TMP_KEVIN, TMP_BUSH, TMP_KINDS };
    constexpr int MAX_TEMP_ACTORS = 4;

    enum CsOp : uint8_t
    {
        CS_SAY, CS_WAIT, CS_FADE, CS_WARP, CS_PLACE, CS_WALK, CS_WALK2, CS_FACE, CS_CAM_FOLLOW, CS_CAM_PAN,
        CS_SPAWN, CS_REMOVE, CS_SHAKE, CS_FLAG, CS_NAME, CS_ASK, CS_IF_YES, CS_IF_NO, CS_IF_FLAG, CS_JUMP, CS_LABEL,
        CS_BATTLE, CS_FOLLOW, CS_FREE, CS_SFX, CS_MUSIC, CS_CARD, CS_CALL, CS_SAVE, CS_RUN, CS_DONE,
    };

    struct CsCtx;      // (defined in game_play.h) what a cs_call function can use
    struct CsStep
    {
        uint8_t op;
        int a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
        const char* s = nullptr;
        const char* s2 = nullptr;
        const char* s3 = nullptr;
        int (*fn)(CsCtx&) = nullptr;
        const char* s4 = nullptr;
    };

    constexpr CsStep cs_say(const char* who, const char* text, int emotion = 0) { return CsStep{ CS_SAY, emotion, 0, 0, 0, 0, 0, who, text }; }
    constexpr CsStep cs_wait(int frames)                              { return CsStep{ CS_WAIT, frames }; }
    constexpr CsStep cs_fade(bool to_black)                           { return CsStep{ CS_FADE, to_black }; }
    constexpr CsStep cs_warp(int map, int tx, int ty)                 { return CsStep{ CS_WARP, map, tx, ty }; }
    constexpr CsStep cs_place(int actor, int tx, int ty, int dir = 1) { return CsStep{ CS_PLACE, actor, tx, ty, dir }; }
    constexpr CsStep cs_walk(int actor, int tx, int ty, bool run = false) { return CsStep{ CS_WALK, actor, tx, ty, run, -2, 0 }; }
    // two actors walk at once: actor a1 -> (x1,y1), actor a2 -> (x2,y2). (field layout: a,b,c = actor1 x y; d = run; e = actor2; f = x2 | y2 << 8)
    constexpr CsStep cs_walk2(int a1, int x1, int y1, int a2, int x2, int y2, bool run = false) { return CsStep{ CS_WALK2, a1, x1, y1, run, a2, x2 | (y2 << 8) }; }
    constexpr CsStep cs_face(int actor, int dir)                      { return CsStep{ CS_FACE, actor, dir }; }
    constexpr CsStep cs_cam_follow(int actor)                         { return CsStep{ CS_CAM_FOLLOW, actor }; }
    constexpr CsStep cs_cam_pan(int tx, int ty, int frames)           { return CsStep{ CS_CAM_PAN, tx, ty, frames }; }
    constexpr CsStep cs_spawn(int slot, int kind, int tx, int ty, int dir = 1) { return CsStep{ CS_SPAWN, slot, kind, tx, ty, dir }; }
    constexpr CsStep cs_remove(int slot)                              { return CsStep{ CS_REMOVE, slot }; }
    constexpr CsStep cs_shake(int slot, int frames)                   { return CsStep{ CS_SHAKE, slot, frames }; }
    constexpr CsStep cs_flag(int flag, bool on = true)                { return CsStep{ CS_FLAG, flag, on }; }
    constexpr CsStep cs_name()                                        { return CsStep{ CS_NAME }; }
    constexpr CsStep cs_ask(const char* who, const char* q, const char* yes, const char* no) { return CsStep{ CS_ASK, 0, 0, 0, 0, 0, 0, who, q, yes, nullptr, no }; }
    constexpr CsStep cs_if_yes(int label)                             { return CsStep{ CS_IF_YES, label }; }
    constexpr CsStep cs_if_no(int label)                              { return CsStep{ CS_IF_NO, label }; }
    constexpr CsStep cs_if_flag(int flag, int label)                  { return CsStep{ CS_IF_FLAG, flag, label }; }
    constexpr CsStep cs_jump(int label)                               { return CsStep{ CS_JUMP, label }; }
    constexpr CsStep cs_label(int label)                              { return CsStep{ CS_LABEL, label }; }
    // retry_label: where the cutscene goes if the player LOSES and picks "Yes, try again" (you put them back before the fight; see Kevin below). -1 = just carry on.
    constexpr CsStep cs_battle(int battle_id, int retry_label = -1)   { return CsStep{ CS_BATTLE, battle_id, retry_label }; }
    // hands the controls to the PLAYER until they get within `radius` pixels of tile (tx, ty); then the scene carries on
    constexpr CsStep cs_free_walk(int tx, int ty, int radius = 24)  { return CsStep{ CS_FREE, tx, ty, radius }; }
    constexpr CsStep cs_follow(int npc, bool on)                      { return CsStep{ CS_FOLLOW, npc, on }; }
    constexpr CsStep cs_sfx(int id)                                   { return CsStep{ CS_SFX, id }; }
    constexpr CsStep cs_music(int mode)                               { return CsStep{ CS_MUSIC, mode }; }
    constexpr CsStep cs_card(const char* title, const char* sub, int frames) { return CsStep{ CS_CARD, frames, 0, 0, 0, 0, 0, title, sub }; }
    constexpr CsStep cs_call(int (*fn)(CsCtx&))                       { return CsStep{ CS_CALL, 0, 0, 0, 0, 0, 0, nullptr, nullptr, nullptr, fn }; }
    constexpr CsStep cs_save()                                        { return CsStep{ CS_SAVE }; }
    constexpr CsStep cs_run(int cutscene_id)                          { return CsStep{ CS_RUN, cutscene_id }; }
    constexpr CsStep cs_done()                                        { return CsStep{ CS_DONE }; }
}

namespace
{
    // ================================================================================================
    // FIGHTERS that only exist in the story
    // ================================================================================================
    // The tutorial dummy: Waffles' water clone. Huge HP, and the script freezes its AI.
    constexpr battle::FighterDef dummy_fighter =
    {
        "Dummy",
        &bn::sprite_items::waffle,
        {
            9999,
            battle::fp(0), battle::fp(0.6), battle::fp(0.2), battle::fp(0.35),
            0, 0, 1,
            5, 112, 144,
            14, 26,
            0,
            0,
            &battle::waffle_moveset,
            100, 100, 100,
            nullptr,                // no Final Smash
        },
    };

    // Kevin the wolf. Waffles' moveset for now: give him his own moveset in battle_moves.h whenever you want.
    constexpr battle::FighterDef kevin_fighter =
    {
        "Kevin",
        &bn::sprite_items::kevin,
        {
            260,
            battle::fp(2.4), battle::fp(0.6), battle::fp(0.25), battle::fp(0.35),
            90, 80, 2,
            5, 112, 144,
            14, 26,
            0,
            45,
            &battle::waffle_moveset,
            100, 100, 100,
            nullptr,                // Final Smash is locked for everyone until the story opens it
        },
    };

    // ================================================================================================
    // SCRIPTED FIGHT 1: THE TUTORIAL (Waffles teaches the buttons). Fighter 0 = player, 1 = the dummy.
    // (The controls in the story draft said L = jump / R = shield. In the game it is L = shield, R = jump, so the text says that.)
    // ================================================================================================
    void tut_spawn_dummy(ScriptCtx& c)
    {
        battle::Fighter& me = c.fight->f[0];
        battle::Fighter& d = c.fight->f[1];
        d.hidden = false;
        int x = me.x16 / battle::FP + me.facing * 56;
        if(x < 30) { x = me.x16 / battle::FP + 56; }
        if(x > 210) { x = me.x16 / battle::FP - 56; }
        d.x16 = x * battle::FP;
    }

    // Waffles is the partner (fighter 2): she stands behind you, and when it is time she CASTS HER WATER MAGIC to make the dummy
    void tut_setup(ScriptCtx& c)
    {
        battle::Fighter& me = c.fight->f[0];
        battle::Fighter& w = c.fight->f[2];
        int x = me.x16 / battle::FP - me.facing * 44;
        if(x < 24) { x = me.x16 / battle::FP + 44; }
        if(x > 216) { x = me.x16 / battle::FP - 44; }
        w.x16 = x * battle::FP;
        w.facing = (x < me.x16 / battle::FP) ? 1 : -1;
    }
    void tut_waffle_aims(ScriptCtx& c)       // she turns to where the dummy is going to appear
    {
        c.fight->f[2].facing = c.fight->f[0].facing;
    }

    constexpr Step tutorial_steps[] =
    {
        freeze_(1, true), freeze_(2, true), hide_(1, true), warp_(1, 214), allow_(BTN_LEFT | BTN_RIGHT), call_(tut_setup),
        say_("@player", "WHAT just happened? Why did the world suddenly grow large, why can we only go Left and Right?!"),
        say_("Waffles", "Woah, relax, it just means were fighting"),
        say_("@player", "Why are we fighting??"),
        say_("Waffles", "Relax~ im just here to teach the basics"),
        say_("@player", "Oh"),
        say_("Waffles", "We have tons of attacks we can use, and we can use them depending on what combination we apply"),
        say_("@player", "What does that mean?"),
        say_("Waffles", "well, think of your life like a game, you have A and B buttons, and a Dpad to move around, dont forget the L and R buttons too"),
        say_("@player", "...Okay?"),
        say_("Waffles", "Press the left and right on the DPAD to move around"),
        say_("@player", "how do I do that"),
        say_("Waffles", "... just imagine, pressing the button in your head, then actually walk"),
        say_("@player", "Why...?"),
        say_("Waffles", "Too many Questions! Just do it~!"),
        say_("@player", "okay.. Left and right to move"),
        press_(0, BTN_LEFT | BTN_RIGHT), wait_(90),
        say_("Waffles", "Now you can move around!"),
        say_("@player", "...Right"),

        say_("Waffles", "Next, the A is the attack button, and the B is the attack button... BUT MAGIC"),
        say_("Waffles", "Lets start with the boring attacks, press A to do a simple jab attack"),
        allow_(BTN_LEFT | BTN_RIGHT | BTN_A),
        press_(0, BTN_A), wait_(30),
        say_("Waffles", "Oh, yeah.. You're punching air, okay wait hrrrrrrrrrrrr rah!"),
        call_(tut_waffle_aims), act_(2, BTN_B, 8), wait_(24),         // Waffles casts her water magic...
        call_(tut_spawn_dummy),                                      // ...and the water clone appears
        say_("Waffles", "Here! You can practice on this guy"),
        say_("@player", "How did you do tha-"),
        say_("Waffles", "Ah ah, too many questions, go for it"),
        say_("@player", "Okay, here goes"),
        say_("Waffles", "Its water so your fists cant hurt, so dont worry hehe"),
        press_(0, BTN_A), wait_(40),

        say_("Waffles", "Next, by pressing either LEFT and RIGHT and A at the same time, you'll do whats called a \"Forward Smash\" attack. Its basically a really strong hit that can push enemies away from you and deal massive damage, how cool is that?"),
        press_(BTN_LEFT | BTN_RIGHT, BTN_A), wait_(50),
        say_("Waffles", "next hmm, oh yeah, UP and A at the same time to do an \"Upward Smash\", its the same thing but above you"),
        allow_(BTN_LEFT | BTN_RIGHT | BTN_A | BTN_UP),
        press_(BTN_UP, BTN_A), wait_(50),
        say_("Waffles", "Next is DOWN + A attack, which is called a DOWN SMASH, its always a move where you can hit both left and right at the same time. Use it if theres too many creeps around you"),
        allow_(BTN_LEFT | BTN_RIGHT | BTN_A | BTN_UP | BTN_DOWN),
        press_(BTN_DOWN, BTN_A), wait_(50),
        say_("@player", "Hey, im getting the hang of this"),
        say_("Waffles", "Yeah, you're a natural"),

        say_("Waffles", "Next is uhm, oh yeah, Pressing A in the middle of the air can do some pretty cool spin attacks, its great for attacking something flying"),
        say_("@player", "Sounds kinda fun, how do I jump though"),
        say_("Waffles", "Well, you just do a squat then fill your legs with po-"),
        say_("@player", "NO, i mean I know that, but how do I jump in your uhm \"game logic\""),
        say_("Waffles", "oh, oops, yeah Press R, thats all"),
        allow_(BTN_LEFT | BTN_RIGHT | BTN_A | BTN_UP | BTN_DOWN | BTN_JUMP),
        press_(0, BTN_JUMP), wait_(90),
        say_("@player", "Hm, would have been convenient if it was UP or A"),
        say_("Waffles", "eheh- what can I say, we got limited amount of buttons and a ton of moves"),

        say_("Waffles", "anyway, L is for shielding, we get this cool bubble effect if we shield, but it breaks after a ton of hit. You can still get damaged under shield, its just very small amount"),
        allow_(BTN_LEFT | BTN_RIGHT | BTN_A | BTN_UP | BTN_DOWN | BTN_JUMP | BTN_SHIELD),
        press_(0, BTN_SHIELD), wait_(90),
        say_("@player", "whatever you say"),

        say_("Waffles", "Let's move on to the good part... MAGIC.. Well kinda"),
        say_("Waffles", "These kinds of attacks are just unique to each Furson. Im curious to see yours"),
        say_("@player", "ooh"),
        say_("Waffles", "Press B, to do a very simple magic attack"),
        allow_(BTN_ALL & ~BTN_FS),
        press_(0, BTN_B), wait_(60),
        say_("Waffles", "woww, even tho you look like me, you sure have different abilities"),
        say_("Waffles", "Press B and LEFT or RIGHT at the same time to do some sort of Dash attack"),
        press_(BTN_LEFT | BTN_RIGHT, BTN_B), wait_(60),
        say_("Waffles", "UP + A and DOWN + B depends purely on your magic, lets see them!"),
        press_(BTN_DOWN, BTN_B), wait_(90),
        say_("Waffles", "Okay, I think we pretty much know the basic, were done here hehe"),
        end_(1),
    };
    StepScript tutorial_script(tutorial_steps, sizeof(tutorial_steps) / sizeof(Step));

    // ================================================================================================
    // SCRIPTED FIGHT 2: KEVIN. His lines float at the top while you fight; the KO lines are real dialogue boxes.
    // ================================================================================================
    constexpr Step kevin_steps[] = { allow_(BTN_ALL & ~BTN_FS) };
    constexpr Trigger kevin_triggers[] =
    {
        trig_magic_hit(1, "Kevin", "Water? You think water can hurt me?"),
        trig_hp(1, 90, "Kevin", "Tsk, just a scratch!"),
        trig_hp(1, 50, "Kevin", "Ugh you're kinda getting on my nerves pal."),
        trig_hp(1, 20, "Kevin", "Im done playing around! You're done!"),
        trig_hp(0, 80, "Kevin", "Daw whats gotta hurt, fox"),
        trig_hp(0, 50, "Kevin", "Give up yet?"),
        trig_win("Kevin", "Ahh... not bad fox, everything you did... barely hurts... fahah... therefore I wont invite you to my pack! You're a weakling! Always! And I will be back. I WILL BE BACK!!!"),
    };
    StepScript kevin_script(kevin_steps, sizeof(kevin_steps) / sizeof(Step), kevin_triggers, sizeof(kevin_triggers) / sizeof(Trigger));

    // ================================================================================================
    // THE LIST OF SCRIPTED FIGHTS. cs_battle(BT_...) starts one.
    //   foe = who you fight, stage_map = the map whose battle stage is used, script = the BattleScript,
    //   bystander = an NPC sprite that wanders on the stage, partner = fights beside you, defeat_who/defeat_line = the GAME OVER screen text
    // ================================================================================================
    enum StoryBattleId { BT_TUTORIAL, BT_KEVIN, BT_COUNT };
    struct StoryBattle
    {
        const battle::FighterDef* foe;
        int stage_map;
        BattleScript* script;
        const bn::sprite_item* bystander;    // an NPC that wanders on the stage (not used: Waffles is the partner now)
        const char* defeat_who;     // shown on the GAME OVER screen (nullptr line = no defeat cutscene)
        const char* defeat_line;
        const battle::FighterDef* partner;   // fights beside you (fighter 2); its AI is whatever the script says
    };
    constexpr StoryBattle story_battles[BT_COUNT] =
    {
        { &dummy_fighter, MAP_FOREST, &tutorial_script, nullptr, nullptr, nullptr, &waffle_fighter },
        { &kevin_fighter, MAP_FOREST, &kevin_script,    nullptr, "Kevin", "I dont blame you, nobody can beat the great Kevin, i am literally the alpha!", nullptr },
    };
}

namespace
{
    // what a cs_call function can read/change
    struct CsCtx
    {
        bool answer = false;     // the last cs_ask: true = the first option (Yes)
        int battle_result = 0;   // the last cs_battle: +1 won
    };

    enum CutsceneId { CUT_INTRO, CUT_COUNT };

    // ---- reacting to the name the player typed (returns the label to jump to, -1 = nothing special) ----
    inline char lower_c(char c) { return (c >= 'A' && c <= 'Z') ? char(c + 32) : c; }
    inline bool name_has(const char* word)
    {
        const char* n = g_profile.name;
        for(int i = 0; n[i]; ++i)
        {
            int k = 0;
            while(word[k] && n[i + k] && lower_c(n[i + k]) == word[k]) { ++k; }
            if(word[k] == 0) { return true; }
        }
        return false;
    }
    inline bool name_is(const char* word)
    {
        int i = 0;
        while(word[i] && g_profile.name[i] && lower_c(g_profile.name[i]) == word[i]) { ++i; }
        return word[i] == 0 && g_profile.name[i] == 0;
    }
    // labels used by cutscene_intro below
    enum { L_NAME_WAFFLES = 10, L_NAME_ODD, L_NAME_BAD, L_NAME_MASH, L_NAME_OK, L_NO_TUTORIAL, L_AFTER_TUTORIAL, L_KEVIN_FIGHT, L_KEVIN_RETRY, L_AFTER_KEVIN };

    int react_to_name(CsCtx&)
    {
        if(name_is("waffles")) { return L_NAME_WAFFLES; }
        static const char* const bad[] = { "fuck", "shit", "bitch", "dick", "cock", "pussy", "penis", "vagina", "porn", "slut", "whore", "rape", "cum" };
        for(const char* w : bad) { if(name_has(w)) { return L_NAME_BAD; } }
        static const char* const odd[] = { "poop", "butt", "fart", "pee", "booty", "sus" };
        for(const char* w : odd) { if(name_has(w)) { return L_NAME_ODD; } }
        // keyboard mash: 5+ letters in a row without a vowel, or 4+ of the same letter
        int run = 0, same = 1;
        const char* n = g_profile.name;
        for(int i = 0; n[i]; ++i)
        {
            const char c = lower_c(n[i]);
            const bool vowel = c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
            run = vowel ? 0 : run + 1;
            if(i > 0 && lower_c(n[i - 1]) == c) { ++same; } else { same = 1; }
            if(run >= 5 || same >= 4) { return L_NAME_MASH; }
        }
        return L_NAME_OK;
    }

    // ================================================================================================
    // CHAPTER 1: the forest -> the tutorial -> Kevin -> arriving in Fluidia.
    // Map: forest (map_forest.h): Elliot wakes at tile (12,16), the path runs east, the bush is at (31,17).
    // ================================================================================================
    constexpr CsStep cutscene_intro[] =
    {
        cs_music(0), cs_fade(true),
        cs_warp(MAP_FOREST, 12, 16),
        cs_place(A_PLAYER, 12, 16, DOWN), cs_place(NPC_WAFFLES, 15, 15, LEFT),
        cs_say("", "Once upon a time, there was a mysterious beacon of light that suddenly popped out from the horizon."),
        cs_say("", "Everyone was asleep at the time so nobody get to see the mysterious event."),
        cs_say("", "The night sky started shifting between black and grey. The surrounding started to feel... off"),
        cs_say("", "It seems that the island is getting \"proportionally incorrect\", but it wasn't noticeable. Some areas appear small from far away, but actually bigger when you get near."),
        cs_say("", "Who knows that kind of effect this will bring to our people. We just gotta wait.. And... (wake up) see... (wake up)"),
        cs_fade(false), cs_music(1),
        cs_say("Waffles:", "WAKE UPPPPPPPPPPPP", EMO_SHOCK),
        cs_say("@player:", "Huh?\?!, ugh, what happened... where am I? Who are you?", EMO_SHOCK),
        cs_say("Waffles:", "I'm so sorry for waking you up, but I've never seen you before and it's just so strange to find you lying down in the middle of the forest.", EMO_SAD),
        cs_say("Waffles:", "Im Waffles! The Fox, who might you be?", EMO_HAPPY),
        cs_say("@player:", "W-waffles... i-im, I don't know, I dont remember my name"),
        cs_say("Waffles:", "That is strange, i mean considering that you have been lying on the ground in the middle of the forest, i guess its expected that you'll have.. Uhm Some sort of memory loss..."),
        cs_say("@player:", "Well, i cant remember anything at all so maybe yeah.."),
        cs_say("Waffles:", "Well, you can think of a temporary name you can have for now until your Memory returns! How bout that?", EMO_HAPPY),
        cs_say("@player:", "Yeah. hmm lets see"),
        cs_name(),                                       // the keyboard. Elliot is the default name.
        cs_call(react_to_name),                          // returns the label to jump to (see react_to_name)

        cs_label(L_NAME_WAFFLES),
        cs_say("Waffles:", "Oh, Waffles? W-wait, thats MY name, we're gonna have a total of three Waffles in the island Haha", EMO_SHOCK), cs_jump(L_NAME_OK + 100),
        cs_label(L_NAME_ODD),
        cs_say("Waffles:", "Oh.... thats a very... unique name, heh"), cs_jump(L_NAME_OK + 100),
        cs_label(L_NAME_BAD),
        cs_say("Waffles:", "Uhm, are you sure you wanna go with that name? I mean, your choice."), cs_jump(L_NAME_OK + 100),
        cs_label(L_NAME_MASH),
        cs_say("Waffles:", "Cool name! I cant even pronounce it", EMO_HAPPY), cs_jump(L_NAME_OK + 100),

        cs_label(L_NAME_OK),
        cs_say("Waffles:", "Oh, {n}, that is a good name", EMO_HAPPY),
        cs_label(L_NAME_OK + 100),
        cs_say("@player:", "Yeah, i think this name suits me"),
        cs_say("Waffles:", "Well, okay {n}. So uhm, you really cant remember anything huh?"),
        cs_say("@player:", "Im afraid not... not a single thing", EMO_SAD),
        cs_say("Waffles:", "We'll dont worry, im sure it'll come back eventually. In the meantime, Welcome to island of Fluidia!", EMO_HAPPY),
        cs_say("@player:", "F-Fluidia?"),
        cs_say("Waffles:", "Oh sorry, yeah we're still in the forest... eheh- h-here just follow me, we'll get there!"),
        cs_say("@player:", "Okay."),

        // walk along the path (the player follows Waffles)
        cs_walk2(NPC_WAFFLES, 19, 17, A_PLAYER, 16, 17),
        cs_walk2(NPC_WAFFLES, 22, 17, A_PLAYER, 20, 17),
        cs_face(NPC_WAFFLES, LEFT), cs_face(A_PLAYER, RIGHT),
        cs_say("Waffles:", "So uhm, {n}, I cant help but notice that you look a bit like me, just with different colors. Thats so cool, i wonder if we share the same abilities, hahah", EMO_HAPPY),
        cs_say("@player:", "...Abilities?"),
        cs_say("Waffles:", "Yeah! You even have a gem just like me, so I guess we're both a gem fox"),
        cs_say("@player:", "...A gem fox?"),
        cs_ask("Waffles:", "Ooh, you really dont remember much huh, well, would you like to know the things we, gems can do?", "Yeah.. it may help me remember", "Hmm, nah, I think I know"),
        cs_if_no(L_NO_TUTORIAL),
        cs_flag(SF_TUTORIAL_SEEN),
        cs_say("Waffles:", "Alright then, que the tutorial music!", EMO_HAPPY),
        cs_say("@player:", "wah, huh"),
        cs_battle(BT_TUTORIAL),
        cs_say("@player:", "I had no idea I could do those"),
        cs_say("Waffles:", "Me neither, its really cool", EMO_HAPPY),
        cs_jump(L_AFTER_TUTORIAL),
        cs_label(L_NO_TUTORIAL),
        cs_say("Waffles:", "Oh, i guess you already know the basics"),
        cs_label(L_AFTER_TUTORIAL),
        cs_say("Waffles:", "Oh, almost forgot! Since you are a GEM like me, if you build enough relationship with anyone, you can FUSE with them"),
        cs_say("@player:", "Fuse? .... Pretty sure a Non Gem can already do that"),
        cs_say("Waffles:", "what, NO not THAT fuse. What I mean is, two bodies, combine into one", EMO_SHOCK),
        cs_say("Waffles:", "but like, you're not one Furson, but you're also not two Furple, your whole being is a representation of your connection"),
        cs_say("@player:", "mm not sure I can picture that"),
        cs_say("Waffles:", "Dont worry, you might! Someday", EMO_HAPPY),
        cs_say("Waffles:", "Oh, I think were close to our destination"),
        cs_say("@player:", "H-hey wait up!"),
        cs_walk(NPC_WAFFLES, 44, 18, true),                  // Waffles runs off screen...
        cs_free_walk(26, 19, 20),                            // ...and YOU walk after her. The scene carries on at the bush (tile 26,19)
        cs_face(A_PLAYER, RIGHT),
        cs_spawn(0, TMP_BUSH, 31, 17, DOWN),
        cs_shake(0, 50), cs_sfx(3),
        cs_say("Bush:", "SHlk shk shkk"),
        cs_say("@player:", "huh, whos there!, show yourself"),
        cs_shake(0, 60),
        cs_say("Bush:", "shkshkskhskhkhsk"),
        cs_spawn(1, TMP_KEVIN, 31, 17, LEFT),
        cs_sfx(5),
        cs_walk(A_TEMP(1), 29, 19, true),
        cs_face(A_TEMP(1), LEFT),
        cs_say("???:", "Hiyaaa!", EMO_HAPPY),
        cs_say("???:", "How did you spot me so fast!, heh a really sharp ear you got there, Fox", EMO_SMUG),
        cs_say("@player:", "wh-who are you?"),
        cs_say("???:", "Not from around here eh? I can tell, because EVERYBODY knows me", EMO_SMUG),
        cs_say("???:", "The great, the fearless, and the powerful"),
        cs_say("Kevin:", "KEVIN! The wolf, Awoooooooooooooo", EMO_HAPPY),
        cs_say("@player:", "Uhm okay? Nice to meet you Kevin?, my name is"),
        cs_say("Kevin:", "pfft, Kevin does not need to know the name of weaklings, even tho I am looking for a pack, there's nothing about you that Screams pack", EMO_SMUG),
        cs_say("@player:", "...."),
        cs_say("Kevin:", "Although, Since you're new, I guess i cant judge by just how you look tsk, so SHOW ME WHAT YOU GOT", EMO_ANGRY),
        cs_label(L_KEVIN_FIGHT),
        cs_battle(BT_KEVIN, L_KEVIN_RETRY),
        cs_jump(L_AFTER_KEVIN),
        // ---- the player lost and chose "Yes": back to just before the fight. You can even walk away; Kevin waits. ----
        cs_label(L_KEVIN_RETRY),
        cs_place(A_PLAYER, 23, 19, RIGHT),
        cs_free_walk(28, 19, 46),
        cs_say("Kevin:", "Oh, you came back? Heh. Come on then, SHOW ME AGAIN!", EMO_SMUG),
        cs_jump(L_KEVIN_FIGHT),
        cs_label(L_AFTER_KEVIN),
        cs_flag(SF_KEVIN_BEATEN),
        cs_say("Kevin:", "Ugh, Wolf away!", EMO_ANGRY),
        cs_walk(A_TEMP(1), 31, 17, true),
        cs_remove(1), cs_remove(0),
        cs_say("@player:", "... very welcoming"),
        cs_walk(NPC_WAFFLES, 31, 19),
        cs_face(NPC_WAFFLES, LEFT),
        cs_say("Waffles:", "Hey, Fluidia town is right over there! Whats the hold up?"),
        cs_say("@player:", "Ugh, some guy named Kevin suddenly attacked"),
        cs_say("Waffles:", "... who?", EMO_SHOCK),
        cs_say("Waffles:", "A-anyway its getting dark, lets gooo"),
        cs_walk2(NPC_WAFFLES, 44, 17, A_PLAYER, 42, 17, true),
        cs_fade(true), cs_music(0),
        cs_say("", "...Loading..."),

        // ---- Fluidia town ----
        cs_warp(MAP_TOWN, 4, 21),
        cs_place(NPC_WAFFLES, 5, 21, RIGHT), cs_place(A_PLAYER, 4, 21, RIGHT),
        cs_cam_follow(NPC_WAFFLES),
        cs_fade(false),
        cs_walk2(NPC_WAFFLES, 17, 21, A_PLAYER, 15, 21),
        cs_music(1),
        cs_say("Waffles:", "Hehe, here it is~, {n}, Welcome to Fluidia!", EMO_HAPPY),
        cs_cam_pan(28, 21, 150),                              // the camera slides away and shows the whole town
        cs_cam_pan(28, 14, 120),
        cs_cam_pan(28, 21, 120),
        cs_card("FLUIDIAGBA", "chapter 1", 200),
        cs_cam_follow(NPC_WAFFLES),
        cs_say("@player:", "Wow, i never imagined such a lively town on this island"),
        cs_say("Waffles:", "Oh yeah, and Furple here are lovely too~ Lets go", EMO_HAPPY),
        cs_say("@player:", "Alright, walk at my own pace this time"),
        cs_say("Waffles:", "Oop, right okay!", EMO_SHOCK),
        cs_cam_follow(A_PLAYER),
        cs_follow(NPC_WAFFLES, true),                         // Waffles follows you from now on
        cs_flag(SF_INTRO_DONE), cs_flag(SF_TOWN_INTRO_DONE),
        cs_save(),
        cs_done(),
    };

    struct CutsceneDef { const CsStep* steps; int count; };
    constexpr CutsceneDef cutscenes[CUT_COUNT] =
    {
        { cutscene_intro, int(sizeof(cutscene_intro) / sizeof(CsStep)) },
    };

    // ================================================================================================
    // STORY TRIGGERS: run a cutscene when the player steps into a rectangle of tiles.
    //   { map, tile x, tile y, width, height (in tiles), cutscene, needs_flag (-1 = none), blocked_by_flag (-1 = none) }
    // A cutscene should set a flag (cs_flag) so it only plays once.
    // ================================================================================================
    struct StoryTrigger { int map, tx, ty, tw, th; int cutscene; int needs_flag; int blocked_by_flag; };
    constexpr StoryTrigger story_triggers[] =
    {
        // example: { MAP_TOWN, 28, 21, 2, 2, CUT_SOMETHING, SF_TOWN_INTRO_DONE, SF_CHAPTER_1_DONE },
        { MAP_COUNT, 0, 0, 0, 0, -1, -1, -1 },     // (keeps the array non-empty; ignored)
    };
    constexpr int story_trigger_count = sizeof(story_triggers) / sizeof(story_triggers[0]);
}

#endif
