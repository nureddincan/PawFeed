#pragma once

#include <Arduino.h>

// Settings used by the Blynk app flow. Kept out of config.h because config.h holds local credentials.
namespace AppConfig {
    // Hopper (V1). TODO: replace with the measured real capacity; must match the V1 datastream max.
    constexpr int HOPPER_CAPACITY_G = 2000;

    // Portion (V3). Must match the V3 datastream min/max/default.
    constexpr int MIN_PORTION_G = 5;
    constexpr int MAX_PORTION_G = 100;
    constexpr int DEFAULT_PORTION_G = 30;

    // Feeding: the auger turns slowly and without pauses. Between small chunks the bowl weight
    // (load cell under the bowl) is checked and the motor stops as soon as the portion is reached.
    constexpr int STEPS_PER_TURN = 2048;           // 28BYJ-48 full turn
    constexpr int FEED_DIRECTION = -1;             // Auger direction: 1 or -1. Flip it if the auger pushes food back
    constexpr int FEED_RPM = 8;                    // Slow, smooth turn (~7.5 s per turn). Lower = slower
    constexpr int FEED_CHUNK_STEPS = 64;           // ~11 degrees (~0.25 s at 8 RPM): weight is checked after each chunk
    constexpr uint32_t FEED_FINAL_SETTLE_MS = 1000;// Wait before the final measurement
    constexpr float FEED_STOP_MARGIN_G = 1.0f;     // Stop this many grams early: food still falling lands after the stop.
                                                   // Increase it if the bowl ends up with more than the portion
    constexpr int FEED_MAX_TURNS = 10;             // Safety limit (net forward turns). An empty auger needs a few turns
                                                   // before the first kibble reaches the outlet, so keep this generous

    // Anti-jam: kibble can get pinched between the auger and the tube.
    // 1) Wiggle: after every quarter turn forward, turn back a little to loosen the kibble.
    constexpr int WIGGLE_EVERY_STEPS = 512;        // 90 degrees forward ...
    constexpr int WIGGLE_BACK_STEPS = 128;         // ... then 22 degrees back. Set to 0 to disable wiggling
    // 2) Jam recovery: once food has started coming out, if the bowl gains nothing for half a turn,
    //    turn back further and try again. (Not used before the first kibble arrives: the auger may just be empty.)
    constexpr int JAM_DETECT_STEPS = 2048;         // A full turn forward without +1 g in the bowl = jam
    constexpr int JAM_REVERSE_STEPS = 256;         // 45 degrees back to free the auger (short, so the net progress stays forward)
    constexpr int JAM_RPM = 5;                     // After a jam: turn slower = more torque, until food flows again
    constexpr int JAM_MAX_RETRIES = 6;             // Give up after this many recoveries

    // Bowl gauge (V6): does not wait for a settled reading, but ignores small noise.
    constexpr uint32_t BOWL_PUBLISH_MIN_INTERVAL_MS = 5000;  // At most one V6 update every 5 seconds
    constexpr int BOWL_PUBLISH_DELTA_G = 2;                  // Ignore changes smaller than this (sensor noise)

    // Tare (V8): time for the HX711 task to take the new zero point
    constexpr uint32_t TARE_WAIT_MS = 1500;

    // Scheduled feeding (V2). Turkey uses UTC+3 all year (no DST).
    constexpr long UTC_OFFSET_SEC = 3 * 3600;
    constexpr int SCHEDULE_WINDOW_SEC = 120;       // Feed if the device notices the time within 2 minutes
}
