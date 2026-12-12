# drum envelope

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3). It gives **each key of a drum sampler kit its own attack and its own release**, and its own choice of **when the release begins**.

Stock, each key has one fade amount and a mode that says what the amount is used for: ATTACK, RELEASE or ATT+REL. So a key can have an attack or a release, or both of the same length, but never two lengths of its own. Switching from ATTACK to RELEASE moves the attack's amount over to the release.

## Use

1. Put `drum-envelope.pack` in `packs/` on the unit, next to `base.pack`, and restart.
2. On a drum sound that uses the **drum sampler**, play a key to pick it and **hold shift**. This also works on a drum sound that rides a pack's drum engine of a page only, when that engine's page passes the grey knob on to the drum sampler. A drum engine that plays its own sounds replaces the drum sampler's fades, so on its page the pack shows nothing and leaves shift with grey to the engine. The top line shows the key's fade, as stock does: `ATTACK n`, `RELEASE n` or `ATT+REL n`.
3. **Click the grey knob** to go from one to the next, as stock does. **Turn the grey knob** to set:

| Shown | Turning changes |
|---|---|
| `ATTACK n` | the key's attack only |
| `RELEASE n` | the key's release only |
| `ATT+REL n` | both, by the same amount; n is the larger of the two. Each stops at 0 and at the top |

4. **Long press the grey knob** (shift held, half a second or more) to switch when the key's release begins. A small sign between L R and the fade shows it. With shift held, the white sign stays up for as long as the key releases at the let-go. A key at stock shows no sign until the grey knob goes down (and about a second after switching back):
   - **dim, a line falling into a bar**: at the slice's end, as stock does it. The release is a fade that ends where the slice ends, and after the let-go only in the play modes where stock does that.
   - **white, an arrow up**: at the let-go. The release begins when the key is let go, in every play mode, with no fade before the slice's end.

   While the knob is held down, a small bar under the sign fills over the half second. Once it is full it blinks fast: let go then to switch.

A key stays the drum sampler's own until you turn its fade or long press on it. Until then it plays exactly as it does without the pack. The first turn takes over the key's fade as stock had it and goes on from there. ATTACK 0 means no attack at all; stock gives a very short one there.

The values belong to the sound:

- They are kept in the drum sound's file under the key `denv`, one entry for each of the kit's 24 keys.
- Loading a sound that has no `denv` gives every key back to the drum sampler.
- They survive a restart.
- The drum sampler's own fields are left as stock wants them. The key's mode and amount are set to what the page last showed. So without the pack, or on stock firmware, the sound loads and plays as the drum sampler plays it, with that one fade.

A short click of the grey knob still goes to the drum sampler, which steps the mode. A long press is taken by the pack only on the drum sampler's page with shift held. Stock steps the mode on a long press too, so the pack takes nothing stock would miss.

## How it works

`denv/profile.json` names six places in the firmware, all in the drum sampler's voice code. The loader puts a jump at each, to the routines in `denv/denv.s`:

- **`denv_enter`**, at the top of a voice's render (once a block): finds which key of which drum slot the voice plays. For a key of ours, it sets the render's working copy of the key's record to fade mode "both", with the key's release as the amount.
- **`denv_attack`**, where the render works out the attack, and **`denv_first`**, where it works it out again in the voice's first block: use the key's own attack.
- **`denv_start`**, in the voice's start: starts the envelope at full level when the key's attack is too small to hear, as stock does for its one amount.
- **`denv_tail`**: leaves out the fade before the slice's end, for a key that releases at the let-go.
- **`denv_gate`**: lets the release after the let-go happen in every play mode, for those keys.

Each routine does what the place did, then goes on behind it. They take a few cycles, with no call and no stack. A key without a word of ours goes through every place as stock.

`denv/denv.cpp` is a level 7 card:

- It knows the drum sampler's page by its screen (21), or as the page of a pack with a drum engine of a page only (an ask of kind `OP1F_ASK_DRUM_ENGINE` whose head's flags lack base 63's `OP1F_DRUM_ENGINE_VOICES`), on a slot that plays the drum sampler. Such a page stands in for the drum sampler's page on the base's own screen for pack pages.
- It follows the stock page. It reads the key's mode and amount from the key's record each frame. After a grey turn it moves the attack, the release or both by the amount stock moved. It then writes back what the page should show for the mode.
- It times the grey knob's press for the long press.
- It draws the sign while shift is held: always for a key that releases at the let-go; for a stock key only while the grey knob is down, and about a second after a switch.
- It keeps each slot's 24 words with the drum sound (`keeps`, key `denv`).

The signs are our own drawings (`tools/gen_icon.py` writes `denv/denv_icons.h`); no picture of the unit's is used.

No byte of the firmware is in this repository. `tools/publish_check.py` from open-field passes on every file here, including the full check against the stock image.

## Build

```bash
python3 -I build.py --open-field ../open-field --out <a new folder>
```

`build.py` takes open-field's tree at the commit `open-field.json` names (by `git archive` from your checkout), links in the Blackfin toolchain from open-xy (`--open-xy`, else `open-xy` in the checkout, else `~/open-xy`), makes the table from `denv/profile.json` and the card from `denv/recipe.json`, builds with open-field's `tools/pack_build.py build3`, and holds the result to `built.json` and `drum-envelope.pack`. The pack on the unit is installed as `user/pk/drum envelope.pack`; a build here gives the same bytes (SHA-256 `b0cc2780…6d3d0d`).

- Add `--remake` after changing the recipe or the profile.
- Add `--update` to keep a new build.
- After changing a sign, run `python3 -I tools/gen_icon.py` first.

## Tested

**In the open-field emulator (OS 1.7.3 image, base and about 85 other packs installed):**

- **Loader:** it applies the six changes, with "6 in DDR code" written and read back.
- **Screen:**
  - attack and release stay apart: ATTACK 12, then RELEASE 4, then ATT+REL 15 (the larger);
  - a short click steps the mode as stock does;
  - a long press switches the sign to white, and the mode does not step;
  - the page's numbers move like stock's for the same turns.
- **Sound** (the drum's spring reverb and LFO switched off, so only the voice is measured):
  - **Attack only** (ATTACK 96): the same samples, in 10 ms steps, as stock with ATTACK 96.
  - **Attack and release at the slice's end** (ATTACK 54, RELEASE 28): the attack is the same as stock's ATTACK 54. The end of the slice fades as with stock's RELEASE 28.
  - **Release at the slice's end** (RELEASE 2): the same as stock with RELEASE 2.
  - **Release at the let-go** (RELEASE 2, key held 100 ms): the sound falls from −16 to −44 dB within 10 ms of the let-go, and the voice stops. Stock plays the whole slice.
- **Restart:** after a restart the key's values and timing come back (the base's cache holds the `denv` array for the slot). The page shows RELEASE 28, ATT+REL 54, ATTACK 54 and the white sign.
- **Untouched keys:** with the pack in but a key not set, the key plays exactly as stock.

**On a copy of an OP-1 Field's own disk** (base 0.39, about 60 packs, drum 3 riding drumchop), in the emulator:
- The first build did nothing here: drumchop's page stands in for the drum sampler's page on screen 77, and the card only looked for screen 21. Fixed as described above.
- With the fix:
  - the sign shows;
  - RELEASE and ATT+REL keep their own values;
  - a long press switches the timing without stepping the mode;
  - with a release from the let-go, the key falls from −26 to −51 dB within 20 ms of the let-go, while stock plays on;
  - the long press's bar is about 40% full at 200 ms and 80% at 400 ms, then blinks in 64 ms steps. It is gone after the let-go, and the sign has switched.

**Known:** with drumchop, its SNAPPED message (shift + orange knob) shows in the top line, and the sign is drawn over it.

**Not tested:**

- On an OP-1 Field.
- Loading another kit into the slot, or saving a drum preset with the values and loading it elsewhere.
- Notes from the sequencer or MIDI (the hooks work per voice, so they should apply the same way).
- Reversed slices, the loop play mode, or several keys sounding at once.
- How long a real knob press must be on hardware: the pack counts half a second from when the knob goes down.
