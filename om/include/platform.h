// Own prototypes for the few Orbis calls used, to avoid header-name differences.
#pragma once
#include <stdint.h>
enum Btn : uint32_t {
    OPTIONS = 0x8, UP = 0x10, RIGHT = 0x20, DOWN = 0x40, LEFT = 0x80,
    L2 = 0x100, R2 = 0x200, L1 = 0x400, R1 = 0x800,
    TRIANGLE = 0x1000, CIRCLE = 0x2000, CROSS = 0x4000, SQUARE = 0x8000
};
