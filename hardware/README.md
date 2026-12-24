# Repeat The Pattern hardware

Everything needed to build the game: a custom circuit board and a 3D-printed case.

## Circuit board: `pcb/v0.8/`

100 x 100 mm, 2 layers, made in KiCad 10. ESP32-C3-WROOM-02-N4 with 20 SKC6812RGBW lights
(4 rows of 5) and 5 buttons.

| File | What it is |
|---|---|
| `simon-game.kicad_pro`, `.kicad_sch`, `.kicad_pcb` | KiCad project, schematic and board layout |
| `preview front.png`, `preview back.png` | Computer renders of the assembled board. The buttons and USB-C port are drawn with similar parts |
| `BOM.csv` | Full parts list, including the parts soldered by hand |
| `NETS.md` | Every net and the pins it connects |
| `jlcpcb/simon-game-gerbers.zip` | Gerber and drill files to upload to JLCPCB |
| `jlcpcb/BOM-JLCPCB.csv`, `jlcpcb/CPL-JLCPCB.csv` | Parts list and placement file for JLCPCB assembly |

These files match the boards ordered in December 2026, except that a personal label was removed
from the front silkscreen. Copper, drills and parts are unchanged.

For JLCPCB's assembly order, choose a LeadFree HASL surface finish. OSP was rejected with a
"params error".

JLCPCB does not fit these three, so order and solder them separately:

| Ref | Part | For |
|---|---|---|
| SW1 | C&K OS102011MA1QN1 slide switch | Power |
| J2 | JST PH 2-pin, side entry (S2B-PH-K), on the back | Battery. Pin 1 is ground, pin 2 is + |
| J3 | JST XH 2-pin, side entry (S2B-XH-A), on the back | Passive buzzer |

Check the battery plug's polarity before connecting it. Plugs from different sellers are
wired differently.

## Case: `case/`

Five designs that fit board v0.8. **5 Royal Unicorn** is the chosen one. Start with
[case/README.md](case/README.md) for filaments, print settings and assembly, and print the
test piece first. Nothing had been test printed when these files were added.

`case/source/` holds the Python that generates the case files. It needs numpy, scipy,
scikit-image and matplotlib. Run `python export.py`, or `python export.py 5` for one design.
Results go to `case/source/output/`.
