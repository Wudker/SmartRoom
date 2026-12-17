#include <Arduino.h>
#include <WiFi.h>
#include "Pins.h"
#include "Secret_keys.h"

void pins_init()
{
    Serial.begin(115200);
    pinMode(PULSE_PIN, INPUT);
}

void wifi_init()
{
    WiFi.mode(WIFI_STA);

    Serial.println("Scanning WiFi...");
    int n = WiFi.scanNetworks();

    Serial.printf("Networks found: %d\n", n);

    for (int i = 0; i < n; i++) {
        Serial.printf("%s | RSSI: %d dBm | CH: %d\n",
                      WiFi.SSID(i).c_str(),
                      WiFi.RSSI(i),
                      WiFi.channel(i));
    }

    WiFi.scanDelete();
    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
        Serial.printf("\nWiFi failure reason: %d\n",
                      info.wifi_sta_disconnected.reason);
    }

    if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
        Serial.println("\nConnected to AP. Waiting for IP...");
    }
});
    WiFi.begin(ssid, password);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);

    while (WiFi.status() != WL_CONNECTED) {
        Serial.print('.');
        delay(3000);
    }

    Serial.println("\nConnected to WiFi");
    Serial.println(WiFi.localIP());
}

static unsigned long lastDebug = 0;

void pins_loop()
{
    if (millis() - lastDebug >= 3000) {
        lastDebug = millis();

        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("WiFi OK | RSSI: %d dBm | IP: %s\n",
                          WiFi.RSSI(),
                          WiFi.localIP().toString().c_str());
        } else {
            Serial.printf("WiFi disconnected | Status: %d\n",
                          WiFi.status());
        }
    }
}
