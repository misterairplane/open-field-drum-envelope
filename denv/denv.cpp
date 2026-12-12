// drum envelope: each key of a drum kit gets an attack and a release of its own, and its own choice of when the release
// begins. An open-field pack of level 7 that changes six places of the firmware (denv/profile.json, denv.s).
//
// What the owner meets. The drum sampler's own page, shift held, shows the key's fade in the top line: ATTACK n,
// RELEASE n or ATT+REL n, and a click of the grey knob goes from one to the next, as it always does. The drum sampler
// has one amount a key, which the three share. With this pack the three are views of two values a key:
//   ATTACK   the key's attack; turning the grey knob changes it alone
//   RELEASE  the key's release; turning changes it alone
//   ATT+REL  both: turning moves the two by the same amount (each stops at 0 and at the top); n is the larger
// A long press of the grey knob (shift held, half a second or more) switches when the key's release begins:
//   at the slice's end (a dim sign: a line falling into a bar): the release is a fade that ends where the slice ends,
//            and after the key is let go only in the play modes the drum sampler does that in; as the drum sampler is
//   at the let-go (a white sign: an arrow up): the release begins when the key is let go, in every play mode, and
//            there is no fade before the slice's end
// The sign stands in the top line between L R and the fade while shift is held, for a key whose release begins at the
// let-go (white: on for as long as the key has it). For a key at the slice's end (stock) it is hidden, and shows (dim)
// only while the grey knob is down and for a moment (SHOW_MS) after a long press switched the key back.
//
// A key is the drum sampler's own until the owner turns its fade or switches its release with the pack: until then
// it plays exactly as it does without the pack. The first turn takes the key's fade as the drum sampler had it (its
// mode and amount) and goes on from there.
//
// Where it is kept. With the drum sound, under the key `denv`: an array of the kit's 24 keys, each 0 (the drum
// sampler's own) or the key's word as denv.s reads it. The drum sampler's own fields are left as the drum sampler
// wants them: the key's mode and amount stay the drum sampler's, set to what the page shows, so the sound loads and
// plays without the pack (or on stock firmware) as the drum sampler plays it, with the fade last shown.
//
// The firmware's words this reads (OS 1.7.3), single words:
//   0x11904708  the drum slot the owner sees (0 to 7)
//   0x11904734  a drum slot's engine type, a word a slot: 9 is the drum sampler
//   0x11902db0  the drum's key last played: the key the page shows and its knobs change (0 to 23)
//   0x84a03cc8  the keys' records: slot * 0x300 + key * 32; +0x10 the fade's mode in its low two bits, +0x18 the
//               fade's amount
// and it writes the amount (+0x18) of the key the page shows, so that the page shows the key's attack or release.

#include "build_r6e_card.h"
#include "denv_icons.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_drum_envelope OP1F_NAMED("op1f_card_drum_envelope");
#define CARD (&op1f_card_drum_envelope)

enum : u32 {
    DRUM_SHOWN = 0x11904708u,
    DRUM_TYPES = 0x11904734u,
    DRUM_KEY = 0x11902db0u,
    RECORDS = 0x84a03cc8u,
    SET = 0x80000000u,          // a key's word: ours
    KEY_UP = 0x40000000u,       // the release begins at the let-go
    MOST = 0x7fffu,             // the largest attack or release (an amount's top 15 bits)
};
enum {
    SLOTS = 8, KEYS = 24, DRUM_SAMPLER = 9, MODE_DRUM = 1, DRUM_SCREEN = 21, ASK_DRUM_ENGINE = 12, CARD_LEVEL_4 = 64,
    GREY = 2, GREY_CLICK = 56, GREY_PRESS = 63, LONG_MS = 500, TURN_MS = 500, FRAME_LEVEL_4 = 40,
    DRUM_ENGINE_VOICES = 2,     // base 63's OP1F_DRUM_ENGINE_VOICES, in a drum engine's head's flags: it sounds itself
};

// The sign's place on the page while shift is held: in the top line, between L R (which ends near x 196) and the
// fade's text (from x 248); its middle on the line's middle (y 20).
enum { ICON_X = 212, ICON_Y = 14 };
// The long press's bar, under the sign: it fills while the grey knob is held down, then blinks fast to say "let go".
enum { BAR_Y = ICON_Y + DENV_ICON_H + 2, BAR_H = 2, BLINK_SHIFT = 6, PRESS_STALE_MS = 3000, SHOW_MS = 1200 };
#define ICON_UP  OP1F_COLOUR(0xf2, 0xf2, 0xee)          // white: the release begins at the let-go
#define ICON_END OP1F_COLOUR(0x4a, 0x4c, 0x4e)          // dim: at the slice's end, as the drum sampler does
#define ICON_UNDER OP1F_COLOUR(0, 0, 0)                 // the top line's black, under the sign

static const char LOG_FILE[] = "../src/main/denv.cpp";
static const char KEY[] = "denv";

static inline u32 rd32(u32 a) { return *(volatile const u32*)a; }
static inline void wr32(u32 a, u32 v) { *(volatile u32*)a = v; }

extern "C" void denv_frame(const Op1fFrame* now) OP1F_NAMED("denv_frame");
extern "C" int denv_input(const Op1fInput* e) OP1F_NAMED("denv_input");
extern "C" void denv_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("denv_changed");

// Read by denv.s on the audio thread (and the key thread, at a voice's start): a word a key, slot * 24 + key.
// Each word written whole, on the display thread.
extern "C" volatile u32 denv_keys[SLOTS * KEYS] OP1F_NAMED("denv_keys");
volatile u32 denv_keys[SLOTS * KEYS];
// The word of the key whose voice the render is on: denv.s's own, written and read on the audio thread.
extern "C" volatile u32 denv_cur OP1F_NAMED("denv_cur");
volatile u32 denv_cur;

static struct {
    volatile u32 reread;        // slots whose kept value is to be read again (from `changed`)
    volatile u32 toggle;        // 1 + slot * 24 + key whose release the owner switched (from the input function), 0 none
    volatile u32 turned;        // 1 + the ms the grey knob was last turned on the page with shift held, 0 not lately
    volatile u32 pressed;       // the grey knob is down: 1 + the ms it went down at, 0 not
    u32 shown_at;               // 1 + the ms of the last long press's switch: the sign shows a moment after, 0 none
    u32 drawn;                  // the sign was painted at the last frame: its place is to be cleared once it hides
    u32 write;                  // slots whose value is still to be set (op1f_value_set said not now)
    u32 seen;                   // 1 + slot * 24 + key the page showed at the last frame, 0 none
    u32 mode, amount;           // its fade's mode and amount as the last frame left them
    u32 start, end;             // its slice's points then: a kit that loads changes them, a click of the knob does not
    volatile u32 ride_screen;   // the screen of a drum engine's page standing in for the drum sampler's, 0 none shown
} st;

static u32 record(u32 slot, u32 key) { return RECORDS + slot * 0x300u + key * 32u; }

// The drum sampler's page: its own screen, or the page of a pack's drum engine that stands in for it (base 43 and
// on: a drum slot that rides a pack's drum engine still plays the drum sampler, and the engine's page is shown on the
// base's screen for packs' pages, where it may hand the knobs on to the drum sampler's page, its fade line too).
static int on_drum_page(unsigned mode, unsigned screen, u32* slot) {
    if (mode != (unsigned)MODE_DRUM) return 0;
    if (screen != (unsigned)DRUM_SCREEN && (st.ride_screen == 0 || screen != st.ride_screen)) return 0;
    u32 g = rd32(DRUM_SHOWN);
    if (g >= (u32)SLOTS || rd32(DRUM_TYPES + 4u * g) != (u32)DRUM_SAMPLER) return 0;
    *slot = g;
    return 1;
}

// Whether the page the frame shows is that of a pack with a drum engine of a page only (an ask of kind
// OP1F_ASK_DRUM_ENGINE whose head's flags lack DRUM_ENGINE_VOICES): the drum sampler sounds under it, its fades too.
// A drum engine that sounds (base 63) plays the drum sound's voices in the drum sampler's place, which then does not
// render at all: its fades are not heard, so the pack leaves such a page alone (no sign, no turn, no press taken).
static int drum_engine_page(const Op1fCard* card) {
    if (!card || card->bytes < (unsigned)CARD_LEVEL_4 || card->level < 4u || !card->asks) return 0;
    unsigned n = card->ask_count;
    if (n > (unsigned)OP1F_ASKS_MOST) return 0;
    for (unsigned i = 0; i < n; ++i) {
        if (card->asks[i].kind != (unsigned)ASK_DRUM_ENGINE) continue;
        const Op1fKindHead* head = (const Op1fKindHead*)card->asks[i].what;
        if (!head || card->asks[i].bytes < sizeof(Op1fKindHead) || head->bytes < sizeof(Op1fKindHead)) return 1;
        if ((head->flags & (unsigned)DRUM_ENGINE_VOICES) == 0) return 1;
    }
    return 0;
}

static u32 attack_of(u32 w) { return (w >> 15) & MOST; }
static u32 release_of(u32 w) { return w & MOST; }
static u32 make(u32 keyup, u32 a, u32 r) { return SET | (keyup ? KEY_UP : 0u) | (a << 15) | r; }

// A key of the drum sampler's own, as a word of ours: its fade's mode and amount, the release at the slice's end.
static u32 taken(u32 mode, u32 amount) {
    u32 v = amount >> 16;
    if (v > MOST) v = MOST;
    return make(0, mode == 1u ? 0u : v, mode == 0u || mode == 3u ? 0u : v);
}

// What the page shows for a key of ours in a fade mode.
static u32 shown(u32 w, u32 mode) {
    u32 a = attack_of(w), r = release_of(w);
    if (mode == 1u) return r;
    if (mode == 2u) return a > r ? a : r;
    return a;
}

static u32 moved(u32 v, int by) {
    int n = (int)v + by;
    return n < 0 ? 0u : n > (int)MOST ? MOST : (u32)n;
}

extern "C" void denv_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    if (where == (unsigned)OP1F_KEEP_DRUM && which < (unsigned)SLOTS) st.reread |= 1u << which;
}

extern "C" int denv_input(const Op1fInput* e) {
    if (e->bytes < (unsigned)FRAME_LEVEL_4) return 0;
    u32 slot;
    if (!on_drum_page(e->mode, e->screen, &slot)) return 0;
    if (e->what == (unsigned)OP1F_TURN) {
        if (e->key == (unsigned)GREY) st.pressed = 0;      // turning is not a long press: the bar goes
        if (e->key == (unsigned)GREY && e->shift) st.turned = 1u + op1f_ms();
        return 0;                                       // the drum sampler changes the amount: the frame follows it
    }
    if (e->key == (unsigned)GREY_PRESS) {
        if (e->what == (unsigned)OP1F_DOWN || e->what == (unsigned)OP1F_DOWN_SHIFT) st.pressed = 1u + op1f_ms();
        return 0;
    }
    if (e->key == (unsigned)GREY_CLICK) {
        u32 p = st.pressed;
        st.pressed = 0;                                 // let go: the bar goes, shift held or not
        if (e->what != (unsigned)OP1F_DOWN_SHIFT) return 0;
        if (p && op1f_ms() - (p - 1u) >= (u32)LONG_MS) {
            u32 key = rd32(DRUM_KEY);
            if (key >= (u32)KEYS) return 0;
            st.toggle = 1u + slot * (u32)KEYS + key;
            return 1;                                   // a long press: ours; the drum sampler does not step its fade
        }
    }
    return 0;                                           // a click: the drum sampler steps its fade, as always
}

static int read_kept(u32 slot) {
    char text[400];
    int got = op1f_value_get(CARD, OP1F_KEEP_DRUM, slot, KEY, text, sizeof text);
    if (got == OP1F_NOT_NOW) return 0;                  // asked again at the next frame
    u32 words[KEYS];
    for (u32 k = 0; k < (u32)KEYS; ++k) words[k] = 0;
    if (got > 0 && text[0] == '[') {
        const char* p = text + 1;
        for (u32 k = 0; k < (u32)KEYS && *p && *p != ']'; ++k) {
            while (*p == ' ') ++p;
            int minus = *p == '-';
            if (minus) ++p;
            u32 v = 0;
            while (*p >= '0' && *p <= '9') v = v * 10u + (u32)(*p++ - '0');
            if (minus) v = 0u - v;
            words[k] = v & SET ? v : 0u;                // a word of ours, or the drum sampler's own
            while (*p == ' ') ++p;
            if (*p == ',') ++p;
        }
    }
    for (u32 k = 0; k < (u32)KEYS; ++k) denv_keys[slot * KEYS + k] = words[k];
    if (st.seen && (st.seen - 1u) / (u32)KEYS == slot) st.seen = 0;     // the page's key starts afresh
    return 1;
}

static char* put_int(char* p, u32 v) {
    if (v & SET) { *p++ = '-'; v = 0u - v; }
    char d[12];
    int n = 0;
    do { d[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = d[--n];
    return p;
}

static int write_kept(u32 slot) {
    char text[400];
    char* p = text;
    int any = 0;
    *p++ = '[';
    for (u32 k = 0; k < (u32)KEYS; ++k) {
        u32 w = denv_keys[slot * KEYS + k];
        any |= w != 0;
        if (k) *p++ = ',';
        p = put_int(p, w);
    }
    *p++ = ']';
    *p = 0;
    int answer = op1f_value_set(CARD, OP1F_KEEP_DRUM, slot, KEY, any ? text : "null");
    if (answer == OP1F_NOT_NOW) return 0;               // set at the next frame
    if (answer != 0) op1f_log(2, LOG_FILE, 1, "denv: drum %u's keys could not be kept with the sound (%d)", slot + 1u, answer);
    return 1;
}

static void log_key(const char* what, u32 slot, u32 key, u32 w) {
    op1f_log(3, LOG_FILE, 1, "denv: drum %u key %u %s: attack %u, release %u, from %s", slot + 1u, key + 1u, what,
             attack_of(w), release_of(w), w & KEY_UP ? "the let-go" : "the slice's end");
}

// The key the page shows: follow the drum sampler's fade on it.
//   another key (or slot) than at the last frame: the page shows what the key's fade mode stands for
//   the same key, its slice's points moved: a kit loaded; take the key's fade as it is, write nothing
//   the same key, another fade mode: the grey knob was clicked; show what the new mode stands for
//   the same key and mode, another amount, within TURN_MS of a turn of the grey knob (the drum sampler takes a
//   turn in its own time, after the input function has seen it): move the values the mode stands for by as much;
//   without a turn: the drum sampler's own change, taken as it is
static void follow(u32 slot, u32 key) {
    u32 rec = record(slot, key), at = slot * (u32)KEYS + key;
    u32 mode = rd32(rec + 0x10u) & 3u, amount = rd32(rec + 0x18u);
    u32 start = rd32(rec + 4u), end = rd32(rec + 8u);
    u32 t = st.turned;
    int turned = t && op1f_ms() - (t - 1u) < (u32)TURN_MS;
    u32 w = denv_keys[at];
    int show = 0;
    if (st.seen != at + 1u) show = 1;
    else if (st.start != start || st.end != end) show = 0;
    else if (st.mode != mode) show = 1;
    else if (st.amount != amount && turned) {
        int by = (int)(amount >> 16) - (int)(st.amount >> 16);
        if (!(w & SET)) {
            w = taken(mode, st.amount);
            log_key("taken from the drum sampler", slot, key, w);
        }
        u32 a = attack_of(w), r = release_of(w);
        if (mode != 1u) a = moved(a, by);
        if (mode == 1u || mode == 2u) r = moved(r, by);
        w = make(w & KEY_UP, a, r);
        denv_keys[at] = w;
        st.write |= 1u << slot;
        show = 1;
    }
    st.seen = at + 1u;
    st.mode = mode;
    st.start = start;
    st.end = end;
    if (show && (w & SET)) {
        u32 want = shown(w, mode) << 16;
        if (amount != want) wr32(rec + 0x18u, want);
        amount = want;
    }
    st.amount = amount;
}

extern "C" void denv_frame(const Op1fFrame* now) {
    for (u32 s = 0; s < (u32)SLOTS; ++s)
        if (st.reread & (1u << s))
            if (read_kept(s)) st.reread &= ~(1u << s);
    u32 t = st.toggle;
    if (t) {
        st.toggle = 0;
        u32 at = t - 1u, slot = at / (u32)KEYS, key = at % (u32)KEYS;
        u32 w = denv_keys[at];
        if (!(w & SET)) {
            u32 rec = record(slot, key);
            w = taken(rd32(rec + 0x10u) & 3u, rd32(rec + 0x18u));
        }
        w ^= KEY_UP;
        denv_keys[at] = w;
        st.write |= 1u << slot;
        st.reread &= ~(1u << slot);                     // the owner's choice wins over a read still waiting
        log_key("switched", slot, key, w);
        st.shown_at = 1u + op1f_ms();
    }
    for (u32 s = 0; s < (u32)SLOTS; ++s)
        if (st.write & (1u << s))
            if (write_kept(s)) st.write &= ~(1u << s);

    if (now->bytes < (unsigned)FRAME_LEVEL_4) return;
    st.ride_screen = now->mode == (unsigned)MODE_DRUM && now->screen != (unsigned)DRUM_SCREEN && drum_engine_page(now->page)
                     ? now->screen : 0u;
    u32 slot;
    if (!on_drum_page(now->mode, now->screen, &slot)) {
        st.seen = 0;
        st.turned = 0;
        st.pressed = 0;
        st.shown_at = 0;
        st.drawn = 0;
        return;
    }
    u32 key = rd32(DRUM_KEY);
    if (key >= (u32)KEYS) return;
    follow(slot, key);
    if (!now->canvas) return;
    u32 p = st.pressed, ms = op1f_ms();
    if (p && ms - (p - 1u) >= (u32)PRESS_STALE_MS) { st.pressed = 0; p = 0; }     // the let-go never came: forget it
    u32 sa = st.shown_at;
    if (sa && ms - (sa - 1u) >= (u32)SHOW_MS) { st.shown_at = 0; sa = 0; }
    u32 w = denv_keys[slot * (u32)KEYS + key];
    int up = (w & SET) && (w & KEY_UP);
    if (!now->shift || (!p && !sa && !up)) {
        // Hidden. A page may hold its picture from frame to frame (a drum engine's page standing in does): the place
        // the sign stood is cleared once, at the first frame it hides.
        if (st.drawn && now->shift) {
            op1f_paint_box(now->canvas, ICON_X, ICON_Y, DENV_ICON_W, DENV_ICON_H, ICON_UNDER);
            op1f_paint_box(now->canvas, ICON_X, BAR_Y, DENV_ICON_W, BAR_H, ICON_UNDER);
        }
        st.drawn = 0;
        return;
    }
    st.drawn = 1;
    // A page may hold its picture from frame to frame (a drum engine's page standing in does): clear the sign's
    // place to the line's black first, so that the other sign, painted there before, does not show through.
    op1f_paint_box(now->canvas, ICON_X, ICON_Y, DENV_ICON_W, DENV_ICON_H, ICON_UNDER);
    op1f_paint_mask(now->canvas, ICON_X, ICON_Y, DENV_ICON_W, DENV_ICON_H, up ? DENV_ICON_UP : DENV_ICON_END,
                    DENV_ICON_W, up ? ICON_UP : ICON_END);
    // The long press's bar: black when the knob is not held, so a held page loses the last one.
    op1f_paint_box(now->canvas, ICON_X, BAR_Y, DENV_ICON_W, BAR_H, ICON_UNDER);
    if (!p) return;
    u32 held = ms - (p - 1u);
    if (held < (u32)LONG_MS) {
        op1f_paint_box(now->canvas, ICON_X, BAR_Y, DENV_ICON_W, BAR_H, ICON_END);
        u32 fill = held * 41u >> 10;                    // held * 20 / 500, without a divide (the pack has none)
        if (fill) op1f_paint_box(now->canvas, ICON_X, BAR_Y, (int)fill, BAR_H, ICON_UP);
    } else if (((held - (u32)LONG_MS) >> BLINK_SHIFT & 1u) == 0) {
        op1f_paint_box(now->canvas, ICON_X, BAR_Y, DENV_ICON_W, BAR_H, ICON_UP);   // full: blinks, let go
    }
}
