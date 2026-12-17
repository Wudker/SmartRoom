#include "Scenes.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace led {
using std::max;
using std::min;
static float clamp01(float x) {
    return min(1.f, max(0.f, x));
}
static float fract(float x) {
    return x - floorf(x);
}
static float wave(float x) {
    return .5f - .5f * cosf(6.2831853f * x);
}
static float smooth(float x) {
    x = clamp01(x);
    return x * x * (3 - 2 * x);
}
static uint32_t mix(uint32_t a, uint32_t b, float f) {
    uint32_t v = 0;
    f = clamp01(f);
    for (int k = 0; k < 24; k += 8) {
        int x = (a >> k) & 255, y = (b >> k) & 255;
        v |= uint32_t(x + (y - x) * f + .5f) << k;
    }
    return v;
}
static uint32_t dim(uint32_t c, float f) {
    return mix(0, c, f);
}
static float peak(uint32_t c) {
    return max(c >> 16, max((c >> 8) & 255u, c & 255u)) / 255.f;
}
static float hash(int x, int y) {
    uint32_t h = uint32_t(x) * 0x9E3779B9u + uint32_t(y) * 0x85ebca6bu;
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return (h ^ (h >> 16)) / 4294967296.f;
}
static float noise(float x, float y) {
    int i = floorf(x), j = floorf(y);
    float u = smooth(x - i), v = smooth(y - j);
    return (1 - v) * ((1 - u) * hash(i, j) + u * hash(i + 1, j)) +
           v * ((1 - u) * hash(i, j + 1) + u * hash(i + 1, j + 1));
}
static uint32_t hue(float x) {
    const uint32_t wheel[] = {0xFF0000, 0xFFFF00, 0x00FF00, 0x00FFFF, 0x0000FF, 0xFF00FF, 0xFF0000};
    float t = fract(x) * 6;
    int i = min(5, int(t));
    return mix(wheel[i], wheel[i + 1], t - i);
}
static uint32_t sun(float x) {
    const uint32_t colors[] = {0xFF1800, 0xFF2800, 0xFF5500, 0xFF8C20, 0xFFB84D, 0xFFDA91, 0xFFF1D6};
    x = clamp01(x) * 6;
    int k = min(5, int(x));
    return mix(colors[k], colors[k + 1], x - k);
}
static uint32_t heat(float x) {
    if (x < .32f)
        return mix(0x200000, 0xCA1500, x / .32f);
    if (x < .76f)
        return mix(0xCA1500, 0xFF7005, (x - .32f) / .44f);
    return mix(0xFF7005, 0xFFDA68, (x - .76f) / .24f);
}
static uint32_t sequence(const Scene &s, uint32_t ms) {
    for (int i = 1; i < s.count; ++i) {
        const Key &a = s.keys[i - 1], &b = s.keys[i];
        if (ms <= b.ms) {
            float f = float(ms - a.ms) / (b.ms - a.ms);
            return dim(mix(a.color, b.color, f), (a.level + (b.level - a.level) * f) * .01f);
        }
    }
    return 0;
}
static uint32_t render(const Scene &s, Mode m, float x, float t, float p, uint32_t ms, float seed) {
    float r = fabsf(2 * x - 1), intensity = .01f * s.intensity;
    uint32_t a = s.color, b = s.secondary;
    float h = wave(t * .4f - x), center = clamp01(1 - 6 * r);
    switch (m) {
    case Solid:
    case Reading:
    case Focus:
    case Night:
    case Moon:
        return a;
    case Sunrise: {
        float q = s.dir == Forward ? p : clamp01((p - .27f * x) / .73f);
        return dim(sun(q), q * q);
    }
    case SoftOn:
        return dim(a, smooth(p));
    case Breath:
        return dim(a, .06f + .94f * wave(t / max(1, int(s.period))));
    case Fire:
    case Fireplace:
    case Embers:
    case Candle: {
        float scale = m == Fire ? 8.f : m == Fireplace ? 4.f : m == Embers ? 1.f : 0.f;
        float rate = m == Fire ? 8.f : m == Fireplace ? 4.5f : m == Embers ? .85f : 5.f;
        float flicker = .62f * noise(seed + x * scale, t * rate) +
                        .26f * noise(seed + 1 + x * 2, t * rate * .36f) +
                        .12f * noise(seed + 2 + x * 15, t * rate * 1.9f);
        float f = (flicker - .5f) * intensity;
        if (m == Embers)
            return heat(.19f + f * .85f + .35f * powf(flicker, 5));
        if (m == Candle)
            return dim(mix(0xFF6406, 0xFFB843, .4f + f), .78f + f * .6f);
        return heat((m == Fire ? .56f : .49f) + f * (m == Fire ? 1.9f : 1.35f));
    }
    case Aurora:
        return dim(mix(0x00FF9F, 0x9438FF, noise(4 * x + t * .12f, t * .29f)),
                   .25f + .75f * wave(x + t * .09f));
    case Ocean:
        return mix(0x000943, 0x00D5EA, .7f * wave(x - t * .17f) + .3f * wave(3 * x + t * .24f));
    case Forest:
        return mix(0x032805, 0x9BD932, noise(2 * x, t * .26f));
    case Clouds:
        return mix(0x403E51, 0xFFF3D8, noise(1 + t * .18f + x * 3, 3));
    case Lava:
        return mix(0x560007, 0xFF8B00, noise(t * .24f + x * 3, t * .33f));
    case Stars:
    case Sparkle: {
        float z = noise(x * 50 + seed, t * (m == Stars ? .65f : 5.f));
        return dim(m == Stars ? 0xBBD8FF : a, .008f + smooth((z - .91f + .25f * intensity) * 6));
    }
    case Rainbow:
        return hue(x + t * .16f);
    case Cycle:
        return hue(t * .09f);
    case Wave:
        return mix(a, b, h);
    case Gradient:
        return mix(a, b, x);
    case Scanner:
        return dim(a, expf(-11 * fabsf(wave(t * .4f) - x)));
    case Meteor:
    case Comet: {
        float tail = fract(t * .57f - x * .97f);
        return dim(m == Comet ? mix(0xFFE444, 0xFF1600, tail * 4) : a, expf(-tail * 10));
    }
    case Arc:
        return dim(mix(0x26CFFF, 0xBEFFFF, center), .14f + .86f * wave(t * .32f));
    case Gate: {
        float z = fract(t * .77f);
        return z < .55f ? dim(0xFF9C16, clamp01(1 - 5 * fabsf(1 - r - z / .55f)))
                        : mix(0xFF5000, 0xA8FFFF, (z - .55f) * 3);
    }
    case Charge: {
        float z = fract(t * .6f);
        return z < .52f   ? (r < z * 2 ? mix(0xFFAA05, 0xFFFFFF, center) : 0x2A0200)
               : z < .72f ? 0x008FFF
                          : dim(0xFF3000, (1 - z) / .28f);
    }
    case Boot: {
        float z = fract(t * .36f);
        return z < .4f   ? (x <= z * 2.5f ? 0xFF2200 : 0)
               : z < .8f ? mix(0xFF1800, 0xFFFFFF, clamp01(1 - 9 * fabsf(x - (z - .4f) * 2.5f)))
                         : 0xFFBC11;
    }
    case Progress:
        return x * .999f < (s.duration ? p : intensity) ? a : 0;
    case Pomodoro:
    case Countdown:
        return x * .999f < 1 - p ? (m == Pomodoro ? mix(0x30D388, 0xFF5A13, p) : a) : 0;
    case Notification:
    case Success:
    case Error:
        return dim(m == Success ? 0x00FF48 : m == Error ? 0xFF2700 : a, wave(t * .75f));
    case Listening:
        return dim(0x00CCFF, .18f + .82f * wave(t * .55f));
    case Thinking:
        return dim(0x7355FF, .08f + .92f * h);
    case Speaking:
        return dim(0x48F5E0, .12f + .88f * noise(x * 5, t * 7));
    case Alarm:
        return dim(0xFF8200, (.2f + .8f * wave(t * .6f)) * clamp01(.12f + t * .07f));
    case Sequence:
        return sequence(s, ms);
    default:
        return 0;
    }
}
Channel::Channel(bool isBed) : bed(isBed) {
    scene.brightness = bed ? 150 : 90;
    scene.mode = bed ? Solid : Playlist;
}
void Channel::power(bool enable, uint32_t now) {
    if (enable == on)
        return;
    on = enable;
    started = now;
    frozen = false;
    if (!on) {
        memset(pixels, 0, sizeof pixels);
        // Nie wznawiaj starego wygaszania ani powiadomienia po ręcznym ON.
        if (scene.duration || scene.mode == Off) {
            int level = scene.brightness;
            scene = Scene();
            scene.brightness = level;
            scene.mode = bed ? Solid : Playlist;
        }
    }
    memset(before, 0, sizeof before);
}
void Channel::start(Scene s, uint32_t now) {
    if (s.mode == Off) {
        power(false, now);
        return;
    }
    bool dark = s.mode == Sleep || s.mode == Sunset || s.mode == SoftOff;
    if (dark && !on)
        return;
    if (s.brightness < 0 || dark)
        s.brightness = scene.brightness;
    if (dark)
        s.startLevel = scene.brightness;
    if (s.finish == Restore && !(on && scene.finish == Restore)) {
        saved = scene;
        savedOn = on;
        savedElapsed = now - started;
        savedFrozen = frozen;
        memcpy(savedBefore, before, sizeof before);
        memcpy(savedPixels, pixels, sizeof pixels);
    }
    memcpy(before, pixels, sizeof pixels);
    scene = s;
    started = now;
    on = true;
    frozen = false;
}
Mode Channel::active(uint32_t now) const {
    if (!on)
        return Off;
    if (scene.mode != Playlist)
        return scene.mode;
    unsigned count = 0;
    for (int i = 0; i < 7; i++)
        if (playlist & (1 << i))
            ++count;
    if (!count)
        return Solid;
    unsigned index = ((now - started) / 6000) % count;
    for (int i = 0; i < 7; i++)
        if ((playlist & (1 << i)) && index-- == 0)
            return Mode(i);
    return Solid;
}
uint32_t Channel::left(uint32_t now) const {
    uint32_t age = now - started;
    if (!on || frozen || age >= scene.duration)
        return 0;
    return (scene.duration - age + 999) / 1000;
}
void Channel::frame(uint32_t now) {
    if (!on || frozen)
        return;
    uint32_t age = now - started;
    if (scene.duration && age >= scene.duration) {
        switch (scene.finish) {
        case Stop:
        case FadeOut:
            power(false, now);
            return;
        case Loop:
            age %= scene.duration;
            started = now - age;
            break;
        case Hold:
            age = scene.duration;
            frozen = true;
            break;
        case Restore:
            on = savedOn;
            scene = saved;
            started = now - savedElapsed;
            frozen = savedFrozen;
            memcpy(before, savedBefore, sizeof before);
            memcpy(pixels, savedPixels, sizeof pixels);
            return;
        }
    }
    Mode m = active(now);
    float p = scene.duration ? float(age) / scene.duration : 0;
    float t = age * .001f * (.1f + .018f * scene.speed);
    for (int i = 0; i < size(); ++i) {
        float x = float(i) / (size() - 1);
        if (scene.layout == Combined)
            x = float(i + (bed ? SHELF : 0)) / (SHELF + BED - 1);
        if (scene.layout == Mirror && bed)
            x = 1 - x;
        if (scene.dir == Reverse)
            x = 1 - x;
        if (scene.dir == Center)
            x = fabsf(2 * x - 1);
        uint32_t c;
        if (m == Sleep || m == Sunset || m == SoftOff) {
            // Zdjęcie rzeczywistej klatki: nie rozjaśniaj wyłączonych pikseli.
            float q = 1 - p;
            float k = scene.dir == Forward ? q : clamp01((q - .27f * x) / .73f);
            float easing = m == SoftOff ? smooth(k) : k * k;
            uint32_t base = before[i];
            if (m != SoftOff) {
                float warm =
                    smooth(float(age) / min<uint32_t>(60000, max<uint32_t>(1, scene.duration / 5)));
                base = mix(base, dim(sun(k * (m == Sleep ? .83f : 1.f)), peak(base)), warm);
            }
            float scale = scene.startLevel ? float(scene.brightness) / scene.startLevel : 0;
            c = dim(base, easing * scale);
            // Zachowaj ostatni, najciemniejszy stopień czerwieni aż do końca.
            if (m != SoftOff && base && !c && k > 0 && scale > 0)
                c = 0x010000;
        } else {
            c = render(scene, m, x, t, p, age, scene.layout == Independent && bed ? 117.f : 21.f);
            c = dim(c, scene.brightness / 255.f);
            if (age < scene.transition)
                c = mix(before[i], c, smooth(float(age) / scene.transition));
        }
        if (m == Sunrise && !c && p > 0 && scene.brightness > 0 &&
            (scene.dir == Forward || p > .27f * x))
            c = 0x010000;
        if (scene.finish == FadeOut)
            c = dim(c, clamp01(float(scene.duration - age) / min<uint32_t>(scene.duration, 5000)));
        pixels[i] = c;
    }
}
} // namespace led
