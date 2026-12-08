// ================================================================================================
// SCRIPTED FIGHTS (the Deltarune-style fights: tutorials, bosses that talk, fourth-wall breaks)
//
// NOT a normal header: battle.h #includes it INSIDE `namespace battle`, before class Battle.
//
// A fight script is a BattleScript. The easy way to write one is StepScript: a list of STEPS (run one after the
// other) plus TRIGGERS (things that fire once when something happens in the fight).
//
//   constexpr Step my_steps[] =
//   {
//       say_("@player", "What just happened?!"),     // pauses the fight, A closes the box.  "@player" = the player's name
//       allow_(BTN_LEFT | BTN_RIGHT),                // from now on only these buttons work (BTN_ALL = everything)
//       press_(0, BTN_LEFT | BTN_RIGHT),             // wait until the player presses one of them
//       hide_(1, false), warp_(1, 180),              // show fighter 1, move it to x = 180
//       call_(my_function),                          // run ANY code: void my_function(ScriptCtx& c) { c.fight->f[0].hp = 1; }
//       end_(-1),                                    // end the fight now (+1 = player wins, -1 = player loses)
//   };
//   constexpr Trigger my_triggers[] =
//   {
//       trig_hp(1, 50, "Kevin", "Ugh you're getting on my nerves."),       // fighter 1 under 50% HP: floating text
//       trig_magic_hit(1, "Kevin", "Water? You think water can hurt me?"),
//       trig_win("Kevin", "Ahh... not bad fox."),                          // after the KO, before the result screen
//   };
//   StepScript my_script(my_steps, sizeof(my_steps) / sizeof(Step), my_triggers, sizeof(my_triggers) / sizeof(Trigger));
//
// Then start the fight with that script (see run_scripted_fight in game_story.h). Fighters: 0 = the player, 1 = the foe.
// ScriptCtx has everything: c.fight->f[i].hp / x16 / y16 / state, c.frame, c.hp_pct(i), c.say(), c.shout()...
// ================================================================================================

enum : unsigned
{
    BTN_LEFT = 1, BTN_RIGHT = 2, BTN_UP = 4, BTN_DOWN = 8, BTN_A = 16, BTN_B = 32,
    BTN_JUMP = 64, BTN_SHIELD = 128, BTN_FS = 256, BTN_ALL = 511,
};

struct ScriptCtx
{
    Fight* fight = nullptr;
    int frame = 0;                      // frames the fight has run (paused dialogues don't count)
    unsigned held = 0;                  // the player's REAL buttons right now (BTN_...), even the ones that are not allowed
    unsigned pressed = 0;               // ...and the ones that went down this frame
    unsigned allow = BTN_ALL;           // which buttons work for the player (stays until you change it)
    bool freeze_ai[MAX_FIGHTERS] = {};  // true = that fighter's computer does nothing
    bool ending = false;                // true while the fight is over and the script may still talk
    int result = 0;                     // (when ending) +1 the player won, -1 the player lost
    bool end_busy = false;              // (when ending) set it while the script still has something to say
    bool dialog_open = false;

    // requests: the script fills them, the battle runs them
    const char* say_speaker = nullptr;
    const char* say_text = nullptr;
    bool say_pause = false;             // false: the box shows while the fight keeps going (Deltarune style); true: the fight waits for A
    int act_frames[MAX_FIGHTERS] = {};  // act_(): a computer fighter presses these buttons for this many frames
    unsigned act_btns[MAX_FIGHTERS] = {};
    const char* float_speaker = nullptr;
    const char* float_text = nullptr;
    int float_frames = 150;
    int force_result = 0;
    const char* say_speaker_shown = nullptr;   // (used by the dialogue box)
    const char* say_text_shown = nullptr;

    int hp_pct(int i) const { return fight->f[i].hp * 100 / fight->f[i].stats->max_hp; }
    void say(const char* who, const char* text, bool pause = false) { say_speaker = who; say_text = text; say_pause = pause; }
    void act(int fighter, unsigned buttons, int frames) { act_btns[fighter] = buttons; act_frames[fighter] = frames; }
    void shout(const char* who, const char* text, int frames = 150) { float_speaker = who; float_text = text; float_frames = frames; }
    void win()  { force_result = 1; }
    void lose() { force_result = -1; }
};

class BattleScript
{
public:
    virtual ~BattleScript() {}
    virtual void reset() {}
    virtual void update(ScriptCtx& c) = 0;
};

// ---------------- steps ----------------
enum StepOp : uint8_t { SO_SAY, SO_SHOUT, SO_WAIT, SO_ALLOW, SO_PRESS, SO_FREEZE, SO_HIDE, SO_WARP, SO_HP, SO_END, SO_CALL, SO_ACT };
struct Step
{
    uint8_t op;
    int a = 0, b = 0;
    const char* s1 = nullptr;
    const char* s2 = nullptr;
    void (*fn)(ScriptCtx&) = nullptr;
    int c = 0;
};
// say_ = a box that types out and goes away by itself while the fight KEEPS RUNNING (Deltarune style).
// say_pause_ = the fight freezes until the player presses A.
constexpr Step say_(const char* who, const char* text)         { return Step{ SO_SAY, 0, 0, who, text }; }
constexpr Step say_pause_(const char* who, const char* text)   { return Step{ SO_SAY, 1, 0, who, text }; }
// act_(fighter, BTN_..., frames): make a computer-controlled fighter (a partner) press buttons, e.g. act_(2, BTN_B, 6) = Waffles casts her magic
constexpr Step act_(int fighter, unsigned buttons, int frames) { return Step{ SO_ACT, fighter, int(buttons), nullptr, nullptr, nullptr, frames }; }
constexpr Step shout_(const char* who, const char* text)       { return Step{ SO_SHOUT, 0, 0, who, text }; }
constexpr Step wait_(int frames)                               { return Step{ SO_WAIT, frames }; }
constexpr Step allow_(unsigned buttons)                        { return Step{ SO_ALLOW, int(buttons) }; }
constexpr Step press_(unsigned held_any, unsigned pressed_any) { return Step{ SO_PRESS, int(held_any), int(pressed_any) }; }   // wait for (held_any is 0 or one of them is held) AND one of pressed_any goes down
constexpr Step freeze_(int fighter, bool on)                   { return Step{ SO_FREEZE, fighter, on }; }
constexpr Step hide_(int fighter, bool on)                     { return Step{ SO_HIDE, fighter, on }; }
constexpr Step warp_(int fighter, int x)                       { return Step{ SO_WARP, fighter, x }; }
constexpr Step hp_(int fighter, int hp)                        { return Step{ SO_HP, fighter, hp }; }
constexpr Step end_(int result)                                { return Step{ SO_END, result }; }
constexpr Step call_(void (*fn)(ScriptCtx&))                   { return Step{ SO_CALL, 0, 0, nullptr, nullptr, fn }; }

// ---------------- triggers ----------------
enum TrigOn : uint8_t { TR_HP_BELOW, TR_FIRST_MAGIC_HIT, TR_WIN, TR_LOSE };
struct Trigger
{
    uint8_t on;
    int fighter;
    int value;
    const char* who;
    const char* text;
    bool pause;                          // true = a dialogue box that pauses the fight, false = text floating at the top
    void (*fn)(ScriptCtx&) = nullptr;    // optional: run code when it fires
};
constexpr Trigger trig_hp(int fighter, int percent, const char* who, const char* text, bool pause = false) { return Trigger{ TR_HP_BELOW, fighter, percent, who, text, pause }; }
constexpr Trigger trig_magic_hit(int fighter, const char* who, const char* text, bool pause = false)       { return Trigger{ TR_FIRST_MAGIC_HIT, fighter, 0, who, text, pause }; }
constexpr Trigger trig_win(const char* who, const char* text)  { return Trigger{ TR_WIN, 0, 0, who, text, true }; }
constexpr Trigger trig_lose(const char* who, const char* text) { return Trigger{ TR_LOSE, 0, 0, who, text, true }; }
constexpr Trigger trig_call(uint8_t on, int fighter, int value, void (*fn)(ScriptCtx&)) { return Trigger{ on, fighter, value, nullptr, nullptr, false, fn }; }

class StepScript : public BattleScript
{
public:
    StepScript(const Step* steps, int step_count, const Trigger* trig = nullptr, int trig_count = 0) :
        _steps(steps), _n(step_count), _trig(trig), _tn(trig_count) {}

    void reset() override { _i = 0; _timer = 0; _issued = false; _fired = 0; _prev_hp[0] = _prev_hp[1] = -1; }

    void update(ScriptCtx& c) override
    {
        if(c.ending) { update_ending(c); return; }
        update_triggers(c);
        if(_i >= _n) { return; }
        const Step& s = _steps[_i];
        switch(s.op)
        {
            case SO_SAY:
                if(!_issued) { c.say(s.s1, s.s2, s.a != 0); _issued = true; return; }
                if(c.dialog_open) { return; }        // (a non-pausing box is still typing / showing)
                _issued = false; ++_i;
                break;
            case SO_ACT:   c.act(s.a, unsigned(s.b), s.c); ++_i; break;
            case SO_SHOUT: c.shout(s.s1, s.s2); ++_i; break;
            case SO_WAIT:  if(++_timer >= s.a) { _timer = 0; ++_i; } break;
            case SO_ALLOW: c.allow = unsigned(s.a); ++_i; break;
            case SO_PRESS:
                if((s.a == 0 || (c.held & unsigned(s.a))) && (c.pressed & unsigned(s.b))) { ++_i; }
                break;
            case SO_FREEZE: c.freeze_ai[s.a] = s.b != 0; ++_i; break;
            case SO_HIDE:   c.fight->f[s.a].hidden = s.b != 0; ++_i; break;
            case SO_WARP:   c.fight->f[s.a].x16 = s.b * FP; ++_i; break;
            case SO_HP:     c.fight->f[s.a].hp = s.b; ++_i; break;
            case SO_END:    if(s.a > 0) { c.win(); } else { c.lose(); } ++_i; break;
            case SO_CALL:   s.fn(c); ++_i; break;
            default: ++_i; break;
        }
    }

private:
    void fire(ScriptCtx& c, const Trigger& t, int k)
    {
        _fired |= (1u << k);
        if(t.fn) { t.fn(c); }
        if(!t.text) { return; }
        if(t.pause || c.ending) { c.say(t.who, t.text, true); } else { c.shout(t.who, t.text); }
    }

    void update_triggers(ScriptCtx& c)
    {
        for(int k = 0; k < _tn && k < 32; ++k)
        {
            if(_fired & (1u << k)) { continue; }
            const Trigger& t = _trig[k];
            const Fighter& f = c.fight->f[t.fighter];
            if(t.on == TR_HP_BELOW && f.hp * 100 <= f.stats->max_hp * t.value) { fire(c, t, k); }
            else if(t.on == TR_FIRST_MAGIC_HIT && t.fighter < 2 && _prev_hp[t.fighter] >= 0 && f.hp < _prev_hp[t.fighter] && magic_in_play(c)) { fire(c, t, k); }
        }
        _prev_hp[0] = c.fight->f[0].hp;
        _prev_hp[1] = c.fight->f[1].hp;
    }

    static bool magic_in_play(const ScriptCtx& c)
    {
        if(c.fight->f[0].move_magic) { return true; }
        for(int i = 0; i < MAX_PROJECTILES; ++i) { if(c.fight->proj[i].active && c.fight->proj[i].owner == 0) { return true; } }
        return false;
    }

    void update_ending(ScriptCtx& c)
    {
        for(int k = 0; k < _tn && k < 32; ++k)
        {
            if(_fired & (1u << k)) { continue; }
            const Trigger& t = _trig[k];
            if((t.on == TR_WIN && c.result > 0) || (t.on == TR_LOSE && c.result < 0)) { fire(c, t, k); if(t.text) { c.end_busy = true; return; } }
        }
        c.end_busy = false;
    }

    const Step* _steps;
    int _n;
    const Trigger* _trig;
    int _tn;
    int _i = 0, _timer = 0;
    bool _issued = false;
    uint32_t _fired = 0;
    int _prev_hp[2] = { -1, -1 };
};
