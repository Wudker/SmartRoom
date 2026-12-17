#include "MQTT.h"
#include "Pins.h"
#include "Secret_keys.h"

#include "PressAngle.h"
#include <Preferences.h>
#include <ESP32Servo.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <cstring>

namespace {

constexpr char ANGLE_SET[] = "smartroom/workshop/lamp/press_angle/set";
constexpr char ANGLE_STATE[] = "smartroom/workshop/lamp/press_angle/state";
constexpr char AVAILABLE[] = "smartroom/workshop/lamp/availability";
static_assert(PRESS_LOW > SERVO_REST_ANGLE && SERVO_PRESS_ANGLE >= PRESS_LOW &&
              SERVO_PRESS_ANGLE <= PRESS_HIGH, "Check press and return angles");
Preferences settings;
bool storageOK = false;
uint8_t pressAngle = SERVO_PRESS_ANGLE;

constexpr char TOPIC_SET[] = "smartroom/workshop/lamp/set";
constexpr char TOPIC_STATE[] = "smartroom/workshop/lamp/state";
constexpr unsigned long MQTT_RETRY_MS = 3000;
constexpr unsigned long WIFI_RETRY_MS = 10000;

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
Servo servo;

enum class Motion { Idle, Pressing, Returning };
Motion motion = Motion::Returning;
unsigned long motionStarted = 0;
unsigned long lastMqttAttempt = 0;
unsigned long lastWifiAttempt = 0;
bool armed = false;
bool resetPending = true;

// This state describes the button actuator, NOT the light itself.
bool publishReset()
{
    if (!mqttClient.publish(TOPIC_STATE, "0", true)) {
        return false;
    }
    return mqttClient.publish(TOPIC_SET, "0", true);
}

void updateServo()
{
    const unsigned long now = millis();
    if (motion == Motion::Pressing && now - motionStarted >= SERVO_PRESS_MS) {
        servo.write(180 - SERVO_REST_ANGLE);
        motion = Motion::Returning;
        motionStarted = now;
    }
    else if (motion == Motion::Returning && now - motionStarted >= SERVO_RETURN_MS) {
        motion = Motion::Idle;
        resetPending = true;
    }
}

bool publishAngle()
{
    char degrees[4];
    snprintf(degrees, sizeof degrees, "%u", unsigned(180 - pressAngle));
    return mqttClient.publish(ANGLE_STATE, degrees, true);
}

void mqttCallback(char* topic, byte* payload, unsigned int length)
{
    if (strcmp(topic, ANGLE_SET) == 0) {
        uint8_t value;
        if (parsePressAngle(payload, length, value) && value != pressAngle &&
            motion == Motion::Idle && storageOK && settings.putUChar("press", value) == 1) {
            pressAngle = value;
        }
        // Configuration never triggers motion. Report actual stored value, even on rejection.
        publishAngle();
        return;
    }
    if (strcmp(topic, TOPIC_SET) != 0) {
        return;
    }
    if (length != 1 || (payload[0] != '0' && payload[0] != '1')) {
        Serial.println("Expected MQTT payload: 0 or 1");
        return;
    }

    if (payload[0] == '0') {
        if (motion == Motion::Idle && !resetPending) {
            armed = true;
        }
        return;
    }
    if (!armed || motion != Motion::Idle || resetPending) {
        return;
    }

    armed = false;
    mqttClient.publish(TOPIC_STATE, "1", true);
    servo.write(pressAngle);
    motionStarted = millis();
    motion = Motion::Pressing;
    Serial.println("Lamp button: press");
}

void connectMqtt()
{
    armed = false;
    if (!mqttClient.connect("SmartRoom_Desk_lamp", AVAILABLE, 1, true, "offline")) {
        Serial.print("MQTT connection failed, state = ");
        Serial.println(mqttClient.state());
        return;
    }

    if (!publishReset() || !mqttClient.subscribe(TOPIC_SET) || !mqttClient.subscribe(ANGLE_SET) ||
        !publishAngle() || !mqttClient.publish(AVAILABLE, "online", true)) {
        mqttClient.publish(AVAILABLE, "offline", true);
        mqttClient.disconnect();
        return;
    }
    resetPending = false;
    digitalWrite(Connected_pin, LOW);
    Serial.println("MQTT connected; waiting for reset echo");
}

}

void mqttBegin()
{
    pinMode(Connected_pin, OUTPUT);
    digitalWrite(Connected_pin, HIGH);

    storageOK = settings.begin("lamp-motion", false);
    if (storageOK) {
        const uint8_t saved = settings.getUChar("press", SERVO_PRESS_ANGLE);
        if (saved >= PRESS_LOW && saved <= PRESS_HIGH) pressAngle = saved;
    }
    servo.setPeriodHertz(50);
    servo.attach(Servo_pin, SERVO_MIN_US, SERVO_MAX_US);
    servo.write(SERVO_REST_ANGLE);
    motion = Motion::Returning;
    motionStarted = millis();
    armed = false;
    resetPending = true;

    mqttClient.setServer(mqttBroker_ip, 1883);
    mqttClient.setCallback(mqttCallback);
    mqttClient.setSocketTimeout(1);
    lastMqttAttempt = millis() - MQTT_RETRY_MS;
    lastWifiAttempt = millis();
}

void mqttLoop()
{
    updateServo();

    if (motion != Motion::Idle) {
        return;
    }

    const unsigned long now = millis();
    if (WiFi.status() != WL_CONNECTED) {
        digitalWrite(Connected_pin, HIGH);
        armed = false;
        if (mqttClient.connected()) {
            mqttClient.publish(AVAILABLE, "offline", true);
            mqttClient.disconnect();
        }
        if (now - lastWifiAttempt >= WIFI_RETRY_MS) {
            lastWifiAttempt = now;
            WiFi.reconnect();
        }
        return;
    }

    if (!mqttClient.connected()) {
        digitalWrite(Connected_pin, HIGH);
        armed = false;
        if (now - lastMqttAttempt >= MQTT_RETRY_MS) {
            lastMqttAttempt = now;
            connectMqtt();
        }
        return;
    }

    if (resetPending) {
        if (!publishReset()) {
            mqttClient.publish(AVAILABLE, "offline", true);
            mqttClient.disconnect();
            return;
        }
        resetPending = false;
        Serial.println("Lamp button: released; set = 0");
    }
    mqttClient.loop();
}
