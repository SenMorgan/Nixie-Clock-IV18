# IV-18 VFD clock: notes for agents

## Device
Wemos D1 mini (ESP8266, `eagle.flash.4m1m.ld`), IV-18 tube on a MAX6921 scanned from the timer1
NMI, RCWL-0516 motion sensor switching the tube supply, NTP time, MQTT discovery. No web page. Class M
of the rules in HA-Device-Kit (`docs/RULES.md`), slug `nixie-clock-iv18`.

## Behaviour
- The clock has no battery: `unavailable` is normal while it is switched off.
- The clock keeps its settings itself (not the time zone: that is `TIMEZONE` in the override file). Commands are not retained; a command sent while it is off is
  lost by design. At power-up it publishes the stored settings.
- It is powered over USB, so a serial flash is always possible.

## Layout
`lib/` holds all decisions, host-tested: `ClockCore/`, `ClockApp/`, `EspMqttPort/`,
`ha_discovery/`, `defs/`. `src/` is glue only.

## Commands
    pio test -e native
    pio run -e d1_mini
    pio run -e d1_mini_ota -t upload
    LOOPTEST_HOST=<address> pio run -e d1_mini_looptest
    HAKIT_UPDATE_GOLDEN=1 pio test -e native -f test_discovery
    docker run --rm -v "${PWD}:/work" -w /work hakit-contract:1.0.0 pytest contract -q
    python <path to HA-Device-Kit>/tools/check_secrets.py .
If `pio` is not on PATH: `~/.platformio/penv/Scripts/pio.exe`. To try an
unpublished kit, put `[kit] lib = symlink://<path to HA-Device-Kit>` at the end of the
git-ignored override file, and remove it afterwards.

## Forbidden
- Never open, print or commit `platformio_override.ini`, `.vscode/` or `.rollback/`. Never use
  `pio run -v`, `-t envdump` or espota debug output: they print credentials.
- No personal values (room, address, network name) in tracked files.
- `HA-Device-Kit` is not patched from here.

## Invariants
- Nothing blocks `loop()`: the tube is composed there. Accepted pauses: a flash sector write on a
  settings save, an OTA upload.
- No web page, no http service, no `/api/status`. A leftover `WEB_ENABLED` stops the build
  (`src/AppConfig.h`). Do not bring them back without a new decision.
- `TIMEZONE` is a build setting, never stored. `ClockSettings.legacyTimezone` and `legacyBlink` keep the
  56-byte layout (version 1) valid: they are ignored on load and written as zeros. Blinking belongs to a message (`MessageRequest.h`), there is no setting. `test_stored_blob_as_the_present_firmware_writes_it`
  pins every byte offset.
- `unique_id`s and `def_ent_id`s are frozen; `contract/discovery.json` pins the document.
- The state document is not retained; control states, discovery and availability are.
- No filesystem: the settings are in the gap sector and the EEPROM sector (kit `FlashStorage`,
  magic `0x49563138`, version 1, layout in `ClockSettings.h`).
- The discovery header is included by one translation unit only.
- `FakeEspMqttClient` and `Esp8266MqttClient` must keep the same shape.
- The MQTT link keeps a reference to its configuration: never pass a temporary.
- The MAX6921 keeps its last word without firmware: `display.off()` before a deliberate restart.

## espMqttClient 1.7.3 on ESP8266 (why the port looks as it does)
- `ClientAsync::stop()` is empty: `disconnect(true)` never closes TCP. The port calls `closeSocket()`.
- The callback form of `publish()` passes wrong offsets after 1440 bytes: discovery is rendered into
  a buffer and published whole.
- `AsyncClient` reads as disconnected until TCP is up: `loop()` during the handshake gives the
  attempt up, and `abort()` does nothing then. The adapter waits for the callbacks
  (`test/test_real_client` compiles the real library).
- A host name not yet cached is resolved by the adapter first.
- Callbacks run in the TCP context, which on the ESP8266 only runs while the sketch yields.
  `EMC_ESP8266_MULTITHREADING` is not set: its spin lock has nothing to protect here.
- The TCP library is `ESP32Async/ESPAsyncTCP@2.0.0` (archived), the name espMqttClient depends on.

## Flash and rollback
"Came back": `online`, a state document
within 15 s with a small `uptime`, five control states. The computer's OTA port is 41000.
The first 2.0.0 flash is over USB, after a full read-back:
`esptool.py --port <COM> read_flash 0 0x400000 <backup file>`; writing that file
back is the exact rollback. Over the air, from 2.0.0:

    python <path to HA-Device-Kit>/tools/flash_image.py -e d1_mini_ota --ip <DEVICE_IP> --sha256 <HEX> <image>

The old firmware has no OTA: after such a rollback the next update needs USB.
There is no safe mode and no automatic rollback of an update (`ArduinoOTA` only). An image that keeps
crashing, or one with wrong WiFi data, is replaced over USB.
