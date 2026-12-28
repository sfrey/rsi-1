<img src="web/icons/icon.svg" width="112" alt="">

# RSI-1: a song machine that improves itself

RSI-1 is a synth for the M-VAVE FM-1 and for the browser. Switch it on and a song starts as one bare beep. While it plays, it rewrites its notes, its three sounds, and the editors that do the rewriting. Every four bars the best version so far takes over. After 12 to 19 versions, depending on the tempo, the song is finished and the next one starts, from a beep again but with the editors the last song bred.

**[Play it in your browser](https://sfrey.github.io/rsi-1/)**, or **[download the FM-1 firmware](https://github.com/sfrey/rsi-1/raw/main/download/rsi-fm1.fwsc)**. Version 0.11 beta. [What changed](CHANGELOG.md)

| The FM-1's loading screen | A song at work on the FM-1 | The page on a phone |
| --- | --- | --- |
| <img src="docs/fm1-start.png" width="240" alt="The icon, wavy growth rings on deep green, above the words RSI-1, a synth that improves itself, 0.11 beta."> | <img src="docs/fm1-song.png" width="240" alt="A disc of rings, one for each version of the song, its score and the copy's beside it, and the editor's latest gain below."> | <img src="docs/studio.png" width="240" alt="The studio page: the same disc, the song's name, and buttons to play, make a new song and keep going."> |

## Install it

**On a phone or computer:** open [the page](https://sfrey.github.io/rsi-1/) and choose Install or Add to Home Screen in the browser's menu. It then works offline.

**On an FM-1:** you need Chrome or Edge on a computer and a USB data cable, no Python.

1. Back up your factory flash, for example with [M-Flasher](https://github.com/jvitkauskas/m-flasher). Installing replaces the firmware that is on it.
2. Download [rsi-fm1.fwsc](https://github.com/sfrey/rsi-1/raw/main/download/rsi-fm1.fwsc).
3. Connect the FM-1, open [fm-static](https://seajaysec.github.io/fm-static/), choose the file and follow its steps. Don't unplug the FM-1 while it writes.

> **Beta.** Tested on an FM-1 with the original flash chip (P25Q80), not yet on one with the newer chip (UC25HQ80). It also boots, plays, draws and saves in [fm1-emu](https://github.com/joakimeriksson/fm1-emu) with either chip. The FM-1 has one flash bank; if an install is cut off, hold **OCT-** at power-on for the USB rescue (on one FM-1 that screen did not appear with 6 Snowflake 7, on this same platform, so have a computer at hand). Installing custom firmware is at your own risk.

## How it improves itself

- A **song** is notes (chords, melody, bass, chord rhythm, drums) and three four-operator FM sounds.
- A **judge** scores the notes by eight rules and each sound by how close its spectrum is to a target, such as a clarinet recipe. There are 41 targets: 16 leads, 16 for chords and 9 basses, and each style picks from its own. The judge's wishes come from the song's seed.
- An **editor** is ten numbers: how big a change is, how many at once, how often to jump, which parts to work on, and how much the editor changes itself.
- A **race**: the reigning editor and two altered copies get the same number of tries on the same work. The one that gains most reigns next, and its work is kept. Each version takes five races: notes, lead, chords, bass, then once more for whichever sound scores lowest.
- **Across songs**, the editor behind each song's biggest gain opens the next.

The **copy** has the same start, judge and number of tries, but its editor never changes.

## What the tests show

Mean score out of 1000 over 12 chains of songs (`tests/run_tests.sh`):

| | after 1 rewrite | after 2 | after 12 |
| --- | --- | --- | --- |
| Song 1 | 434 | 612 | 802 |
| Song 2 | 625 | 683 | 821 |
| Song 3 | 603 | 664 | 815 |
| The copy, song 1 | 362 | 415 | 718 |
| Same races, editors not allowed to change | 311 | 364 | 619 |

- The lead is widest early, about 197 after two rewrites. Given enough tries the copy catches up a good deal: the gap at the end is 84.
- It levels off. Before the 0.2 sound changes, a fixed editor tuned by hand reached 813 to 839.
- The third level (the editor's own rate of change is inherited) then made no measurable difference to the second.
- With the judge open to editing, it reported 999 while an honest judge gave the same song 317, down from 766.
- The judge knows nothing about loud, shrill or lifeless. A person said the leads were, so the player keeps them lower, softer and quieter, with overtones in tune and a late vibrato. It also levels each sound by ear where the part uses it, and lets parts ease in and out, so that a change of instrument doesn't jump.

## Length, and songs that keep going

A song lasts at least two and a half minutes: 2:30 to 2:40 at most tempos, up to 3:21 in the slowest styles.

Told to **keep going** (ARP on the FM-1, a button on the page), a song carries on until you end it, in the same key, tempo and beat. By then the judge has little left to teach, so every four versions it asks for something new: another instrument for the lead, the chords or the bass in turn, another chord to visit, another place for the climax. The score drops and climbs again. The copy catches up here: over 30 songs it was 38 points of 1000 behind at the end of the song and level about twelve versions later.

You can still ask in the last seconds, when the next song is already written; it is put aside. The disc and PRESETS keep the newest 13 versions.

## Styles

A style is a tempo range, a rhythm the judge wants, the instruments it may ask for, and a manner of playing. The first two and a half are what the races work towards. The manner is set in advance and never changes: how loud each part is, how much room, and for shoegaze a wall of guitars.

**Shoegaze** plays the root and fifth of each chord low, through one fuzz, so that they growl against each other, with the third clean above them. The result goes through a short delay whose length swings with the beat, which bends the pitch gently. Chords ring into each other. The tune glides into its notes and sits well below the wall. What the composer learns is the tune, the chords, the strumming and the raw sounds, not the fuzz.

**The big drums** play in Shoegaze, Dream pop, Synthwave and Trip hop. The composer writes one bar. The player adds accents, soft strokes and an extra kick here and there, a turn after two bars, a different fill after four, then a crash. Pop and Drift keep the small dry kit and repeat the bar as written.

**Six styles have a kit of their own.** The composer's bar is played with that style's accents, and the loop ends in one of three ways or just goes round.

| | |
|---|---|
| House | a hard round kick, a clap, an open hat between the kicks, a quiet shaker |
| Dub | a kick that is nearly a bass, a stick on the snare's rim and drums that go off into the echo |
| Electro | a drum machine: a long low kick, snare and clap together, no unevenness |
| Boogie | a short tight kick, a snare with a clap on it, soft 16ths on the hat, soft strokes on the snare |
| Motorik | a live kit, the hat shut and steady; snare strokes off the beat stay soft |
| Bossa | below |

**Dream pop, Synthwave, Motorik** and **Trip hop** use the same delay more gently and without fuzz.

**Bossa** is played by hand: a soft, deep kick that leans on the second and fourth beat, a stick across the snare's rim for the clave, a shaker in 16ths, closed hats, and now and then a hand drum before the loop comes round. The composer writes the kick, the rim and the hats; the shaker and the hand drum are the player's.

## The FM-1's controls

| | |
| --- | --- |
| PLAY | stop, carry on |
| OCT+ held (half a second) | a new song, now |
| SELECT | the style of the next song: any, House, Dub, Electro, Pop, Drift, Boogie, Shoegaze, Dream pop, Motorik, Synthwave, Trip hop, Bossa |
| PRESETS | hear an earlier version |
| SEQ | hear the copy |
| ALGORITHM | depth: 1 only the song changes, 2 its editors too, 3 the editors' rate of change too |
| FX | open the judge to editing, or lock it |
| ARP | this song keeps going past its end. Again: it ends after the round that plays, or at its usual end |
| ENV | the keys play the lead, chord or bass sound |
| KNOB 1 to 4 | echo, lead, chords, drums |
| REC | keep the version you hear in the songbook, in the first of 8 slots that is empty. It is saved when the music stops |
| EDIT | the songbook, then the song code, then back to the song |
| HOME | back to the song. Pressed again after a kept song: back to the live one |
| SAVE | keep the editors for the next power-on. SEL + SAVE forgets them |
| OCT- OCT+ tapped | an octave down or up |
| keys, MIDI in | play along. MIDI start, stop and all notes off work too |
| SEL tapped | the three sounds this song is learning. Tapped again: the processor load, its peak, the chord voices allowed, late blocks |

In the **songbook**, SELECT chooses a slot, PLAY plays it round and round while the composer waits, and KNOB 4 turned four clicks to the right empties it. A full songbook overwrites nothing.

On the **song code** page, KNOB 1 or SELECT moves to a character, KNOB 2 or ALGORITHM changes it, and PLAY plays the song the code stands for.

## Song codes and links

A code has 6 characters when the song began with untrained editors and 14 when it inherited some. It holds the seed, the depth and those editors, which is all it takes to write the song again: the same code gives the same versions on the FM-1 and on the page. There is no I, L, O or U in it, and small letters and dashes are fine.

- A code stands for a song without interference. If you change the depth or open the judge while it is being written, the code gives the song as it would have been.
- While a song from a code plays, your own editors wait. The next song has them back.
- With more tries for each version, on the page, the song is another one; the link says so, the code can't.
- The page's **Copy link** adds the version you hear: `#song-CODE-v7`.
- The page's **Save song** keeps that link in a list, up to 200 songs, in your browser on that device. Clearing the browser's data for the site empties it.
- On the FM-1, REC saves the song itself, and EDIT shows its code. To move a song across, type its code on the other one.

## Recording

The page records what it plays, up to ten minutes, as MP3 at 192 kbit/s or as WAV.

## Accessibility

Everything on the page works with a keyboard and has a name for screen readers; the score chart also gives its numbers in words. The keys A to K play notes and can be turned off, so that they don't get in the way of a screen reader or voice control. The page keeps still when the system asks for less motion and follows the system's high-contrast colours. Automatic checks (axe-core, WCAG 2.2 AA) find nothing at widths of 320, 390 and 1200 pixels; no one has tested it with a screen reader yet. The FM-1's own screen speaks through FM-1 Live's page, for programs that support it.

## Build

    tools/get_toolchain.sh        # JieLi's compiler
    ./build.sh                    # build/rsi-fm1.fwsc, needs the AC79 SDK in ~/fw-AC79_AIoT_SDK
    cp build/rsi-fm1.fwsc download/   # the copy that the page and this README link to
    web/build_wasm.sh             # build/rsi-1.html, one file, and site/, the same page as an installable website
    python3 tools/gen_icon.py     # only after changing the icon
    tests/run_tests.sh
    python3 tools/fm1_install.py build/rsi-fm1.fwsc    # or open the .fwsc in https://seajaysec.github.io/fm-static/ (Chrome or Edge, no Python)

The engine is `firmware/src/rsi_core.h` (sound, judge, editor), `rsi_song.h` (notes, races) and `rsi_play.h` (player). `rsi.c` is the FM-1's panel and screen, `web/` the page. Integers only. The page's MP3 encoder is lamejs.

GitHub Actions run the tests and put `site/` on GitHub Pages for every push to `main`. A tag such as `v0.11-beta` builds the firmware and makes a release with it.

The firmware's identity is FM-1_889.

The OCT+ hold, the battery icon, the load guard and the new song at every start come from 6 Snowflake 7, GAZE-1 and Valvette.

GPL-3.0-only. The platform is Dinghy's, by way of GAZE-1: see [LICENSING.md](LICENSING.md).
