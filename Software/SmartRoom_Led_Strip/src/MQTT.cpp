#include "MQTT.h"
#include "LEDs.h"
#include "Secret_keys.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

namespace {
constexpr char ROOT[] = "smartroom/workshop/led_";
constexpr char ONLINE[] = "smartroom/workshop/led_controller/availability";
constexpr char SET[] = "smartroom/workshop/led_controller/scene/set";
constexpr char ACK[] = "smartroom/workshop/led_controller/scene/ack";
WiFiClient net;
PubSubClient mqtt(net);
SemaphoreHandle_t done;
bool connecting = false, ready = false;

bool numeric(const char *p, unsigned limit) {
    if (!*p || strlen(p) > 3)
        return false;
    for (const char *t = p; *t; t++)
        if (!isdigit((unsigned char)*t))
            return false;
    return strtoul(p, nullptr, 10) <= limit;
}
void receive(char *topic, byte *payload, unsigned length) {
    if (!strcmp(topic, SET)) {
        led::Command cmd;
        bool ok = led::parse((const char *)payload, length, cmd);
        if (ok)
            runScene(cmd);
        char reply[100];
        snprintf(reply, sizeof reply, "{\"id\":\"%s\",\"ok\":%s}", cmd.id, ok ? "true" : "false");
        mqtt.publish(ACK, reply, false);
        return;
    }
    if (strncmp(topic, ROOT, strlen(ROOT)) || !length || length > 7 || memchr(payload, 0, length))
        return;
    char v[8] = {};
    memcpy(v, payload, length);
    const char *path = topic + strlen(ROOT);
    bool isBed = !strncmp(path, "bed/", 4);
    if (!isBed && strncmp(path, "shelf/", 6))
        return;
    path += isBed ? 4 : 6;
    auto &ch = isBed ? bed : shelf;
    if (!strcmp(path, "set") && length == 1 && numeric(v, 1))
        setPower(ch, *v == '1');
    else if (!strcmp(path, "brightness/set") && numeric(v, 255))
        setLevel(ch, atoi(v));
    else if (!strcmp(path, "order/set"))
        changeOrder(isBed, v);
    else if (!strcmp(path, "color/set")) {
        const char *hex = v + (*v == '#');
        if (strlen(hex) != 6)
            return;
        for (int i = 0; i < 6; i++)
            if (!isxdigit((unsigned char)hex[i]))
                return;
        setColor(ch, strtoul(hex, nullptr, 16));
    } else if (isBed && !strcmp(path, "breath_period_s/set") && numeric(v, 10))
        setPeriod(atoi(v));
    else if (!isBed && length == 1 && numeric(v, 1)) {
        for (int i = 0; i < 7; i++) {
            char key[64];
            snprintf(key, sizeof key, "effect/%s/set", led::names[i]);
            if (!strcmp(path, key))
                selectPlaylist(i, *v == '1');
        }
    }
}
// Wysyłka zmian, bez publikowania klatek animacji.
char last[20][32] = {};
void report(int slot, const char *name, const char *field, const char *value) {
    if (!strcmp(last[slot], value))
        return;
    char topic[120];
    snprintf(topic, sizeof topic, "%s%s/%sstate", ROOT, name, field);
    if (mqtt.publish(topic, value, true))
        snprintf(last[slot], sizeof last[slot], "%s", value);
}
void states() {
    uint32_t now = millis();
    for (auto ch : {&shelf, &bed}) {
        const char *name = ch->bed ? "bed" : "shelf";
        int slot = ch->bed ? 5 : 0;
        char value[24];
        report(slot, name, "", ch->on ? "1" : "0");
        snprintf(value, sizeof value, "%d", ch->scene.brightness);
        report(slot + 1, name, "brightness/", value);
        snprintf(value, sizeof value, "%06lX", (unsigned long)ch->scene.color);
        report(slot + 2, name, "color/", value);
        report(slot + 3, name, "effect/current/", led::names[ch->active(now)]);
        snprintf(value, sizeof value, "%lu", (unsigned long)ch->left(now));
        report(slot + 4, name, "remaining_s/", value);
    }
    for (int i = 0; i < 7; i++) {
        char field[64];
        snprintf(field, sizeof field, "effect/%s/", led::names[i]);
        report(10 + i, "shelf", field, shelf.playlist & (1 << i) ? "1" : "0");
    }
    report(18, "shelf", "order/", channelOrder(false));
    report(19, "bed", "order/", channelOrder(true));
    char text[8];
    snprintf(text, sizeof text, "%u", breathPeriod);
    report(17, "bed", "breath_period_s/", text);
}
bool subscribeAll() {
    if (!mqtt.subscribe(SET))
        return false;
    for (auto key : {"shelf/set", "bed/set", "shelf/brightness/set", "bed/brightness/set",
                     "shelf/color/set", "bed/color/set", "bed/order/set", "shelf/order/set",
                     "bed/breath_period_s/set", "shelf/effect/+/set"}) {
        char topic[96];
        snprintf(topic, sizeof topic, "%s%s", ROOT, key);
        if (!mqtt.subscribe(topic))
            return false;
    }
    return true;
}
void reconnect(void *) {
    mqtt.connect("SmartRoom_LED_STRIPS", ONLINE, 1, true, "offline");
    xSemaphoreGive(done);
    vTaskDelete(nullptr);
}
} // namespace
void mqtt_begin() {
    mqtt.setServer(mqttBroker_ip, 1883);
    mqtt.setCallback(receive);
    mqtt.setSocketTimeout(2);
    ready = mqtt.setBufferSize(2304);
    done = xSemaphoreCreateBinary();
    ready = ready && done != nullptr;
}
void mqtt_loop() {
    if (!ready)
        return;
    static uint32_t lastAttempt = millis();
    if (connecting) {
        if (xSemaphoreTake(done, 0) != pdTRUE)
            return;
        connecting = false;
        if (mqtt.connected()) {
            memset(last, 0, sizeof last);
            if (!subscribeAll() || !mqtt.publish(ONLINE, "online", true)) {
                mqtt.disconnect();
                return;
            }
            states();
        }
    }
    if (!mqtt.connected()) {
        if (millis() - lastAttempt < 10000)
            return;
        lastAttempt = millis();
        if (WiFi.status() != WL_CONNECTED) {
            Serial.printf("Waiting for WiFi. Status: %d\n",
                        WiFi.status());
            return;
}
        connecting = xTaskCreate(reconnect, "led-mqtt", 5120, nullptr, 1, nullptr) == pdPASS;
        return;
    }
    static uint32_t lastReport = millis() - 50u;
    if (mqtt.loop() && millis() - lastReport >= 50) {
        lastReport = millis();
        states();
    }
}
