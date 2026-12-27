# Nixie Clock IV-18
[![ESP8266](https://img.shields.io/badge/ESP-8266-000000.svg?longCache=true&style=flat&colorA=AA101F)](https://www.espressif.com/en/products/socs/esp8266) [![Build with PlatformIO](https://img.shields.io/badge/Build%20with-PlatformIO-orange)](https://platformio.org/) [![License: MIT](https://img.shields.io/badge/License-MIT-brightgreen.svg)](https://opensource.org/licenses/MIT)

Desk clock with a Soviet IV-18 vacuum fluorescent tube, based on Wemos D1 mini (ESP8266) and a MAX6921 driver. It takes the time from NTP, follows daylight saving by itself, switches the tube off in an empty room and is controlled from Home Assistant over WiFi and MQTT.

The case, the wiring and the first firmware come from [IV18 WIFI VFD nixie clock (PCB less)](https://www.thingiverse.com/thing:3417955) by aeropic, see [Credits](#credits). The clock was built in January 2024.

![The clock showing the time](docs/images/clock.jpg)

## Features
- **Time** as `HH-MM-SS`.
- **Date** with the full year (`DD.MM.YYYY`) for five seconds in the middle of every minute, sliding in and out. The dot left of the digits is lit while the date is showing.
- **IP address** scrolled across the tube each time WiFi connects.
- **Messages** scrolled across the tube, sent over MQTT, as plain text or as JSON with blinking and a duration of their own.
- **Motion-controlled power**: an RCWL-0516 radar sensor keeps the tube on while someone is around and switches its supply off after five minutes.
- **Status texts** with a spinner in the last digit, until the time is known: `CONNECT` while joining WiFi, `SYNC` while waiting for the first NTP answer. `UPDATE` shows during an over-the-air update.

The tube is multiplexed from a timer interrupt and no network connection attempt blocks the main loop, so the display keeps running while the network or the broker is down.

## Quick start
1. Install [PlatformIO](https://platformio.org/).
2. Copy `platformio_override.ini.example` to `platformio_override.ini` and fill in every `***`. The file is git-ignored because it holds passwords.
3. Create the broker login `nixie-clock-iv18` with the password you set. MQTT is mandatory. Home Assistant must be 2026.12.2 or newer.
4. Build and flash over USB: `pio run -t upload`, then `pio device monitor` to watch the log at 115200 baud.
5. The tube shows `CONNECT`, then `SYNC`, then the time. It scrolls its IP address once WiFi is up. The entities appear in Home Assistant.

Later updates can go over the air: `pio run -e d1_mini_ota -t upload`. The upload listens on TCP port 41000 of the computer; let the router and the firewall through to it.

All settings: [docs/settings.md](docs/settings.md).

## Home Assistant
The clock announces itself through Home Assistant's device-based MQTT discovery (`homeassistant/device/nixie_clock_iv18/config`) as one device, "IV-18 Clock":

| Entity | Key | Meaning |
|---|---|---|
| Brightness | `brightness` | 0-100 %. |
| Animations | `animations` | `ON`/`OFF`. |
| Display text | `message` | Up to 128 printable ASCII characters; empty clears. |
| Message | `notify` | For automations: `notify.send_message`. Sends to the command topic of `message`. |
| Scroll interval | `scroll_interval` | 50-5000 ms per step. |
| Message duration | `message_duration` | 1-3600 s. |
| Uptime | `uptime` | Time of the last start. |
| Restart reason | `restart_reason` | Why the clock last restarted. |
| WiFi signal | `rssi` | Disabled by default. |

Topics, messages and automations: [docs/home-assistant.md](docs/home-assistant.md).

## Documentation
| Page | What is in it |
|---|---|
| [Hardware](docs/hardware.md) | Wiring, photos of the inside, the tube |
| [Settings](docs/settings.md) | Build-time settings, WiFi, time zone, no internet, recovery, flash wear |
| [Home Assistant](docs/home-assistant.md) | Topics, messages, automations, upgrading |
| [Troubleshooting](docs/troubleshooting.md) | What to check when something does not work |
| [Development](docs/development.md) | Tests, code layout, font, hardware checklist |
| [Changelog](CHANGELOG.md) | What changed in each version |

## Dependencies
Installed by PlatformIO, pinned in `platformio.ini`: espressif8266 4.2.1, HA-Device-Kit 1.0.0, espMqttClient 1.7.3, ESPAsyncTCP 2.0.0, Unity 2.6.1 (tests).

## Credits
[IV18 WIFI VFD nixie clock (PCB less)](https://www.thingiverse.com/thing:3417955) by aeropic, licensed under Creative Commons Attribution-NonCommercial: the printed case, the wiring and the sketch this clock started with. The firmware has been rewritten since and contains no code of that sketch; the pins and the order of the segments and digits are the same. The files of the case are not in this repository: get them from the original page, under their own license.

## Copyright
Copyright (c) 2026 Sen Morgan. Licensed under the MIT license, see LICENSE
