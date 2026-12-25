# Repeat The Pattern

A handheld light-up memory game: 20 color lights, 5 big buttons, a custom circuit board and a
3D-printed case.

**[Play it in your browser](https://zachenglish.github.io/RepeatThePattern/)**, on a computer or a phone.
It runs the same game code as the device.

[![The browser version, showing the device with its hearts and stars next to the Play button](web/preview.png)](https://zachenglish.github.io/RepeatThePattern/)

## The device

| Lights off | Lights on |
|:---:|:---:|
| ![Purple unicorn case with gold-edged star windows and five colored heart buttons](hardware/case/5%20Royal%20Unicorn/preview.png) | ![The same case with the star windows lit up in a pink heart shape](hardware/case/5%20Royal%20Unicorn/preview%20lit%20up.png) |

This is **Royal Unicorn**, the chosen case design. The case and board pictures on this page are
computer renders, not photos of a finished device.

## How to play

Each of the five hearts opens its own column of games.

- **Tap** a heart to move down its column, then **hold** it to start the game.
- **Hold red and white together** for 2 seconds to go back to all the games.

## The games

The lineup is still being tried out, so games may change or move to a different heart.

### Repeat

| Game | How it works |
|---|---|
| Repeat The Pattern | Watch the stars, then press the same hearts in order. It grows by one each time |
| Heart Chords | Some steps are two hearts pressed together |
| Tap and Hold | Copy quick taps, double taps and long holds |
| Silly Unicorn | You make the pattern. Did the unicorn copy it right? |
| Backwards | Repeat the pattern from last to first |
| Ears Only | Every star is white, so listen to the notes |
| Pass It On | Two players share one device, each adding a step |

### Quick

| Game | How it works |
|---|---|
| Falling Stars | Press each heart as its star lands, to play a tune |
| Finger Twister | Hold the glowing columns and let go when they go dark |
| Rocket | Hold to fly, let go at the gold stars |
| Star Pop | Press the matching color before the star fades |
| Hot Star | 2 to 5 devices. Pass the star on before the music stops |
| Race | 2 devices. First to repeat the pattern wins the round |

### Think

| Game | How it works |
|---|---|
| What Comes Next? | Find the color that belongs in the blinking place |
| Secret Code | Work out three secret colors in seven guesses |
| Memory Match | Turn over stars to find pairs |
| Four in a Row | Drop stars and get four in a line. Play on one device or two |
| What Changed? | Spot the star that came back in a new color |
| Pattern Duel | 2 devices. Make a pattern for your friend, then repeat theirs |

### Create

| Game | How it works |
|---|---|
| Paint | Color all 20 stars, mixing colors by pressing hearts together |
| Music Loop | Build a tune on four beats that go round |
| Color Potions | Find the two hearts that mix the color shown |
| Secret Letters | Write words in a [secret heart code](firmware/docs/secret-letters.md) |
| Night Light | Soft colors that slowly fade away |
| Star Sign | Choose a color and tune that are yours |
| Letter Mail | 2 devices. Send a word in heart code |

### Friends

| Game | How it works |
|---|---|
| Seer and Maker | 2 devices. One sees the pattern and says it, the other presses it |
| Star Toss | 2 devices. Throw a star back and forth |
| Star Mail | 2 devices. Paint a picture and send it |
| Pass It Along | 2 to 5 devices. Repeat the pattern, add a step, pass it on |
| Half and Half | 2 devices. Each sees only half of the pattern |
| Five-Part Band | 2 to 5 devices. Press only when it is your heart's turn |
| Last Star Shining | 2 to 5 devices. The last one without a mistake wins |
| Friends Sky | A star for every friend you have played with |

## More case designs

Four other cases fit the same board.

![Sweetheart Bow, Royal Crown, Unicorn Stars and Flower Garden cases with their windows lit up](hardware/case/designs%20lit%20up.png)

## The circuit board

100 x 100 mm, with an ESP32-C3 module, 20 RGBW lights in 4 rows of 5, USB-C, and a rechargeable
battery and buzzer that plug in on the back.

| Front | Back |
|:---:|:---:|
| ![Front of the purple circuit board with the lights and buttons](hardware/pcb/v0.8/preview%20front.png) | ![Back of the board with the battery and buzzer connectors](hardware/pcb/v0.8/preview%20back.png) |

## Build one

- [Hardware overview](hardware/README.md): board files, parts to solder by hand and ordering notes
- [Case guide](hardware/case/README.md): filaments, print settings and assembly
- [Firmware guide](firmware/README.md): full controls, building, flashing and wireless updates. It has
  not run on a real board yet
- [Browser version](web/README.md): how the web page is built and published
