# PKG-CAUD — Music, Instruments, Samples and Sound Effects

| Field | Value |
|---|---|
| Evidence | **E4** US ROM (pinned SHA-1) + **source-derived** (`chronotrigger` @ `f4e5f42`); no S4 runtime claims |
| Converter source | `native/ct/tools/convert/sound.py` |
| Native layout | `native/ct/src/data/sound_tables.h` |

## 1. Songs and events

83 songs (US; the US version has two more than the JP version).
Each song is a length-prefixed block whose header names 16 tracks
(base address, no-track sentinel, then 16 track words). Track data
decodes into `SoundEvent` records of 47 kinds (NOTE, TIE, REST,
END, VOLUME, PAN, SLIDE, VIBRATO, TREMOLO, NOISE, ECHO, OCTAVE,
TRANSPOSE, DETUNE, INSTRUMENT, envelope controls, LOOP,
TEMPO, JUMP, MARK, PERCUSSION, …).

Note encoding: a note byte is semitone × 14 + length index;
bytes `0xA8`–`0xB5` are ties, `0xB6`–`0xC3` rests, `0xC4`–`0xFD`
commands (each with a fixed operand shape: ticks, value, rate,
loop depth, song address, effect track). `END`/`JUMP`/
`EFFECT_TRACK` terminate a track.

ROM-observed: 83 distinct song places, all valid; the
`SoundSongRequestTable` (8 entries, 2 distinct handlers) is
ROM-verified in `R3-DISPATCH-TABLES.md` §8.

## 2. Sound effects

Two effect sets (`0xC74309` US, `0xC74277` JP), each 256 effects ×
2 tracks, indexed by a header of u16 words. An effect's track
address is valid only when its high byte is non-zero; pairs are
emitted with an "endless" flag when either track loops forever.

## 3. Instruments and samples

62 samples plus 9 fixed instruments plus one pulse wave. Sample
data uses a delta-predictive packing: 9-byte blocks decode to 16
15-bit values, predicted from the previous two values with three
interpolation modes (head byte: shift, mode). Loops are
state-dependent — a loop comes out differently on each pass until
the predictor state repeats — so the converter writes out all
passes until the state cycle closes (bounded at 1,000 passes).

Instrument records: sample offset, length, loop start, tuning,
envelope (attack/decay/sustain fields). Envelopes without the
`0x80` bit are rejected by the converter. Note pitches, vibrato
ranges, and echo filters are tables inside the driver program
block (`0xC724C3`, length-prefixed, 7,151 bytes).

## 4. Coverage and carry-forwards

| Area | State |
|---|---|
| Song/event decoding, effect sets, instruments | **recovered** (structure; US counts ROM-checked) |
| Sample decode (predictor, loop-state) | **recovered** — algorithm stated; not independently re-implemented in a harness |
| Tempo compensation (`made_up_tempo`) | **recovered** — driver step-rate correction, wraps above 255 |
| JP differences | **blocked** — no JP ROM (song count and several addresses differ) |
| Sound driver equivalence | **blocked** — VER-003 |
