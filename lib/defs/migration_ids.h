#pragma once

// Entity ids of the 1.x firmware, kept for good (docs/migration-2.0.0.md). Permanent: Home
// Assistant applies def_ent_id again whenever a deleted registry entry is restored.
#define HA_OID_brightness        , "iv18_clock_brightness"
#define HA_OID_animations        , "iv18_clock_animations"
#define HA_OID_message           , "iv18_clock_display_text"
// Not an old id: new in 2.0.0, named like the other controls.
#define HA_OID_notify            , "iv18_clock_message"
#define HA_OID_scroll_interval   , "iv18_clock_scroll_interval"
#define HA_OID_message_duration  , "iv18_clock_message_duration"
