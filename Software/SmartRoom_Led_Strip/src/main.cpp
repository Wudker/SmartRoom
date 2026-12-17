#include <Arduino.h>
#include "Pins.h"
#include "LEDs.h"
#include "MQTT.h"

void setup() {
    pins_init();
    leds_init(); // Ciemny start także bez Wi-Fi
    wifi_init();
    mqtt_begin();
}
void loop() {
    pins_loop();
    leds_loop();
    mqtt_loop();
    delay(1);
}