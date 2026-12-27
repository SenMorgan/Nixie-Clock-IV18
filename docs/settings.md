# Settings

## Build-time settings
Build-time settings are in the `[override]` section of `platformio_override.ini`. An empty mandatory setting stops the build.

| Setting | Default | Meaning |
|---|---|---|
| `ota_password` | mandatory | Password for updates over the air. |
| `ota_host` | example file | Where `d1_mini_ota` uploads to. |
| `WIFI_SSID`, `WIFI_PASSWORD` | mandatory | WiFi network. |
| `WIFI_SSID_2`, `WIFI_PASSWORD_2` | empty | Optional second network. |
| `MQTT_HOST`, `MQTT_PORT` | mandatory | Broker. |
| `MQTT_PASSWORD` | mandatory | Broker password; the login is always `nixie-clock-iv18`. |
| `NTP_SERVER` | `pool.ntp.org` | NTP host name or address. |
| `TIMEZONE` | `UTC0` | [POSIX TZ string](https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv). A build setting only: a new value takes effect with the next flash. |
| `DEFAULT_BRIGHTNESS` | `100` | Initial brightness in percent. |
| `ANIMATIONS` | `1` | Initial state of the animations (slide between views, status spinner). |
| `DATE_STYLE` | `1` | `0` no date, `1` DD.MM.YYYY, `2` MM.DD.YYYY, `3` YYYY.MM.DD. |
| `MOTION_TIMEOUT` | `300` | Seconds without motion before the tube switches off. |

Brightness, animations, scroll interval and message duration can be changed while the clock runs. The clock stores them itself (with a version and a checksum) and from then on they take precedence over the build-time values. The time zone is not among them. A `WEB_ENABLED` left in the override file stops the build: the clock has no web page any more.

Flash wear: a change is written 3 s after the last change, only if it differs from what is stored; after eight writes in a row, one per hour. A change made less than 3 s before the power is cut, or while the budget is used up, is lost and the previous settings remain. Nothing is written at boot.

## WiFi

The clock joins the compiled-in network and reconnects by itself. With a second network configured it alternates when one cannot be joined, and tries the first one again after six hours on the second. There is no setup portal: wrong credentials need a USB upload.

## Time zone

Daylight saving comes from the rule in the TZ string, so there is no external lookup. `CET-1CEST,M3.5.0,M10.5.0/3` is Central Europe; `UTC0` is UTC; `EST5EDT,M3.2.0,M11.1.0` is US Eastern. Set it with `TIMEZONE` in `platformio_override.ini`; the clock does not store it, so a change needs a new flash.

## Without internet

The clock needs no internet if the local network answers DNS and NTP. Set `NTP_SERVER` to the address of the router, or of another NTP server in the network, if the router offers one.

## Recovery

There is no safe mode, and an update over the air is not rolled back by itself. An image that keeps crashing, or one with wrong WiFi data, has to be replaced over USB.
