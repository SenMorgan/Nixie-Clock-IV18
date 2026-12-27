# Hardware

| Inside: motion sensor, tube supply, D1 mini | Before assembly |
|---|---|
| ![The open base with the three boards](images/inside.jpg) | ![The tube, the boards and the printed case laid out](images/parts.jpg) |

| D1 Mini | GPIO | Connected to |
|---|---:|---|
| D5 | 14 | MAX6921 DIN |
| D7 | 13 | MAX6921 CLK |
| D6 | 12 | MAX6921 LOAD |
| D8 | 15 | MAX6921 BLANK (dimming) |
| D4 | 2 | MOSFET gate of the tube supply (high = on) |
| D0 | 16 | RCWL-0516 output (high = motion) |

MAX6921 outputs: OUT0-OUT7 drive segments A, F, B, G, E, C, D and the decimal point; OUT11-OUT19 drive the grids. The exact mapping lives in [SegmentFont.h](../lib/ClockCore/src/SegmentFont.h) and [Max6921Frame.h](../lib/ClockCore/src/Max6921Frame.h); pins are in [AppConfig.h](../src/AppConfig.h).

GPIO2 is a boot-strap pin and is high until the firmware starts, so the tube supply is briefly on at reset. There is no soft start or inrush limiting in software.

## Tube
How the pins of the tube connect to the MAX6921 is drawn on the [page of the original project](https://www.thingiverse.com/thing:3417955) (picture `max6921_-_IV18.png`); this firmware expects exactly that wiring. OUT8, OUT9 and OUT10 are not used. In that drawing the filament (tube pins 1 and 13) is between GND and VCC with a diode in series.
