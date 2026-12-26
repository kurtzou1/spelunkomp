# Ketsui: the state header

`games/ket/src/ketsui_state.h` is a read-only, per-frame view of Ketsui's 128 KB work RAM (CPU
`0x800000..0x81FFFF`, big-endian) for readouts, tools and future visualization work. It adds no game behaviour and
is not called by the game program. The header depends only on `<cstddef>` and `<cstdint>`, every function is
`inline` and pure, and every field on a definite read path is an address that was found and independently verified.
It can be included next to `ket.h`; its address constants live in `spelunk::ket::addr` so they do not collide with
the names `ket.h` defines directly in `spelunk::ket`.

`games/ket/tests/ketsui_state_test.cpp` builds a made-up 128 KB RAM and checks every read path. No game data is
used; it is built by hand (the command is at the top of the file).

## What it reads

### Per-player state (`PlayerState`, `ReadPlayer`, `ReadFrame`)

| Field | P1 | P2 | Size | Meaning |
| --- | --- | --- | --- | --- |
| Score record | `0x81A63C` | `0x81A656` | stride `0x1A` | `+0x00` active word, `+0x02` score long, `+0x06` HUD copy long, `+0x0A` word |
| Ship type | `0x81242E` | `0x812430` | word | `0` Type-A, `2` Type-B, `0xFFFF` not playing; mirror at `0x80FEEC` / `0x80FF5C` |
| Reserve ships | `0x812472` | `0x812474` | word | new game `2`, none `0xFFFF`; the ship in play is extra |
| Bombs | `0x80FEC6` | `0x80FF36` | word | new game `3`; not refilled when a ship is lost |
| Rate Count / Stage Total | `0x811510` / `0x811512` | `0x811518` / `0x81151A` | word | HUD second line (cap 999) / big number (cap 9999) |
| Pick-ups by face value | `0x817186` | `0x817190` | 5 words | values 1..5; not split into Shot and Lock |
| Ships lost / Bombs fired | `0x81139E` / `0x8113A6` | `0x8113A0` / `0x8113A8` | word | first-loop counters; bomb-fired flag at `0x8113AA` / `0x8113AC` |
| Shared values | — | — | — | bullet count `0x81A61E`, rounds `0x81A626`, loop `0x812446`, Special flag `0x81244E` |

Chip Rate (`0x81BB96`, shared, no per-player copy) holds `0, 4, 8, 0xC` or `0x10`; `rate = code / 4 + 1`
(1..5). The 3D countdown (`0x81BB90`, shared) is drawn to the right of the 3C icon: hidden at 0, red at <= 15,
green at >= 16. A frame-end RAM dump can be one lower than the number drawn when the countdown decrements in that
frame.

### Game state and the round check

`GameState` reads stage (`0x812440`, 0-based), loop (`0x812446`), Special flag (`0x81244E`), boss word
(`0x8124A6`), bullet count/rounds, Chip Rate code/timer.

`EvaluateRound` mirrors the stage-end routine at `0x1056FA`:

1. loop >= 1, or word `0x81243E == 3`, or score record `+0x0A != 0` -> the check fails.
2. Ships lost = 0, bombs fired = 0 and score >= 120,000,000 -> Special Round (`0x81244E` becomes 1).
3. Ships lost >= 7, or bombs fired > table[Ships lost] (table `0x10579C` = `{6,5,4,3,2,1,0}`) -> fails.
4. Otherwise -> 2nd Round (`kLoop` is incremented and the stage set to 0).

Equivalently, 2nd Round means Ships lost + Bombs fired <= 6. `EvaluateRound` only reports what the routine would
decide; it does not write `0x81244E`.

### Clear Bonus

The stage-end routines (`0x0FDED0` P1 / `0x0FDF62` P2) compute

```
chip_total * (500 * (ships + 1) + 50 * bombs)
```

with the reserve-ship word (`ships + 1` includes the ship in play) and the bombs word, and store it at
`0x81D5BE` / `0x81D5C2`; it is drained into the score at 10,000 a frame (`0x106566`). `ComputeClearBonus` computes the
formula from RAM; `ReadClearBonusPending` returns the stored long. The game doubles the result when loop != 0 and
Special flag != 0, from the disassembly only (not yet seen in a run). The game computes a value for both records even
when the player is not playing (`ship_type == 0xFFFF`), so no ship-type guard is applied.

### Boss HP, parts and the HUD bar registry

The boss pool is 48 slots of `0x50` bytes from `0x812A64`; slot `n` is occupied while its first word is
`0x8000 | n`. HP longs are 32-bit big-endian inside the slot:

- `+0x16`: main HP (and the 1-2A / 2-2A part 0).
- `+0x1A`: second bar (1-5B / 2-5B / 2-6) or an independent part HP.
- `+0x24`: 1-2A / 2-2A total HP = `+0x16` + `+0x1A` (139776 + 69888 = 209664).
- `+0x1E`, `+0x22`, `+0x26`, `+0x2A`, `+0x2E`, `+0x32`, `+0x36`: further part HP longs on bosses that have them.

The HUD bar registry at `0x81D16A` holds 8 entries of `0x18` bytes: active word at `+0`, pointer to the HP long at
`+8`, and width at `+0x0E` = `floor(initial HP / 0xD0)` (208). `ReadBossHp` uses the stage, loop and Special-flag
gates, the slot flag, the HUD pointer and width, and a plausibility check on the value; it scans all slots because
the allocator does not keep a boss in the same slot between runs. `present` is false when a slot is occupied but
the checks do not all agree; `hp` is always the raw RAM value.

`kBossSpec` has all 21 entries: the 12 first-loop / Special Round bosses (1-1A .. 1-5B, 2-5B, 2-6) and the 9 second-loop
bosses (2-1A .. 2-5A). The second-loop bosses reuse the first-loop init routines and HP tables; only the slot and loop
gate differ. 1-5B is the normal stage-5 boss in either loop (482560, Special flag off); 2-5B (399360) and 2-6
(537472, on `+0x1A` after the first bar is exhausted) require Special flag != 0 (`0x12560E`).

`kBossParts` lists each boss's independent part HP slots and initial values from its `CFADA` init table:
1-1A 2 parts, 1-1B 6, 1-2A 2, 1-2B 5, 1-3A 4, 1-3B 8, 1-4A/1-4B 0, 1-5A 4, 1-5B 1 (the second bar); second-loop bosses
inherit the matching first-loop table. A part is exhausted when its signed value is < 0 (dead values vary: -1,
`0xFFFFFFFF`, -59, ...). `ReadBossPartHp` is a convenience accessor for one entry.

### Structures kept as constants

- Shots: P1 `0x8101C2`, P2 `0x810A4A`, 42 slots of `0x34`; power at `+0x18` (signed word).
- Damage scale word `0x81243A`: 0 -> shot power x 3/4, non-zero -> full power.
- Boss damage accumulators: the hit records' `+0x18` words are the per-tick damage counters. They start at
  `0x7FFF` and are reduced by shot power as shots hit; `0x7FFF - value` is the actual damage that hit box took in
  that tick, which the boss tick subtracts from the HP long and then resets the word to `0x7FFF`.
  - **1-5A main HP**: `d2 = max(0x7FFF - word[0x814A34], 0x7FFF - word[0x814A5E])` (`0x13CCCA..0x13CCE4`); the
    only HP writer is `0x13CCEE sub.l d2,0x16(a5)`. A hit run took the main HP at `0x812C0A` from 242944 to 64140
    and `old HP - new HP = d2` held 371/371 times. The default `to_boss` run does not damage 1-5A because the
    player's shots do not reach the g0 hit box there (geometry, shown by a player-Y poke), not invulnerability.
  - **1-2A parts**: the same `0x814A34` / `0x814A5E` carry the two parts; S = `(0x7FFF - word[0x814A34]) +
    (0x7FFF - word[0x814A5E])` is the per-tick damage (total HP `0x812A88` drops `2*S` while each part drops `S`).
    552 is `2 x 276` from these accumulators, not a stored single word.
  - **1-5B / 2-5B / 2-6**: the six phase blocks (`0x12777C..0x127E96`) use the same scheme with the shared
    accumulators `0x814A34`, `0x814A5E`, `0x814B30`, `0x814B5A`, `0x814B84`, `0x814BAE`, `0x814BD8`, `0x814C02`
    and one single-record accumulator per phase: `0x814A88` (phase 2), `0x814AB2` (phase 3), `0x814ADC` (phase 4),
    `0x814B06` (phase 5). The HP writers are `0x1278CA / 0x127AD6 / 0x127C2A` (`+0x16`) and `0x127D20 / 0x127DBE /
    0x127E5C` (`+0x1A`); each block resets its accumulators to `0x7FFF` after settling.
- Lock records: P1 `0x81151E`, P2 `0x81159E`, 4 slots of `0x20`; first word bit 15 set = active. This is the lock
  table, not the Air-Lock counter.

## What is deliberately not here

- **Chip Radar ("default 448")**: no persistent radar word was found. `0x80B362` / `0x80B266` are task-table
  data. The distance -> rate rule was traced at runtime (`0x0FD1C2` / `0x0FD4D8`): smaller distance -> larger rate,
  thresholds 96/136/176/216/256 px; >= 256 px drops no chip. There is no stored value to read.
- **Shot Chips vs Lock Chips (1x-5x each)**: negative. Only one 5-word by-value counter exists per player and both
  pick-up sources add to it. The source is only a transient bit 8 (`0x0100`) on the chip object's first word
  (pool `0x816AA4`), used by the attraction check; the dispatch mask `0x7C` ignores it.
- **Air-Lock counters 5A / 5B**: open. No RAM counter was found; only the lock records exist. Under the engine
  timing, lock shots cannot hit an HP < 0 enemy.
- **"DMG Effect" (default 0, max 552)**: negative. No single word exists. 552 is the one-tick drop of the 1-2A
  total HP long `0x812A88` (`2 x 276`; the two part HP longs at `0x812A7A` / `0x812A7E` each lose 276). 276 itself
  is not a raw word/long anywhere; it is stored only inverted in the `0x7FFF`-based accumulators above.
- **Open semantics, not put on a definite read path**: the exact dynamic branch that switches to 2-6 after 2-5B's
  first bar is static-supported and observed, not traced; 2P round end-to-end (2P dumps had `0x81243E == 3`, which
  fails the guard); 2P Clear Bonus crediting (its pending value was observed, the actual credit was not run); the
  meaning of the score record word at `+0x0A` is a hypothesis (Special Round requires 0).

## How it was verified

- Deterministic headless runs with the game's own interpreter, RAM diffs across frames, and values compared with
  the picture in same-frame RAM dumps (HUD score, ships, bombs, chips, rate, 3D countdown, result screen and boss
  bars).
- Writer watches and register traces on the routines that read/write each field; disassembly and cross-references
  for bounds, guards and the round check; active pokes to perturb counters and confirm the value changes the HUD
  or the stage-end task.
- Independent re-checks of each finding and a second pass on the open items; the second-loop bosses were confirmed
  in a real second-loop run plus `kLoop=1` / `0x81244E=1` control runs.
- `games/ket/tests/ketsui_state_test.cpp` adds synthetic fixed-value checks of every read path, including the round-check
  matrix, Clear Bonus arithmetic, the Special flag and loop gates, slot scanning, part exhaustion and HUD width
  matching.
