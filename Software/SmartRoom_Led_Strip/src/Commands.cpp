#include "Scenes.h"
#include <ArduinoJson.h>
#include <cstring>
#include <cstdlib>
#include <cctype>
namespace led {
const char *const names[ModeCount] = {
    "comet",        "rainbow",   "reactor_gate", "arc_reactor", "repulsor_charge",
    "suit_boot",    "breath",    "solid",        "sunrise",     "sunset",
    "sleep",        "soft_on",   "soft_off",     "night_light", "reading",
    "focus",        "moonlight", "fire",         "fireplace",   "embers",
    "candle",       "aurora",    "ocean",        "forest",      "clouds",
    "stars",        "lava",      "scanner",      "wave",        "meteor",
    "gradient",     "sparkle",   "color_cycle",  "progress",    "countdown",
    "notification", "listening", "thinking",     "speaking",    "success",
    "error",        "alarm",     "pomodoro",     "sequence",    "playlist",
    "off"};
static bool rgb(const char *p, uint32_t &v) {
    if (!p)
        return false;
    if (*p == '#')
        ++p;
    if (strlen(p) != 6)
        return false;
    for (int i = 0; i < 6; i++)
        if (!isxdigit((unsigned char)p[i]))
            return false;
    v = strtoul(p, nullptr, 16);
    return true;
}
static int indexOf(const char *v, const char *const list[], int n) {
    if (v)
        for (int i = 0; i < n; ++i)
            if (!strcmp(v, list[i]))
                return i;
    return -1;
}
bool parse(const char *msg, size_t len, Command &out) {
    // Nie modyfikuj żadnej strefy, dopóki cały komunikat nie przejdzie walidacji.
    out = Command();
    if (!len || len > 2048 || memchr(msg, 0, len))
        return false;
    while (len && isspace((unsigned char)msg[len - 1]))
        --len;
    if (!len || msg[len - 1] != '}')
        return false;
    static StaticJsonDocument<6144> d;
    if (deserializeJson(d, msg, len) || !d.is<JsonObject>())
        return false;
    if (d.containsKey("id")) {
        const char *id = d["id"];
        if (!id || !*id || strlen(id) > 32)
            return false;
        for (const char *p = id; *p; p++)
            if (!isalnum((unsigned char)*p) && *p != '-')
                return false;
        strcpy(out.id, id);
    }
    const char *const fields[] = {"target",          "effect",       "id",        "duration_s",
                                  "brightness",      "speed",        "intensity", "color",
                                  "color_secondary", "transition_s", "sync_mode", "direction",
                                  "on_finish",       "keyframes"};
    for (JsonPairConst kv : d.as<JsonObjectConst>())
        if (indexOf(kv.key().c_str(), fields, sizeof(fields) / sizeof(fields[0])) < 0)
            return false;
    const char *const targets[] = {"shelf", "bed", "both", "all"};
    int target = indexOf(d["target"], targets, 4);
    int mode = indexOf(d["effect"], names, ModeCount);
    if (target < 0 || mode < 0)
        return false;
    out.targets = target >= 2 ? 3 : target + 1;
    Scene &s = out.scene;
    s.mode = Mode(mode);
    const char *const layouts[] = {"independent", "sync", "mirror", "combined"};
    const char *const dirs[] = {"forward", "reverse", "center_out"};
    const char *const ends[] = {"hold", "off", "restore", "loop", "fade_out"};
    bool dark = mode == Sleep || mode == Sunset || mode == SoftOff;
    int layout =
        d.containsKey("sync_mode") ? indexOf(d["sync_mode"], layouts, 4) : (target >= 2 ? 1 : 0);
    int dir = d.containsKey("direction") ? indexOf(d["direction"], dirs, 3) : 0;
    int end = d.containsKey("on_finish") ? indexOf(d["on_finish"], ends, 5) : -1;
    if (layout < 0 || (target < 2 && layout != 0) || dir < 0 || (d.containsKey("on_finish") && end < 0))
        return false;
    s.layout = Layout(layout);
    s.dir = Direction(dir);
    int duration = 0;
    if (mode == Sunrise || mode == Sleep || mode == Sunset)
        duration = 1800;
    if (mode == SoftOn || mode == SoftOff)
        duration = 3;
    if (mode == Notification || mode == Success || mode == Error)
        duration = 4;
    if (mode == Pomodoro)
        duration = 1500;
    if (mode == Countdown)
        duration = 60;
    if (mode == Night || mode == Moon)
        s.brightness = 12;
    if (mode == Sunrise)
        s.brightness = 255;
    if (mode == Reading)
        s.color = 0xFFCE8B;
    if (mode == Focus)
        s.color = 0xDCEBFF;
    if (mode == Night)
        s.color = 0xFF5804;
    if (mode == Moon)
        s.color = 0x749AFF;
    for (auto k : {"speed", "intensity", "brightness", "duration_s", "transition_s"}) {
        if (d.containsKey(k) &&
            (!d[k].is<unsigned>() || d[k].as<unsigned>() > (!strcmp(k, "duration_s")     ? 86400u
                                                            : !strcmp(k, "transition_s") ? 600u
                                                                                         : 100u)))
            return false;
    }
    s.speed = d["speed"] | 50;
    s.intensity = d["intensity"] | 70;
    if (d.containsKey("brightness"))
        s.brightness = (d["brightness"].as<int>() * 255 + 50) / 100;
    if (d.containsKey("color") && !rgb(d["color"], s.color))
        return false;
    if (d.containsKey("color_secondary") && !rgb(d["color_secondary"], s.secondary))
        return false;
    if (mode == Sequence) {
        JsonArray a = d["keyframes"].as<JsonArray>();
        if (a.size() < 2 || a.size() > MAX_KEYS)
            return false;
        for (size_t ix = 0; ix < a.size(); ix++) {
            JsonArray row = a[ix].as<JsonArray>();
            if (row.size() != 3 || !row[0].is<unsigned>() || row[0].as<unsigned>() > 86400 ||
                !row[2].is<unsigned>() || row[2].as<unsigned>() > 100)
                return false;
            Key &k = s.keys[s.count];
            k.ms = row[0].as<unsigned>() * 1000;
            k.level = row[2].as<unsigned>();
            if (!rgb(row[1], k.color) || (s.count ? k.ms <= s.keys[s.count - 1].ms : k.ms != 0))
                return false;
            ++s.count;
        }
        duration = s.keys[s.count - 1].ms / 1000;
        if ((d["duration_s"] | duration) != duration)
            return false;
    } else if (d.containsKey("keyframes"))
        return false;
    int seconds = d["duration_s"] | duration;
    if (!seconds && (duration || end >= 0))
        return false;
    s.duration = seconds * 1000u;
    s.transition = (d["transition_s"] | 0) * 1000u;
    if (s.duration && s.transition > s.duration)
        return false;
    if (dark && end >= 0 && end != Stop)
        return false;
    if (end < 0) {
        if (dark || mode == Countdown || mode == Pomodoro)
            end = Stop;
        else if (mode == Success || mode == Error || mode == Notification)
            end = Restore;
        else if (mode == Sunrise || mode == SoftOn || mode == Sequence || !seconds)
            end = Hold;
        else
            end = Stop;
    }
    s.finish = Finish(end);
    return true;
}
} // namespace led
