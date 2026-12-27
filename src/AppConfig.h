#pragma once

// Build-time configuration. Settings come from -D build flags in the git-ignored
// platformio_override.ini; see platformio_override.ini.example. The rest of the firmware only
// uses the typed constants in namespace cfg.

#include <stdint.h>

#include <def.h>
#include <migration_ids.h>

#include <hakit/config_check.h>

#ifdef TIME_OFFSET
#error "TIME_OFFSET is gone: set TIMEZONE to a POSIX TZ string instead, e.g. -D TIMEZONE=\"CET-1CEST,M3.5.0,M10.5.0/3\""
#endif
#ifdef MQTT_SERVER
#error "MQTT_SERVER is now MQTT_HOST"
#endif
#ifdef MQTT_SERVER_PORT
#error "MQTT_SERVER_PORT is now MQTT_PORT"
#endif
#if defined(MQTT_LOGIN) || defined(MQTT_USER)
#error "MQTT_LOGIN and MQTT_USER are gone: the broker login is always nixie-clock-iv18"
#endif
#ifdef WEB_ENABLED
#error "WEB_ENABLED is gone: the clock has no web page any more. Delete it from platformio_override.ini"
#endif
#ifdef HOSTNAME
#error "HOSTNAME is gone: the host name is fixed to nixie-clock-iv18"
#endif

// --- Mandatory: an empty value stops the build ------------------------------
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#ifndef MQTT_HOST
#define MQTT_HOST ""
#endif
#ifndef MQTT_PORT
#define MQTT_PORT 0
#endif
#ifndef MQTT_PASSWORD
#define MQTT_PASSWORD ""
#endif
#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""
#endif
HAKIT_REQUIRE_STRING(WIFI_SSID);
HAKIT_REQUIRE_STRING(WIFI_PASSWORD);
HAKIT_REQUIRE_STRING(MQTT_HOST);
HAKIT_REQUIRE_NONZERO(MQTT_PORT);
HAKIT_REQUIRE_STRING(MQTT_PASSWORD);
HAKIT_REQUIRE_STRING(OTA_PASSWORD);

// --- Optional ---------------------------------------------------------------
#ifndef WIFI_SSID_2
#define WIFI_SSID_2 ""
#endif
#ifndef WIFI_PASSWORD_2
#define WIFI_PASSWORD_2 ""
#endif
#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"
#endif
#ifndef TIMEZONE
#define TIMEZONE "UTC0"
#endif
#ifndef DEFAULT_BRIGHTNESS
#define DEFAULT_BRIGHTNESS 100
#endif
#ifndef ANIMATIONS
#define ANIMATIONS 1
#endif
#ifndef DATE_STYLE
#define DATE_STYLE 1
#endif
#ifndef MOTION_TIMEOUT
#define MOTION_TIMEOUT 300
#endif

namespace cfg {

constexpr const char* firmwareVersion = HAKIT_FW_VERSION;

// --- Pins (GPIO numbers; D1 Mini labels in comments) -----------------------
constexpr uint8_t pinData = 14;    // D5  MAX6921 DIN
constexpr uint8_t pinLatch = 12;   // D6  MAX6921 LOAD
constexpr uint8_t pinClock = 13;   // D7  MAX6921 CLK
constexpr uint8_t pinBlank = 15;   // D8  MAX6921 BLANK (high = display off), dimming
constexpr uint8_t pinPower = 2;    // D4  MOSFET gate of the display supply (high = on)
constexpr uint8_t pinMotion = 16;  // D0  RCWL-0516 output (high = motion)

// --- Display ---------------------------------------------------------------
constexpr uint32_t digitPeriodUs = 500;        // 9 grids -> 222 Hz refresh
constexpr uint32_t digitGapUs = 25;           // dark time before the next digit, at any brightness
constexpr uint8_t defaultBrightness = DEFAULT_BRIGHTNESS;  // percent
constexpr bool defaultAnimations = ANIMATIONS;  // changeable at runtime
// 0 = never show the date, 1 = DD.MM.YYYY, 2 = MM.DD.YYYY, 3 = YYYY.MM.DD
constexpr uint8_t dateStyle = DATE_STYLE;
constexpr uint32_t motionTimeoutMs = MOTION_TIMEOUT * 1000UL;

// --- Network ---------------------------------------------------------------
constexpr char hostname[] = HAKIT_SLUG;
constexpr char wifiSsid[] = WIFI_SSID;
constexpr char wifiPassword[] = WIFI_PASSWORD;
constexpr char wifiSsid2[] = WIFI_SSID_2;          // empty: no second network
constexpr char wifiPassword2[] = WIFI_PASSWORD_2;
constexpr char otaPassword[] = OTA_PASSWORD;

// --- Time ------------------------------------------------------------------
constexpr char ntpServer[] = NTP_SERVER;
constexpr char timezone[] = TIMEZONE;           // POSIX TZ; a build setting only, never stored

// --- MQTT ------------------------------------------------------------------
#ifdef MQTT_HOST_OVERRIDE
// Loop-time measurement builds only: a broker that does not answer.
constexpr char mqttHost[] = MQTT_HOST_OVERRIDE;
static_assert(sizeof(MQTT_HOST_OVERRIDE) > 1, "set the environment variable LOOPTEST_HOST");
#else
constexpr char mqttHost[] = MQTT_HOST;
#endif
constexpr uint16_t mqttPort = MQTT_PORT;
constexpr char mqttPassword[] = MQTT_PASSWORD;

static_assert(DEFAULT_BRIGHTNESS >= 0 && DEFAULT_BRIGHTNESS <= 100,
              "DEFAULT_BRIGHTNESS must be 0..100");
static_assert(ANIMATIONS == 0 || ANIMATIONS == 1, "ANIMATIONS must be 0 or 1");
static_assert(DATE_STYLE >= 0 && DATE_STYLE <= 3, "DATE_STYLE must be 0..3");
static_assert(MOTION_TIMEOUT >= 1 && MOTION_TIMEOUT <= 86400,
              "MOTION_TIMEOUT must be 1..86400 seconds");
static_assert(MQTT_PORT >= 1 && MQTT_PORT <= 65535, "MQTT_PORT must be 1..65535");
static_assert(sizeof(TIMEZONE) > 1 && sizeof(TIMEZONE) <= 48,
              "TIMEZONE must be 1..47 characters");

}  // namespace cfg
