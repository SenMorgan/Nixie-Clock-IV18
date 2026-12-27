# Migration to 2.0.0

For builds made from the sources before 2.0.0. The order: create the broker login, delete the old device in
Home Assistant, clear the old retained topics, then flash.

## Old contract

- Client id and device identifier `iv18_<chip id>`.
- Root `<HOSTNAME>/iv18_<chip id>`.
- Discovery: `homeassistant/<platform>/iv18_<chip id>/<key>/config`, retained, for `sensor/uptime`,
  `number/brightness`, `switch/animations`, `text/message`, `number/speed`, `number/duration`,
  `switch/blink`.
- States retained under `<root>/<key>/state`; `<root>/availability` (last will).

| Old key | Entity id | New key | Entity id after migration |
|---|---|---|---|
| `uptime` | `sensor.iv18_clock_uptime` | `uptime` | `sensor.nixie_clock_iv18_uptime` (new) |
| `brightness` | `number.iv18_clock_brightness` | `brightness` | kept |
| `animations` | `switch.iv18_clock_animations` | `animations` | kept |
| `message` | `text.iv18_clock_display_text` | `message` | kept |
| `speed` | `number.iv18_clock_scroll_interval` | `scroll_interval` | kept |
| `duration` | `number.iv18_clock_message_duration` | `message_duration` | kept |
| `blink` | `switch.iv18_clock_blink_before_scroll` | none | removed: use `"blink": true` in a JSON message |

Removing the old device first and reusing the entity id keeps
history and statistics. Assign the area again: the device identifier changes.

## Web page and time zone

The web page, `/api/status` and the `http` mDNS service are gone, and `WEB_ENABLED` stops the build:
delete it from `platformio_override.ini`. The time zone could be changed on the page; now it is the
build setting `TIMEZONE` (default `UTC0`), so set it in the override file before flashing. The zone
stored by older firmware is not read.

## Sizes

| Build | Flash | Static RAM |
|---|---:|---:|
| Before (old libraries, exact pins) | 461 913 B | 36 560 B |
| 2.0.0 | 359 412 B | 35 792 B |
