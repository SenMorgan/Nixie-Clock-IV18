# Troubleshooting

- **Blank tube**: wave at the motion sensor; check brightness is not 0; then wiring and supply.
- **Stuck on `CONNECT`**: WiFi is not joining. Check the credentials and the serial log.
- **Stuck on `SYNC`**: WiFi is up but there is no NTP answer. Check that `NTP_SERVER` is reachable.
- **Wrong hour**: check `TIMEZONE` in `platformio_override.ini` and flash again.
- **No entities in Home Assistant**: check the broker address and password, that the login `nixie-clock-iv18` exists on the broker, and that MQTT discovery is enabled.
- **OTA upload fails**: wrong `ota_password`, or port 41000 of the computer is blocked. USB always works.
