#pragma once
#include <Arduino.h>
#include <atomic>
#include <time.h>

namespace buzzer {
constexpr uint8_t PIN = 33;
constexpr uint8_t ON_LEVEL = HIGH;
constexpr int32_t NO_ZONE = INT32_MIN;
static std::atomic<int32_t> offset{NO_ZONE};
static std::atomic<bool> testPending{false};
static bool ready = false;

inline void setOffset(int32_t seconds) { offset.store(seconds); }
inline bool requestTest() { return !testPending.exchange(true); }

inline void beep(unsigned durationMs) {
  digitalWrite(PIN, ON_LEVEL);
  vTaskDelay(pdMS_TO_TICKS(durationMs));
  digitalWrite(PIN, !ON_LEVEL);
}

// Keep the clock running even during blocking HTTPS requests.
inline void run(void *) {
  int32_t previousZone = NO_ZONE;
  int64_t lastHour = -1;
  for (;;) {
    const int32_t zone = offset.load();
    const time_t now = time(nullptr);
    if (zone == NO_ZONE || now < 1700000000) {
      previousZone = NO_ZONE;
    } else {
      const int64_t local = int64_t(now) + zone;
      const int64_t hour = local / 3600;
      // Arm silently at startup or after a change of city/time zone.
      if (zone != previousZone) {
        previousZone = zone;
        lastHour = hour;
      } else if (hour > lastHour) {
        lastHour = hour;
        if (local % 3600 == 0) {
          if (hour % 12 == 0) {
            beep(1000);
            vTaskDelay(pdMS_TO_TICKS(250));
            beep(1000);
          } else {
            beep(500);
          }
          // Separate a queued web test from the hourly signal.
          vTaskDelay(pdMS_TO_TICKS(150));
        }
      }
    }
    if (testPending.load()) {
      beep(500);
      vTaskDelay(pdMS_TO_TICKS(150));
      testPending.store(false);
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

inline void begin() {
  pinMode(PIN, OUTPUT);
  digitalWrite(PIN, !ON_LEVEL);
  ready = xTaskCreate(run, "buzzer", 3072, nullptr, 2, nullptr) == pdPASS;
}
}  // namespace buzzer
