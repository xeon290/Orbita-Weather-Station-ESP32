#pragma once
#include <Arduino.h>

namespace reset_button {
constexpr uint8_t PIN=19;
constexpr uint32_t DEBOUNCE_MS=80;

// Dedicated task keeps the button responsive during Wi-Fi setup and HTTPS.
inline void run(void *) {
  bool sample=digitalRead(PIN)==HIGH;
  bool armed=false;
  uint32_t changedAt=millis();
  for(;;){
    const uint32_t now=millis();
    const bool high=digitalRead(PIN)==HIGH;
    if(high!=sample){sample=high;changedAt=now;}
    if(uint32_t(now-changedAt)>=DEBOUNCE_MS){
      if(!sample){
        // A stable release is required, including after boot with button held.
        armed=true;
      }else if(armed){
        armed=false;
        Serial.println("Riavvio richiesto dal pulsante D19");
        ESP.restart();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

inline bool begin(){
  pinMode(PIN,INPUT_PULLDOWN);
  return xTaskCreate(run,"reset_d19",3072,nullptr,1,nullptr)==pdPASS;
}
} // namespace reset_button
