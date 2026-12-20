# Switch 2 GBA audio and Emerald Repel notes

## Symptom and isolation

Emerald had persistent crackling on the Switch 2. Both an mGBA-source capture
and a capture of game samples queued to SDL contained the symptom. Public GBA
sound-demo core captures matched a pinned desktop mGBA reference; this did not
prove every gameplay path was correct. A later comparison replayed the same
core state and recorded inputs on desktop, but lacked the Switch battery save;
the different PCM alone therefore did not establish the cause.

Hardware tests found that a build with FullDex gameplay/navigation hooks
disabled sounded clean, including with the GBA widescreen ROM patch and
renderer restored. Features were reintroduced incrementally. The user reported
the glitch when FullDex navigation's Repel-check branch was enabled, and clean
audio with the new direct-check branch (`FULL FIX`). This is an observed
correlation for the tested Emerald setup, not a hardware test of every game or
every FullDex feature.

## Repel polling change

Previously `NavTick` called `items.RepelSteps()` every four frames when the
Repel prompt and navigation were enabled. That calls the game's `VarGet`
through `pk_game_call`, which executes emulated instructions between frames.
The helper restores CPU registers and some emulator state, but the call may
advance other emulation state; the exact mechanism of the audio corruption has
not been proven.

`gba/frontend/repel_counter.h` now implements a non-invasive lookup for the
exact US/European retail Emerald ROM (original CRC32 `1f1c08fb`). It reads
`gSaveBlock1Ptr` at `0x03005d8c` using mGBA's raw memory view, validates the
pointer is aligned and the variable lies in EWRAM, and reads the 16-bit
`VAR_REPEL_STEP_COUNT` (`0x4021`) at `SaveBlock1 + 0x13de`. The CRC is taken
from the locally supplied ROM before the widescreen patch; the ROM on disk is
not changed. Unknown ROMs and invalid pointers return `-1`, so automatic
polling is skipped instead of guessing a layout or executing the old call.
`gba/tests/repel_counter_test.cpp` covers ROM gating, the computed address and
invalid pointers. Other Pokémon games and hacks need separately verified layouts.

The fix targets **periodic polling**. The prompt's field-free check, using a
Repel, and other FullDex actions can still call game functions. Their timing
and audio effects have not been ruled out. The user reported the full-featured
Emerald build sounded good, but the exact Repel-expiry/use sequence was not
separately confirmed.

## Switch 2 audio path

The current Switch 2 diagnostic/full-featured builds use SDL queued stereo
16-bit output, normally at 48 kHz, rather than the earlier direct audren
baseline. mGBA's `postAudioFrame` callback writes native samples into a
separate bounded buffer; FullDex's mGBA sinc resampler and queue-feedback
adjustment feed SDL. The native rate is determined by the core and can change;
the tested Emerald session changed from 32,768 to 65,536 Hz.

The callback experiment showed its samples and the core audio-buffer capture
were byte-identical in the tested Switch run with zero callback-buffer drops;
changing to callback playback did not by itself remove the Emerald glitch.
The direct Repel lookup, not callback playback alone, is the change associated
with the user-reported improvement.

The temporary rolling PCM captures, starting core state, input recordings and
periodic diagnostic logs were removed after testing. Existing diagnostic files
are not automatically deleted. Queue counters and sample captures from the
earlier tests do not by themselves prove final hardware output was artifact-free.

## Build and test scope

The full-featured build restores gameplay hooks, cheats, achievements,
automatic state handling, and the widescreen-patched mGBA renderer. It keeps
SDL callback audio and the direct Emerald polling fix. The temporary
non-Pokémon GBA discovery bypass was removed after testing; the existing
Pokémon-oriented library filter is active again. Distribution packages contain
no ROMs or saves; the user supplies those locally.

## GBA library covers

Earlier Switch 2 packages embedded five fallback cover images for recognized Emerald,
FireRed, LeafGreen, Ruby and Sapphire families. Current builds do not embed these
GBA images. The local `gba/art/` files are retained but excluded from the build;
previously built NROs and packages are unchanged.

For other accepted Pokémon GBA games or hacks, or to override a built-in picture, the user may place a
JPEG or PNG beside the ROM with the same base filename, or use
`/switch/pokemon-ds-wide/icons/<game-code>.jpg` or `.png`. Code-named icons
take priority. Existing launcher picture imports remain available. No covers
are automatically downloaded for unrecognized games.
