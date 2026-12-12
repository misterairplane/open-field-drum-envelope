# drum envelope

Gives each key of a drum sampler kit its own attack and its own release, and lets a key's release start the moment you let go.

![drum envelope](thumbs/drum-envelope.png)

## Set a key's fade

Play a key to pick it, then hold `shift`. The top line shows the key's fade, as stock does.

- press `grey`: step through ATTACK, RELEASE and ATT+REL
- turn `grey`: set the value shown

| Shown | Turning changes |
|---|---|
| ATTACK | the key's attack only |
| RELEASE | the key's release only |
| ATT+REL | both by the same amount |

> Unlike stock, ATTACK and RELEASE keep two separate lengths: switching modes no longer moves one into the other.

## Release on key up

hold `shift`, hold `grey`

While a key's release starts on key up, its white sign stays in the top line with `shift` held. A key at stock shows no sign until you press `grey`. Hold the knob down for half a second: a small bar fills under the sign, then blinks. Let go then to switch.

- dim sign, a line falling into a bar: stock. The release ends where the slice ends.
- white sign, an arrow up: the release starts when the key comes up, in every play mode.

## What it keeps

- A key plays exactly as stock until you turn its fade or long press on it.
- The values belong to the drum sound, one set per key, and come back after a restart.
- Without the pack the sound still loads and plays, with the single fade the page last showed.
