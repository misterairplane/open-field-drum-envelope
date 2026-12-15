# drum envelope

Gives each key of a drum sampler kit its own attack and its own release.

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

## What it keeps

- A key plays exactly as stock until you turn its fade.
- The values belong to the drum sound, one set per key, and come back after a restart.
- Without the pack the sound still loads and plays, with the single fade the page last showed.
- A fade set on every key by another pack, such as drum chop's shift + grey hold, reaches every key: each takes the shown key's attack and release.
