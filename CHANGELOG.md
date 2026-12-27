# Changelog

Format: [Keep a Changelog](https://keepachangelog.com/). Versions: semantic; a change of the Home
Assistant contract is a new major version.

## [2.0.0] - 2026-12-27

### Added
- Restart reason and WiFi signal entities.
- `notify.iv18_clock_message` for messages from automations, next to the text entity.
- Messages as JSON with `text`, `blink`, `interval` and `duration`; plain text still works.
- Optional second WiFi network.
- Settings with version, checksum and a flash write budget; scroll interval and message
  duration are now stored.
- Host tests of the whole application, Home Assistant contract tests, CI.
- Loop-time measurement build (`d1_mini_looptest`).

### Changed
- Built on `HA-Device-Kit` 1.0.0 and espMqttClient 1.7.3; one device-based discovery document.
- A connection attempt is abandoned after 5 s; the pause grows from 5 to 60 s.
- A message uses the stored interval and duration.
- The tube is dimmed in step with the scan: unlit segments no longer flicker below full brightness.
- `TIMEZONE` is a build setting only; the clock does not store it.

### Removed
- The switch "Blink before scroll": blinking is an option of a message now.
- WiFi setup portal (WiFiManager), LittleFS settings file, import of the 1.x `config.json`.
- The web page, its `http` mDNS service, `/api/status` and `WEB_ENABLED` (setting it stops the build);
  with them the time zone that could be changed at run time.

### Contract / migration
- Needs Home Assistant 2026.12.2 or newer. MQTT and the compiled-in WiFi network are mandatory.
- The default time zone is `UTC0`; set it with `TIMEZONE` and flash again. `TIME_OFFSET` stops the build
  and names the replacement.
- Slug, client id and broker login: `nixie-clock-iv18`.
- One discovery topic `homeassistant/device/nixie_clock_iv18/config` instead of seven.
- Every `unique_id` changes. Remove the old device before the first start of 2.0.0.
- Entity ids of the controls are kept, except for the removed blink switch. `uptime` is now a boot time under a new id.
- Keys `speed`, `duration` became `scroll_interval`, `message_duration`; `blink` is gone.
- Stored settings are reset once.
- Setting names: `MQTT_SERVER` is `MQTT_HOST`, `MQTT_SERVER_PORT` is `MQTT_PORT`; `MQTT_LOGIN` and
  `HOSTNAME` are gone; `OTA_PASSWORD` is mandatory and set as `ota_password`.
