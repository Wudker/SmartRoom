#include "LEDs.h"
#include "Pins.h"
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>
#include <cstring>
#include <initializer_list>

led::Channel shelf(false), bed(true);
uint8_t breathPeriod = 0;

namespace {
// Wszystkie sceny i MQTT używają RRGGBB. Korekcja wyłącznie na wyjściu.
Preferences prefs;
bool storage = false;
const char *const orderNames[] = {"RGB", "RBG", "GRB", "GBR", "BRG", "BGR"};
const neoPixelType orders[] = {NEO_RGB, NEO_RBG, NEO_GRB, NEO_GBR, NEO_BRG, NEO_BGR};
uint8_t orderId[] = {0, 1};
Adafruit_NeoPixel strip_shelf(led::SHELF, LED_PIN_1, NEO_RGB + NEO_KHZ800);
Adafruit_NeoPixel strip_bed(led::BED, LED_BED_PIN, NEO_RBG + NEO_KHZ800);
Adafruit_NeoPixel diag(1, DIAG_LED_PIN, NEO_GRB + NEO_KHZ800);
volatile bool pulse = false;
constexpr uint32_t BED_FRAME_MS = 25;
uint32_t lastPress = 0, lastShelfFrame = 0, lastBedFrame = 0;
bool refreshBed = false, bedWasOn = false;
bool blink = false;
void IRAM_ATTR pulseISR() {
    pulse = true;
}
void draw(Adafruit_NeoPixel &strip, const led::Channel &ch) {
    for (int i = 0; i < ch.size(); ++i)
        strip.setPixelColor(i, ch.pixels[i]);
    strip.show();
}

// Jak w starym sterowniku, łóżko ma swój zegar i pierwszeństwo przed półką.
// Sceny 2.0 już uwzględniają jasność. Nie skaluj jej drugi raz w NeoPixel.
void updateBed(uint32_t now) {
    if (now - lastBedFrame < BED_FRAME_MS)
        return;
    lastBedFrame = now;
    bed.frame(now);
    breathPeriod = bed.scene.mode == led::Breath ? bed.scene.period : 0;

    // Po zakończeniu sceny (także automatycznym) wyślij czerń tylko raz.
    bool send = refreshBed || bed.on != bedWasOn;
    refreshBed = false;
    bedWasOn = bed.on;
    if (!bed.on) {
        if (send) {
            strip_bed.clear();
            strip_bed.show();
        }
        return;
    }

    // Bufor NeoPixel przechowuje ostatnią ramkę. Porównuj w logicznym RGB
    // również po zmianie kolejności kanałów. Animacje nadal liczymy co 25 ms.
    for (int i = 0; i < bed.size() && !send; ++i)
        send = strip_bed.getPixelColor(i) != bed.pixels[i];
    if (send)
        draw(strip_bed, bed);
}
} // namespace
const char *channelOrder(bool isBed) {
    return orderNames[orderId[isBed]];
}
bool changeOrder(bool isBed, const char *order) {
    for (uint8_t i = 0; i < 6; i++)
        if (!strcmp(orderNames[i], order)) {
            if (orderId[isBed] == i)
                return true;
            if (!storage || prefs.putUChar(isBed ? "bed" : "shelf", i) != 1)
                return false;
            orderId[isBed] = i;
            (isBed ? strip_bed : strip_shelf).updateType(orders[i] + NEO_KHZ800);
            if (isBed)
                refreshBed = true;
            return true;
        }
    return false;
}
void leds_init() {
    storage = prefs.begin("led-order", false);
    if (storage) {
        for (int i = 0; i < 2; ++i) {
            uint8_t id = prefs.getUChar(i ? "bed" : "shelf", i);
            if (id < 6)
                orderId[i] = id;
            (i ? strip_bed : strip_shelf).updateType(orders[orderId[i]] + NEO_KHZ800);
        }
    }
    for (auto strip : {&strip_shelf, &strip_bed, &diag}) {
        strip->begin();
        strip->clear();
        strip->show();
    }
    lastPress = millis() - 2000u;
    attachInterrupt(digitalPinToInterrupt(PULSE_PIN), pulseISR, RISING);
}
void setPower(led::Channel &c, bool enabled) {
    c.power(enabled, millis());
    // Ponowne ON pozwala odświeżyć stałe światło po zaniku zasilania paska.
    if (c.bed)
        refreshBed = true;
}
void setLevel(led::Channel &c, uint8_t level) {
    if (c.frozen) {
        // Zmiana limitu po wschodzie słońca zachowuje końcową barwę.
        c.frozen = false;
        c.started = millis() - c.scene.duration;
    }
    // Zmiana jasności nie przerywa odliczania do wyłączenia.
    c.scene.brightness = level;
}
void setColor(led::Channel &c, uint32_t color) {
    led::Scene s;
    s.color = color;
    s.brightness = c.scene.brightness;
    if (c.on)
        c.start(s, millis());
    else
        c.scene = s;
    if (c.bed)
        breathPeriod = 0;
}
void setPeriod(uint8_t seconds) {
    breathPeriod = seconds;
    led::Scene s;
    s.mode = seconds ? led::Breath : led::Solid;
    s.period = seconds;
    s.color = bed.scene.color;
    s.brightness = bed.scene.brightness;
    if (bed.on)
        bed.start(s, millis());
    else
        bed.scene = s;
}
void selectPlaylist(uint8_t index, bool enabled) {
    uint8_t mask = 1u << index;
    uint8_t next = enabled ? (shelf.playlist | mask) : (shelf.playlist & ~mask);
    if (!next)
        return;
    shelf.playlist = next;
    led::Scene s;
    s.mode = led::Playlist;
    s.brightness = shelf.scene.brightness;
    if (shelf.on)
        shelf.start(s, millis());
    else
        shelf.scene = s;
}
void runScene(const led::Command &cmd) {
    uint32_t now = millis();
    if (cmd.targets & 1)
        shelf.start(cmd.scene, now);
    if (cmd.targets & 2) {
        bed.start(cmd.scene, now);
        refreshBed = true;
    }
}
void leds_loop() {
    uint32_t now = millis();
    if (pulse) {
        pulse = false;
        if (now - lastPress >= 2000) {
            lastPress = now;
            blink = true;
            diag.setPixelColor(0, 0xFFFFFF);
            diag.show();
            shelf.power(!shelf.on, now);
        }
    }
    if (blink && now - lastPress >= 50) {
        blink = false;
        diag.clear();
        diag.show();
    }
    updateBed(now);
    if (now - lastShelfFrame < 25)
        return;
    lastShelfFrame = now;
    shelf.frame(now);
    draw(strip_shelf, shelf);
}
