# Home Assistant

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

Topics, all under `nixie-clock-iv18/`:

| Topic | Direction | Retained | Content |
|---|---|---|---|
| `<key>/set` | to the clock | no | Command. |
| `<key>/state` | from the clock | yes | State of the five controls. |
| `state` | from the clock | no | `{"rssi":-61,"restart_reason":"power_on","uptime":10}`, about 10 s after a connect and every 5 min. |
| `availability` | from the clock | yes | `online` / `offline` (last will). |

**The clock is the source of truth.** It publishes its stored settings when it connects. Commands must not be retained: the clock clears retained commands on every connect, and a command sent while it is off is lost.

**`unavailable` is normal** while the clock is switched off: it has no battery.

A message holds its first eight characters for 1.5 s, scrolls, then holds the last eight until the duration ends, and for at least 3 s; the duration is stretched if the text needs longer.

`notify.iv18_clock_message` is meant for automations, the text entity for typing by hand and for seeing what is on the tube. Home Assistant checks the length and the characters for the text entity only: a message sent through `notify` that is longer than 128 characters, or has others than printable ASCII, is ignored. An empty one clears the running message.

```yaml
action: notify.send_message
target:
  entity_id: notify.iv18_clock_message
data:
  message: "WASHING DONE"
```

### Messages with options

A message can also be a JSON object, through `notify`, the text entity or the MQTT topic:

```yaml
action: notify.send_message
target:
  entity_id: notify.iv18_clock_message
data:
  message: '{"text": "DOOR OPEN", "blink": true, "duration": 60}'
```

| Field | Value | Without it |
|---|---|---|
| `text` | up to 128 printable ASCII characters; empty clears the running message | mandatory |
| `blink` | how many times to blink before the text scrolls, 0-100; `true` is 3, `false` is 0 | no blinking |
| `interval` | speed of the blinking: milliseconds of one blink, half of it lit and half dark, 100-5000. The speed of the scrolling is the "Scroll interval" entity. | 500 |
| `duration` | whole seconds, 1-3600 | the "Message duration" entity |

The options apply to this one message. If the blinking takes longer than 1.5 s, the text starts to scroll later and the duration is stretched when needed; ten quick blinks are `"blink": 10, "interval": 300`. Only a message whose first character is `{` is read as JSON. If it is not valid (a typing error, a wrong type, a value out of range), the clock shows it as plain text, so the mistake can be seen on the tube. Fields with other names are ignored. The whole object may have 256 characters, but the text entity accepts only 128. JSON that is not valid and longer than 128 characters is too long for plain text as well: nothing is shown.

In templates, numbers have to be whole and without quotes: `{{ states('input_number.x') | int }}`, since `60.0` is refused.

The connection is plain MQTT without TLS. A connection attempt is abandoned after 5 s; the pause between attempts grows from 5 to 60 s.

## Upgrading from the unreleased MQTT integration

See [docs/migration-2.0.0.md](migration-2.0.0.md) before flashing.
