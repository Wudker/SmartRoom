#pragma once
#include <stdint.h>
#include <stddef.h>

namespace led {
constexpr int SHELF = 12, BED = 20, MAX_PIXELS = (SHELF > BED ? SHELF : BED), MAX_KEYS = 16;
static_assert(SHELF >= 2 && BED >= 2, "Use at least two LEDs per strip");
enum Mode : uint8_t {
    Comet,
    Rainbow,
    Gate,
    Arc,
    Charge,
    Boot,
    Breath, // kolejność starych tematów
    Solid,
    Sunrise,
    Sunset,
    Sleep,
    SoftOn,
    SoftOff,
    Night,
    Reading,
    Focus,
    Moon,
    Fire,
    Fireplace,
    Embers,
    Candle,
    Aurora,
    Ocean,
    Forest,
    Clouds,
    Stars,
    Lava,
    Scanner,
    Wave,
    Meteor,
    Gradient,
    Sparkle,
    Cycle,
    Progress,
    Countdown,
    Notification,
    Listening,
    Thinking,
    Speaking,
    Success,
    Error,
    Alarm,
    Pomodoro,
    Sequence,
    Playlist,
    Off,
    ModeCount
};
enum Layout : uint8_t { Independent, Sync, Mirror, Combined };
enum Direction : uint8_t { Forward, Reverse, Center };
enum Finish : uint8_t { Hold, Stop, Restore, Loop, FadeOut };
extern const char *const names[ModeCount];
struct Key {
    uint32_t ms, color;
    uint8_t level;
};
struct Scene {
    Mode mode = Solid;
    Layout layout = Independent;
    Direction dir = Forward;
    Finish finish = Hold;
    int16_t brightness = -1;
    uint8_t startLevel = 255, speed = 50, intensity = 70, period = 6, count = 0;
    uint32_t duration = 0, transition = 0, color = 0xFFFFFF, secondary = 0x0044FF;
    Key keys[MAX_KEYS] = {};
};
struct Command {
    Scene scene;
    uint8_t targets = 0; // 1 półka, 2 łóżko, 3 oba
    char id[33] = {};
};
bool parse(const char *msg, size_t len, Command &out);
struct Channel {
    bool bed, on = false, savedOn = false, frozen = false, savedFrozen = false;
    Scene scene, saved;
    uint32_t started = 0, savedElapsed = 0;
    uint32_t pixels[MAX_PIXELS] = {}, before[MAX_PIXELS] = {}, savedBefore[MAX_PIXELS] = {};
    uint32_t savedPixels[MAX_PIXELS] = {};
    uint8_t playlist = 63;
    explicit Channel(bool isBed);
    int size() const { return bed ? BED : SHELF; }
    void start(Scene s, uint32_t now);
    void power(bool enable, uint32_t now);
    void frame(uint32_t now);
    Mode active(uint32_t now) const;
    uint32_t left(uint32_t now) const;
};
} // namespace led
