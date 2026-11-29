#include <orbis/VideoOut.h>
#include <orbis/libkernel.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ps4-libc-locks.h"
#include "vulkan-flip.h"
#include "vulkan-player.h"

static void report(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
}

int videoInit(void) {
    ps4EnableLibcLocks();
    if (ed_vk_init()) return 1;
    report("Stormakt GPU init failed at %s (%d)", ed_vk_operation, ed_vk_error);
    return 0;
}

void videoPresent(const uint32_t *pixels) {
    if (!ed_vk_present(pixels, 400, 280, 126, 0, 1028, 720, NULL)) {
        report("Stormakt GPU frame failed at %s (%d)", ed_vk_operation, ed_vk_error);
        exit(1);
    }
}
