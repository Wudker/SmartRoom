#include <Arduino.h>
#include <WiFi.h>

#include "MQTT.h"
#include "Secret_keys.h"

void setup()
{
    Serial.begin(115200);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid, password);
    if (!WiFi.setTxPower(WIFI_POWER_8_5dBm)) {
        Serial.println("WiFi TX power limit (8.5 dBm) could not be applied");
    }
    mqttBegin();
}

void loop()
{
    mqttLoop();
    delay(1);
}
