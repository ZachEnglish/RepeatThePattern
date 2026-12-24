# Repeat The Pattern firmware

Games, pairing and wireless updates for board v0.8 (ESP32-C3-WROOM-02-N4).

**Not yet run on a real board.** The game rules are tested on simulated devices, and the firmware
compiles and starts in a chip emulator. Lights, buzzer, battery reading, sleep, Bluetooth and
Wi-Fi still need trying on hardware; see [First power-up](#first-power-up).

## Layout

| Folder | What it is |
|---|---|
| `components/core/` | Every game, the picker, settings and party play. Plain C++ that knows nothing about the chip |
| `main/` | The board: lights, buzzer, buttons, battery, sleep, Bluetooth, updates |
| `test/` | Simulated devices that play every game |
| `docs/secret-letters.md` | Code card for Secret Letters |

**To move a game to another heart**, edit `kPicker` in `components/core/catalog.cpp`. Nothing else
depends on the order. Never change the numbers in `catalog.h`: saved scores and other devices use them.

## Controls

Hearts, left to right: red, blue, green, yellow, white.

In the picker, tap a heart to move down its column and hold it to start. Taps 5 to 8 go down the
column again in a paler color.

| Heart | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Red | Repeat The Pattern | Heart Chords | Tap and Hold | Silly Unicorn | Backwards | Ears Only | Pass It On | |
| Blue | Falling Stars | Finger Twister | Rocket | Star Pop | Hot Star (2-5) | Race (2) | | |
| Green | What Comes Next? | Secret Code | Memory Match | Four in a Row | What Changed? | Four in a Row, two devices (2) | Pattern Duel (2) | |
| Yellow | Paint | Music Loop | Color Potions | Secret Letters | Night Light | Star Sign | Letter Mail (2) | |
| White | Seer and Maker (2) | Star Toss (2) | Star Mail (2) | Pass It Along (2-5) | Half and Half (2) | Five-Part Band (2-5) | Last Star Shining (2-5) | Friends Sky |

Numbers in brackets are how many devices play. Everyone starts the same game. With two devices,
both show one color and each player presses that heart. In a group, everyone presses any heart.

| Hold for 2 seconds | Where | What happens |
|---|---|---|
| Red + white | Anywhere | Back to the picker |
| Blue + yellow | Picker | Battery level |
| Blue + green + yellow | Picker | Settings: colors, length, speed, sound, brightness. Tap any two hearts for the second page: where the pattern shows, and Seer and Maker difficulty |
| Red + green + white | Picker | Update screen |
| All five, then let go | Anywhere | Restart |

## Build

Needs [ESP-IDF 5.5](https://docs.espressif.com/projects/esp-idf/en/v5.5.7/esp32c3/get-started/index.html).

```sh
tools/make_key.sh     # once, ever. Back up keys/update_key.pem somewhere safe
idf.py build
idf.py -p PORT flash  # over USB-C
```

If the port does not appear, hold red while switching on; that starts the chip's programming mode.

**The key matters.** Devices only accept updates signed with the key they were first flashed with.
It must stay out of this public repo (git ignores it). If it is lost, devices that were given away
can only be updated over USB.

Tests need only CMake and a C++ compiler:

```sh
cmake -S test -B build/test && cmake --build build/test -j && build/test/games_test
```

## Wireless updates

Raise the number in `version.txt` and build. Then:

1. On the first device, open the update screen and tap **red** to share. It makes a Wi-Fi network
   called `RepeatPattern-XXXX`, password `sparkles`.
2. Join it from a computer or phone, open `http://192.168.4.1`, choose
   `build/repeat-the-pattern.bin` and press Update. The device restarts into the new version.
3. To pass it on, open the update screen on both devices. Tap **red** on the updated one and
   **white** on the friend's. The friend's device copies the update if it is newer.

A friend's device can then share it in the same way. No internet is used. The copy goes into a
spare slot, so a failed or refused one changes nothing, and a new version that crashes in its first
few seconds is undone. Green means done, blue means already up to date, red means it failed, and a
red bottom row means charge first.

**This has to be on a device before it is given away**, with your real key.

## Adding or changing games

- Solo games extend `SoloGame`. Party games extend `PartyGame`: shared state may only change in
  `onMove()` and `onLeft()`, which run in the same order on every device.
- If a party game's moves change meaning, raise its `rules` number in `catalog.cpp`. Devices only
  pair for games whose numbers match, so older devices can still play everything else.
- Each game's `hint()` says what a perfect player would press. The tests use it to play.

## First power-up

Hold **green** while switching on for the hardware check: all lights red, green, blue, then white;
one light walking left to right, top to bottom; then press each heart.

- If red and green are swapped, change the byte order in `Lights::show` in `main/board.cpp`.
- Set the volume steps by ear (`kDuty` in `main/board.cpp`).
- Look at the mixed colors through the white windows (`mixColor` in `components/core/types.cpp`).
- Compare the battery level with a meter.
- Try sleep, two-device pairing, walking out of range, then all five devices together.
- Do a full update from a computer and then device to device, before giving any away.
