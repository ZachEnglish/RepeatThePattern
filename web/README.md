# Browser version

The device's own game code, compiled for the web. Once published it lives at
<https://zachenglish.github.io/RepeatThePattern/>.

| File | What it is |
|---|---|
| `bridge.cpp` | Runs up to five pretend devices, using the simulated radio from `firmware/test/sim.h` |
| `app.js`, `style.css`, `index.html` | The page: draws the devices, passes presses in, plays the buzzer |
| `guide.js` | How to play each game |
| `test.js` | Opens every game and lets robots play the ones for friends |
| `preview.png` | Screenshot used in the main readme |

The games come from `firmware/components/core`, so a change there, including moving a game to
another heart in `kPicker`, shows up here too. A new game also needs a line in `guide.js`.

## Publishing

`.github/workflows/pages.yml` builds the page and publishes it after every relevant change on `main`.
This needs one setting, once: **Settings > Pages > Source: GitHub Actions**.

## Building it yourself

Needs [Emscripten](https://emscripten.org/docs/getting_started/downloads.html). The workflow uses 7.0.5.

```sh
web/build.sh
node web/test.js
```

Then open `web/dist/index.html`. It works straight from the disk, without a web server.

## Good to know

- Scores, settings and pictures are kept in the browser. Nothing is sent anywhere.
- Colors and sound are close to the real lights and buzzer, not exact.
- The friends on the page are all in one browser. It does not connect to another computer or to a real device.
