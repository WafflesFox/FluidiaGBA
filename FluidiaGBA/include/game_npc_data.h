#ifndef GAME_NPC_DATA_H
#define GAME_NPC_DATA_H

// ================================================================================================
// NPC data: traits/buffs, fluent dialogue helpers, and every NPC's dialogue
//
// HOW TO WRITE DIALOGUE (Animal Crossing style, zero enums needed!):
//   line("Text...")                        -> auto-continues to the VERY NEXT entry!
//   end("Text...")                         -> closes the chat box after this entry
//   ask_yn("Question?", "@yes", "@no")     -> reusable Yes/No (use nullptr to continue right below, "@end" to close)
//   ask2("Q?", "Opt1", "@a", "Opt2", "@b") -> inline 2-choice question
//   ask3("Q?", "A", "@a", "B", "@b", "C", "@c") -> inline 3-choice question
//   if_following("@tag") / if_night("@tag")     -> jump to @tag if condition holds, else continue below
//   rand_from(tag_list) / rand2 / rand3         -> pick a random @tag!
//
//   Chainable modifiers on any line()/end()/ask*():
//     .emo(EMO_HAPPY)          change portrait emotion (EMO_NEUTRAL/HAPPY/SAD/ANGRY/SHOCK/SMUG)
//     .act(ACT_FOLLOW)         trigger action (ACT_FOLLOW / ACT_STOP_FOLLOW / ACT_BATTLE)
//     .tag_as("@menu")         give this line a jump label
//     .go("@menu")             jump to a label instead of continuing to the next line
//     .save_start("@menu")     remember this label as where the NPC starts next time you talk
//     .end()                   close the chat box after this line
// ================================================================================================

namespace
{
    unsigned rng_state = 2463534242u;

    int random_int(int limit)          // returns 0 .. limit-1
    {
        rng_state ^= rng_state << 13;
        rng_state ^= rng_state >> 17;
        rng_state ^= rng_state << 5;
        return int(rng_state % unsigned(limit));
    }

    enum NpcState { NPC_WAIT, NPC_WALK };

    constexpr int DLG_END  = -1;     // closes the chat box
    constexpr int DLG_KEEP = -1;     // leave the NPC's starting node alone
    constexpr int DLG_NEXT = -2;     // automatically advance to the next entry in the array

    enum { ACT_NONE, ACT_FOLLOW, ACT_STOP_FOLLOW, ACT_BATTLE };

    enum // traits
    {
        TRAIT_LAZY      = 1 << 0,
        TRAIT_SPEEDY    = 1 << 1,
        TRAIT_INTROVERT = 1 << 2,
        TRAIT_EXTROVERT = 1 << 3,
        TRAIT_WALKER    = 1 << 4,
        TRAIT_PLAYFUL   = 1 << 5,
    };

    constexpr int BUFF_LAZY_PHYS       = 20;
    constexpr int BUFF_SPEEDY_SPEED    = 15;
    constexpr int BUFF_INTROVERT_DEF   = 10;
    constexpr int BUFF_EXTROVERT_MAGIC = 20;
    constexpr int BUFF_WALKER_JUMP     = 6;
    constexpr int BUFF_PLAYFUL_DAMAGE  = 10;

    battle::Buff buff_from_traits(int traits)
    {
        battle::Buff b;
        if(traits & TRAIT_LAZY)      { b.phys_pct  += BUFF_LAZY_PHYS; }
        if(traits & TRAIT_SPEEDY)    { b.speed_pct += BUFF_SPEEDY_SPEED; }
        if(traits & TRAIT_INTROVERT) { b.defense   += BUFF_INTROVERT_DEF; }
        if(traits & TRAIT_EXTROVERT) { b.magic_pct += BUFF_EXTROVERT_MAGIC; }
        if(traits & TRAIT_WALKER)    { b.jump_pct  += BUFF_WALKER_JUMP; }
        if(traits & TRAIT_PLAYFUL)   { b.phys_pct  += BUFF_PLAYFUL_DAMAGE; b.magic_pct += BUFF_PLAYFUL_DAMAGE; }
        return b;
    }

    struct Choice
    {
        const char* text;
        int next;
    };

    constexpr int MAX_INLINE_CHOICES = 3;

    struct InlineChoice
    {
        const char* label = nullptr;
        int next = DLG_NEXT;
        const char* next_tag = nullptr;
    };

    enum Emotion : uint8_t
    {
        EMO_NEUTRAL = 0,
        EMO_HAPPY,
        EMO_SAD,
        EMO_ANGRY,
        EMO_SHOCK,
        EMO_SMUG,
    };

    enum NodeKind : uint8_t
    {
        NODE_SAY = 0,
        NODE_RAND,
        NODE_IF_FOLLOW,
        NODE_IF_NIGHT,
    };

    struct DialogueNode
    {
        const char* text = "";
        int next = DLG_NEXT;
        const Choice* choices = nullptr;
        int choice_count = 0;
        int action = ACT_NONE;
        int set_start = DLG_KEEP;
        int emotion = EMO_NEUTRAL;

        const char* tag = nullptr;
        const char* next_tag = nullptr;
        const char* set_start_tag = nullptr;
        InlineChoice inline_choices[MAX_INLINE_CHOICES] = {};
        const char* const* rand_tags = nullptr;
        int rand_count = 0;
        uint8_t kind = NODE_SAY;

        constexpr DialogueNode tag_as(const char* t) const      { DialogueNode n = *this; n.tag = t; return n; }
        constexpr DialogueNode emo(int e) const                 { DialogueNode n = *this; n.emotion = e; return n; }
        constexpr DialogueNode act(int a) const                 { DialogueNode n = *this; n.action = a; return n; }
        constexpr DialogueNode go(const char* t) const          { DialogueNode n = *this; n.next_tag = t; return n; }
        constexpr DialogueNode go(int idx) const                { DialogueNode n = *this; n.next = idx; n.next_tag = nullptr; return n; }
        constexpr DialogueNode end() const                      { DialogueNode n = *this; n.next = DLG_END; n.next_tag = nullptr; return n; }
        constexpr DialogueNode save_start(const char* t) const  { DialogueNode n = *this; n.set_start_tag = t; return n; }
        constexpr DialogueNode save_start(int idx) const        { DialogueNode n = *this; n.set_start = idx; n.set_start_tag = nullptr; return n; }
    };

    struct DialogueScript
    {
        const DialogueNode* nodes = nullptr;
        int count = 0;

        constexpr DialogueScript() = default;
        constexpr DialogueScript(decltype(nullptr)) : nodes(nullptr), count(0) {}
        template<int N>
        constexpr DialogueScript(const DialogueNode (&arr)[N]) : nodes(arr), count(N) {}
        constexpr explicit operator bool() const { return nodes != nullptr; }
    };

    // Legacy helpers (kept 100% compatible with map_maker.py / game_objects.h)
    constexpr DialogueNode say(const char* text, int next = DLG_END, int action = ACT_NONE,
                               int set_start = DLG_KEEP, int emotion = EMO_NEUTRAL)
    {
        return DialogueNode{ text, next, nullptr, 0, action, set_start, emotion };
    }

    template<int N>
    constexpr DialogueNode ask(const char* text, const Choice (&choices)[N], int emotion = EMO_NEUTRAL)
    {
        return DialogueNode{ text, DLG_END, choices, N, ACT_NONE, DLG_KEEP, emotion };
    }

    // Modern Animal-Crossing-style helpers
    constexpr DialogueNode line(const char* text, int emotion = EMO_NEUTRAL)
    {
        return DialogueNode{ text, DLG_NEXT, nullptr, 0, ACT_NONE, DLG_KEEP, emotion };
    }

    constexpr DialogueNode end(const char* text, int emotion = EMO_NEUTRAL)
    {
        return DialogueNode{ text, DLG_END, nullptr, 0, ACT_NONE, DLG_KEEP, emotion };
    }

    constexpr DialogueNode ask2(const char* text,
                                const char* label0, const char* tag0,
                                const char* label1, const char* tag1,
                                int emotion = EMO_NEUTRAL)
    {
        DialogueNode n;
        n.text = text;
        n.next = DLG_END;
        n.choice_count = 2;
        n.emotion = emotion;
        n.inline_choices[0] = InlineChoice{ label0, DLG_NEXT, tag0 };
        n.inline_choices[1] = InlineChoice{ label1, DLG_NEXT, tag1 };
        return n;
    }

    constexpr DialogueNode ask3(const char* text,
                                const char* label0, const char* tag0,
                                const char* label1, const char* tag1,
                                const char* label2, const char* tag2,
                                int emotion = EMO_NEUTRAL)
    {
        DialogueNode n;
        n.text = text;
        n.next = DLG_END;
        n.choice_count = 3;
        n.emotion = emotion;
        n.inline_choices[0] = InlineChoice{ label0, DLG_NEXT, tag0 };
        n.inline_choices[1] = InlineChoice{ label1, DLG_NEXT, tag1 };
        n.inline_choices[2] = InlineChoice{ label2, DLG_NEXT, tag2 };
        return n;
    }

    // Reusable Yes/No (pass nullptr to continue to the very next line, or "@end" to close)
    constexpr DialogueNode ask_yn(const char* text, const char* yes_tag, const char* no_tag, int emotion = EMO_NEUTRAL)
    {
        return ask2(text, "Yes", yes_tag, "No", no_tag, emotion);
    }

    constexpr DialogueNode if_following(const char* then_tag)
    {
        DialogueNode n;
        n.kind = NODE_IF_FOLLOW;
        n.next = DLG_NEXT;
        n.next_tag = then_tag;
        return n;
    }

    constexpr DialogueNode if_night(const char* then_tag)
    {
        DialogueNode n;
        n.kind = NODE_IF_NIGHT;
        n.next = DLG_NEXT;
        n.next_tag = then_tag;
        return n;
    }

    template<int N>
    constexpr DialogueNode rand_from(const char* const (&tags)[N])
    {
        DialogueNode n;
        n.kind = NODE_RAND;
        n.rand_tags = tags;
        n.rand_count = N;
        return n;
    }

    constexpr DialogueNode rand2(const char* t0, const char* t1)
    {
        DialogueNode n;
        n.kind = NODE_RAND;
        n.choice_count = 2;
        n.inline_choices[0] = InlineChoice{ nullptr, DLG_NEXT, t0 };
        n.inline_choices[1] = InlineChoice{ nullptr, DLG_NEXT, t1 };
        return n;
    }

    constexpr DialogueNode rand3(const char* t0, const char* t1, const char* t2)
    {
        DialogueNode n;
        n.kind = NODE_RAND;
        n.choice_count = 3;
        n.inline_choices[0] = InlineChoice{ nullptr, DLG_NEXT, t0 };
        n.inline_choices[1] = InlineChoice{ nullptr, DLG_NEXT, t1 };
        n.inline_choices[2] = InlineChoice{ nullptr, DLG_NEXT, t2 };
        return n;
    }

    struct NpcDef
    {
        const char* name;
        const bn::sprite_item* sprite_item;
        int map;
        int x, y;
        int wander_radius;
        int traits;
        DialogueScript nodes;
        int start_node;
        const battle::FighterDef* fight = nullptr;
        const bn::sprite_item* portrait = &bn::sprite_items::ow_portraits;
    };

    // ---- DIALOGUES ----

    constexpr const char* rodgey_chats[] = { "@r_chat1", "@r_chat2", "@r_chat3" };

    constexpr DialogueNode rodgey_nodes[] =
    {
        line("Yo Waffles!! Look at the view up here!", EMO_HAPPY),
        end("Come hang out whenever ya want!").save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        ask3("What's the move, buddy?", "Fight", "@fight_q", "Chat", "@chat", "Nothing", "@end"),

        rand_from(rodgey_chats).tag_as("@chat"),
        end("The breeze up on this cliff hits different!", EMO_HAPPY).tag_as("@r_chat1"),
        end("I bet you can't beat me in a race down the stairs!", EMO_SMUG).tag_as("@r_chat2"),
        end("Remember: press B to sprint!", EMO_NEUTRAL).tag_as("@r_chat3"),

        ask_yn("Ooh, going on an adventure? Can I come?", nullptr, "@no").tag_as("@follow_q"),
        end("Heck yeah! Lead the way!", EMO_HAPPY).act(ACT_FOLLOW),
        end("Aw, alright! I'll stay up here!").tag_as("@no"),

        ask_yn("Oh, wanna practice with me?", "@fight", "@no").tag_as("@fight_q"),
        end("Alright, show me what you got!", EMO_ANGRY).tag_as("@fight").act(ACT_BATTLE),

        ask_yn("Want me to wait here?", nullptr, "@keep").tag_as("@stop_q"),
        end("Gotcha, I'll chill right here!").act(ACT_STOP_FOLLOW),
        end("Sweet, let's keep rolling!").tag_as("@keep"),
    };

    constexpr const char* snep_chats[] = { "@chat1", "@chat2", "@chat3" };

    constexpr DialogueNode snep_nodes[] =
    {
        line("Babe."),
        line("Why did you trap me in a GBA game?! Look how cozy this new plaza is though...", EMO_SHOCK),
        line("Im so gonna date you later.", EMO_SMUG),
        line("No one can see us here right?"),
        line("..."),
        line("Unless you upload the footage of this game."),
        ask2("Are you okay?", "Yes", "@ok_yes", "Not really", "@ok_no"),

        end("Good. I was worried.", EMO_HAPPY).tag_as("@ok_yes").save_start("@menu"),
        end("Aw... I'm here for you.", EMO_SAD).tag_as("@ok_no").save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        ask3("Need anything?", "Follow me", "@follow_q", "Chat", "@chat", "Fight", "@fight"),

        rand_from(snep_chats).tag_as("@chat"),
        end("Just enjoying the breeze with you.", EMO_HAPPY).tag_as("@chat1"),
        end("Don't forget to check your phone clock!", EMO_SMUG).tag_as("@chat2"),
        end("Whenever you wanna spar, just say the word!", EMO_NEUTRAL).tag_as("@chat3"),

        ask_yn("Huh, want me to follow you?", nullptr, "@follow_no").tag_as("@follow_q"),
        line("Okay! You can run."),
        end("Im sure I can keep up!").act(ACT_FOLLOW),
        end("Alright, I'll stay here.").tag_as("@follow_no"),

        ask3("Want me to wait here?", "Wait here", nullptr, "Keep going", "@keep", "Fight", "@fight").tag_as("@stop_q"),
        end("Okay, I'll wait here.").act(ACT_STOP_FOLLOW),
        end("Okay, lets go!").tag_as("@keep"),

        end("Aight, lets train :3").tag_as("@fight").act(ACT_BATTLE),
    };

    constexpr DialogueNode fox_nodes[] =
    {
        line("Woah!", EMO_SHOCK),
        line("You're Me! I'm You! How did two Waffles end up in the same plaza?", EMO_SHOCK),
        end("Well hi there cutie!", EMO_HAPPY).save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        ask3("What's up, me?", "Follow", "@follow_q", "Fight", "@fight_q", "Nothing", "@end"),

        ask_yn("Huh, want me to follow you?", nullptr, "@follow_no").tag_as("@follow_q"),
        end("Oh, Okay. Lets go :3").act(ACT_FOLLOW),
        end("Oh, uhm okay then.").tag_as("@follow_no"),

        ask_yn("Want me to stop following you?", nullptr, "@keep").tag_as("@stop_q"),
        end("Okay then, Unfollowed!").act(ACT_STOP_FOLLOW),
        end("Okay, lets gooo uwu!").tag_as("@keep"),

        ask2("Fight? Me versus me!", "Lets try", nullptr, "Nope", "@end").tag_as("@fight_q"),
        end("Im gonna wet you. Literally uwu").act(ACT_BATTLE),
    };

    constexpr DialogueNode umb_nodes[] =
    {
        line("Wsg Waffles owo"),
        line("I'm just chilling in this forest."),
        end("I'm thinking of practicing my Dark Magic.").save_start("@rest"),

        end("Still working on it owo").tag_as("@rest").save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        // line("Do you know a better place for me"),
        ask3("Do you know a better place for me to practice my dark magic?", "Yes", nullptr, "No", "@no", "Fight", "@fight"),
        end("Alright owo, show me!").act(ACT_FOLLOW),
        end("Aww, alright then.").tag_as("@no"),

        ask3("So... Here?", "Right here", nullptr, "Not yet", "@keep", "Fight", "@fight").tag_as("@stop_q"),
        end("Alright, Thanks!").act(ACT_STOP_FOLLOW).save_start("@moved"),
        end("Oooo Alr").tag_as("@keep"),

        if_following("@stop_q").tag_as("@moved"),
        line("Yeah this is better.. but").go("@menu"),

        end("Alright, let's battle owo!").tag_as("@fight").act(ACT_BATTLE),
    };

    constexpr DialogueNode harue_nodes[] =
    {
        line("Heyya Son, Good day!"),
        line("I cant wait to fight soon."),
        end("Just polishing my ol weapon yknow?").save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        ask3("Huh, want to show me something?", "Yes, Dad", nullptr, "Fight!", "@fight", "Nah", "@nah"),
        end("Oh, lead the way son!").act(ACT_FOLLOW),
        end("Goodluck out there.").tag_as("@nah"),

        ask3("Is that all, Son?", "Yeah..", nullptr, "Fight!", "@fight", "Not yet.", "@keep").tag_as("@stop_q"),
        end("That was fun.").act(ACT_STOP_FOLLOW),
        end("Okie dokie then. Lead the way!").tag_as("@keep"),

        end("Alright son, show me what you got!").tag_as("@fight").act(ACT_BATTLE),
    };

    constexpr DialogueNode dain_nodes[] =
    {
        line("Hey Son, How are you? hm?"),
        line("Just cooking up meal for us."),
        end("I cant wait to support you on your journey.").save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        ask3("Hm? follow you?", "Yes, Dad", nullptr, "Fight!", "@fight", "Nah", "@nah"),
        end("Mm okie, go").act(ACT_FOLLOW),
        end("Goodluck out there.").tag_as("@nah"),

        ask3("Is that all, Son?", "Yeah..", nullptr, "Fight!", "@fight", "Not yet.", "@keep").tag_as("@stop_q"),
        end("That was fun.").act(ACT_STOP_FOLLOW),
        end("Okie dokie, let's keep going!").tag_as("@keep"),

        end("Alright son, show me your cooking!").tag_as("@fight").act(ACT_BATTLE),
    };

    constexpr const char* shuchi_chats[] = { "@s_chat1", "@s_chat2", "@s_chat3", "@s_chat4","@s_chat5" };
    constexpr DialogueNode shuchi_nodes[] =
    {
        line("Heyya Bestia, How are you?", EMO_HAPPY),
        line("I can't wait for your game to finish, I do need my workplace now...", EMO_NEUTRAL),
        end("Well anyways...").save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        ask3("Whats up?", "Follow me", "@follow_q", "Chat", "@chat", "Nothing", "@end"),

        ask_yn("Do you want me to follow you?", nullptr, "@follow_no").tag_as("@follow_q"),
        end("Alright, let's go!").act(ACT_FOLLOW),
        end("Okay, I'll stay here.").tag_as("@follow_no"),

        ask_yn("Do you want me to stop following you?", nullptr, "@keep").tag_as("@stop_q"),
        end("Okay then, I'll wait here.").act(ACT_STOP_FOLLOW),
        end("Okay, let's keep going!").tag_as("@keep"),

        rand_from(shuchi_chats).tag_as("@chat"),
        end("I love the smell of the ocean in the morning.", EMO_HAPPY).tag_as("@s_chat1"),
        end("I wonder if I can make a new recipe with this.", EMO_NEUTRAL).tag_as("@s_chat2"),
        end("I hope you don't mind me working here.", EMO_NEUTRAL).tag_as("@s_chat3"),
        line("Yknow bestie, I kinda get why you like being small", EMO_HAPPY).tag_as("@s_chat4"),
        end("Its because it makes you cute", EMO_SMUG),
        end("The smell of fresh air is... refreshing", EMO_NEUTRAL).tag_as("@s_chat5"),


        // end("Alright, let's battle!").tag_as("@fight").act(ACT_BATTLE),
    };
    constexpr DialogueNode dhenzel_nodes[] =
    {
        line("Hey, you!", EMO_ANGRY),
        line("I heard you were looking for me.", EMO_HAPPY),
        end("Well, here I am.").save_start("@menu"),

        if_following("@stop_q").tag_as("@menu"),
        ask3("What do you want?", "Follow me", "@follow_q", "Fight!", "@fight", "Nothing", "@end"),

        ask_yn("Do you want me to follow you?", nullptr, "@follow_no").tag_as("@follow_q"),
        end("Alright, let's go!").act(ACT_FOLLOW),
        end("Okay, I'll stay here.").tag_as("@follow_no"),

        ask_yn("Do you want me to stop following you?", nullptr, "@keep").tag_as("@stop_q"),
        end("Okay then, I'll wait here.").act(ACT_STOP_FOLLOW),
        end("Okay, let's keep going!").tag_as("@keep"),

        end("Alright, let's battle!").tag_as("@fight").act(ACT_BATTLE),
    };
    constexpr DialogueNode paolo_nodes[] =
    {
        line("Huh?", EMO_ANGRY),
        line("Dialogue Test", EMO_HAPPY),
        end("Enjoy my unfinished dialogues").save_start("@menu"),

        end("Yep, still unfinished. Come back next year", EMO_SMUG).tag_as("@menu"),
    };
}

#endif
