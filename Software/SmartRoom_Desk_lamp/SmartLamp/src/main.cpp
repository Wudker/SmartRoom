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
    mqttBegin();
}

void loop()
{
    mqttLoop();
    delay(1);
}
