# Development

## Tests
| Layer | What | Command |
|---|---|---|
| 1, 2 | Logic, and the whole application against a fake broker | `pio test -e native` |
| 3 | Home Assistant reads the discovery document and states | `docker run --rm -v "${PWD}:/work" -w /work hakit-contract:1.0.0 pytest contract -q` |
| 4 | [Hardware checklist](#hardware-checklist), after a flash | by hand |

Build the contract image once: `docker build -t hakit-contract:1.0.0 "https://github.com/SenMorgan/HA-Device-Kit.git#v1.0.0:contract"`. After an intended change of the discovery document, rewrite `contract/discovery.json` with `HAKIT_UPDATE_GOLDEN=1 pio test -e native -f test_discovery`.

## Code layout
```
lib/ClockCore/    Display logic, host-tested
  SegmentFont     characters -> segment cells
  Max6921Frame    segment cells -> shift-register words
  Animator        slide transition between views
  StatusLine      status text with a spinner
  Marquee         scrolling messages
  Faces           time and date formatting
  PresenceTimer   motion timeout
lib/ClockApp/     Behaviour, host-tested
  ClockSettings   the stored settings
  SettingsStore   validation, deferred saving, write budget
  ClockApp        commands, control states, state document
  LoopWatch       longest loop pause (measurement builds)
lib/EspMqttPort/  HA-Device-Kit MQTT port over espMqttClient, host-tested
lib/ha_discovery/ the discovery document
lib/defs/         identity, firmware version, kept entity ids
src/              ESP8266 glue (display interrupt, WiFi, OTA, wiring)
contract/         what Home Assistant must make of the discovery document
test/             host tests
```

## Font
Seven segments can only approximate text. Digits and most letters are readable; `K`, `M`, `V`, `W` and `X` are conventions rather than likenesses. Lower-case `c h i l n o r u v` have their own shapes. `.`, `,` and `:` light the decimal point of the character before them instead of taking a digit, so `12.30` or `21:45` use four digits. `^` gives a degree sign. Most other punctuation has an approximate shape too; `#`, `%`, `&`, `+`, `;` and `~` show as a blank.

## Hardware checklist
The code in `src/` has no automated tests. After a flash:
- The time counts evenly.
- Each entity works.
- Settings survive a power cut.
- `offline` appears when the plug is pulled.
- An OTA upload succeeds.
- `pio run -e d1_mini_looptest` (with `LOOPTEST_HOST` set) prints the longest loop pause every 10 s.
