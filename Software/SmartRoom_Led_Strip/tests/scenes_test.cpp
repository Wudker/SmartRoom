#include "Scenes.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
using namespace led;
static Command decode(const char *body) {
    Command cmd;
    if (!parse(body, strlen(body), cmd)) {
        fprintf(stderr, "Rejected: %s\n", body);
        abort();
    }
    return cmd;
}
static void apply(Channel &s, Channel &b, const Command &cmd, uint32_t now) {
    if (cmd.targets & 1)
        s.start(cmd.scene, now);
    if (cmd.targets & 2)
        b.start(cmd.scene, now);
    s.frame(now);
    b.frame(now);
}
int main(int argc, char **argv) {
    Channel s(false), b(true);
    assert(!s.on && !b.on);
    auto sleepCmd = decode(R"({"target":"both","effect":"sleep","id":"abc"})");
    assert(sleepCmd.scene.duration == 1800000 && !strcmp(sleepCmd.id, "abc"));
    apply(s, b, sleepCmd, 0);
    assert(!s.on && !b.on);
    auto fire = decode(R"({"target":"bed","effect":"fire","brightness":70,"speed":40,"intensity":80})");
    apply(s, b, fire, 0);
    b.frame(3130);
    assert(b.on && !s.on && b.pixels[1] != b.pixels[8]);
    uint32_t first[20];
    memcpy(first, b.pixels, sizeof first);
    uint32_t start = 0xFFFFF000u;
    apply(s, b, sleepCmd, start);
    assert(!s.on && b.on && !memcmp(b.pixels, first, sizeof first));
    assert(b.left(start) == 1800);
    for (uint32_t dt = 0; dt < 1800000; dt += 25) {
        b.frame(start + dt);
        assert(b.on && b.pixels[1] != 0);
        for (int i = 0; i < 20; i++)
            assert((b.pixels[i] >> 16) <= (first[i] >> 16));
    }
    b.frame(start + 1800000u);
    assert(!b.on && b.left(start + 1800000u) == 0);
    for (auto px : b.pixels)
        assert(!px);
    auto morning = decode(R"({"target":"both","effect":"sunrise","duration_s":30})");
    apply(s, b, morning, 0);
    assert(s.on && b.on && !s.pixels[1] && !b.pixels[1]);
    uint32_t old = 0;
    for (uint32_t t = 25; t <= 30000; t += 25) {
        s.frame(t);
        b.frame(t);
        assert(b.pixels[0] == s.pixels[5] && b.pixels[0] >= old);
        old = b.pixels[0];
    }
    assert(old == 0xfff1d6 && b.frozen && s.frozen);
    apply(s, b, fire, 31000);
    assert(s.pixels[0] == old && b.active(31000) == Fire);
    auto notify = decode(R"({"target":"both","effect":"success","duration_s":1})");
    apply(s, b, notify, 32000);
    b.frame(33000);
    s.frame(33000);
    assert(b.active(33000) == Fire && s.frozen && s.pixels[0] == old);
    auto quick = decode(R"({"target":"both","effect":"sleep","duration_s":30})");
    apply(s, b, quick, 34000);
    b.power(false, 35000);
    b.frame(38000);
    s.frame(38000);
    assert(!b.on && s.on);
    s.frame(64000);
    assert(!s.on && !b.on);
    auto seq = decode(
        R"({"target":"shelf","effect":"sequence","brightness":100,"keyframes":[[0,"FF0000",100],[2,"#0000FF",100]]})");
    apply(s, b, seq, 0);
    assert(s.pixels[0] == 0xff0000);
    s.frame(1000);
    assert(s.pixels[0] == 0x800080);
    s.frame(2000);
    assert(s.pixels[0] == 255);
    auto mirror =
        decode(R"({"target":"both","brightness":100,"effect":"gradient","sync_mode":"mirror"})");
    apply(s, b, mirror, 0);
    assert(s.pixels[0] == b.pixels[19] && s.pixels[11] == b.pixels[0] && s.pixels[0] != s.pixels[11]);
    mirror.scene.layout = Combined;
    apply(s, b, mirror, 0);
    assert(s.pixels[0] == 0xffffff && b.pixels[19] == 0x0044ff && s.pixels[11] != b.pixels[0]);
    for (auto bad :
         {R"({"effect":"sleep"})", R"({"target":"both","effect":"bad"})",
          R"({"target":"all","effect":"sleep","duration_s":0})",
          R"({"target":"bed","effect":"sequence","keyframes":[[0,"000000",0],[0,"ffffff",100]]})",
          R"({"target":"bed","effect":"fire","brightness":101})",
          R"({"target":"shelf","effect":"solid","color":"#f00"})",
          R"({"target":"shelf","effect":"solid","duration_s":-1})",
          R"({"target":"shelf","effect":"sleep","on_finish":"loop"})"}) {
        Command tmp;
        assert(!parse(bad, strlen(bad), tmp));
    }
    for (int i = 0; i < ModeCount; i++) {
        if (i == Sequence)
            continue;
        char buf[192];
        snprintf(buf, sizeof buf, "{\"target\":\"both\",\"effect\":\"%s\",\"brightness\":80}", names[i]);
        auto cmd = decode(buf);
        assert(cmd.scene.mode == i);
        apply(s, b, cmd, 0);
        for (unsigned t = 0; t < 40000; t += 111) {
            s.frame(t);
            b.frame(t);
        }
    }
    for (int i = 1; i < argc; i++) {
        std::ifstream f(argv[i]);
        std::string body((std::istreambuf_iterator<char>(f)), {});
        auto cmd = decode(body.c_str());
        apply(s, b, cmd, 0);
    }
    printf("OK: %d modes, 30 min sleep (72000 frames), rollover, sync, validation, %d examples\n",
           ModeCount, argc - 1);
}
