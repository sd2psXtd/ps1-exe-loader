#include "platform.h"
#include "sio/sio.h"
#include "util/time.h"
void platform_init(void) {
    REG16(0xbf801074) = 0;
    REG32(0xbf8010f0) = 0;
    for (unsigned i = 0; i < 7; ++i) REG32(0xbf801088 + i * 16) = 0;
    REG16(0xbf801daa) = 0;
    util_time_init();
    sio_init();
}
