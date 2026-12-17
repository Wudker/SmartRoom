#include "PressAngle.h"
#include <cassert>
#include <cstring>
#include <cstdio>

int main() {
    uint8_t angle = 90;
    char data[8];
    for (unsigned n = 0; n < 1000; ++n) {
        snprintf(data, sizeof data, "%u", n);
        const uint8_t previous = angle;
        const bool ok = parsePressAngle(reinterpret_cast<const uint8_t *>(data), strlen(data), angle);
        assert(ok == (n >= 41 && n <= 120));
        assert(ok ? angle == n : angle == previous);
    }
    const char *invalid[] = {"", "-1", "085", "1.5", "41 ", "+90", "90a", "2000"};
    for (auto v : invalid) assert(!parsePressAngle(reinterpret_cast<const uint8_t *>(v), strlen(v), angle));
    puts("Press angle tests OK");
}
