#pragma once

// The one discovery message of the clock. Include in one translation unit of the firmware only.
// contract/discovery.json is its golden copy (test/test_discovery).

#include <def.h>
#include <migration_ids.h>

#include <hakit/discovery.h>
#include <hakit/config_check.h>
#include <hakit/discovery_macros.h>

// Brightness is the main control of the clock, so it has no entity category (rule 4.7 of the kit
// would ask for "config"; then write HA_CONFIG here).
#define IV18_BRIGHTNESS_CATEGORY HA_NONE

HAKIT_CHECK_IDS();
HAKIT_DISCOVERY(kDiscoveryPayload,
    HA_BEGIN("IV-18 Clock", "SenMorgan (DIY)", "ESP8266 + MAX6921 + IV-18", "rev1")
    HA_NUMBER(brightness, 0, 100, 1,
              HA_NAME("Brightness") HA_UNIT("%") HA_ICON("mdi:brightness-6") IV18_BRIGHTNESS_CATEGORY)
    HA_SWITCH(animations, HA_NAME("Animations") HA_CONFIG)
    HA_TEXT(message, HA_NAME("Display text") ",\"max\":128,\"pattern\":\"^[ -~]*$\"")
    // The same command topic as the text: a one-way message for automations. It has no state.
    // Both take plain text or JSON with options (MessageRequest.h).
    HA_CMP("notify", notify, ",\"cmd_t\":\"" HA_TOPIC_SET(message) "\"" HA_NAME("Message"))
    HA_NUMBER(scroll_interval, 50, 5000, 50, HA_NAME("Scroll interval") HA_UNIT("ms") HA_CONFIG)
    HA_NUMBER(message_duration, 1, 3600, 1, HA_NAME("Message duration") HA_UNIT("s") HA_CONFIG)
    HA_END);
