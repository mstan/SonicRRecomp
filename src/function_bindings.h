#ifndef SONIC_R_FUNCTION_BINDINGS_H
#define SONIC_R_FUNCTION_BINDINGS_H

#include "widescreen_functions.h"

/* The HUD replacement writes 128 bytes over the font bank while the SCU
   transfers the preceding bank into VDP2. Publish the update as one copy. */
#define SH2_BIND_LINEAR_COPY(pc) do { \
    const Sh2FunctionRegisters *copy_state = &context->registers; \
    if ((pc) == 0x06008c04 && (copy_state->pr & ~0x20000000u) == 0x0602bd8e && \
        (copy_state->r[4] & ~0x20000000u) == 0x0600fa58 && \
        (copy_state->r[5] & ~0x20000000u) == 0x00200c40 && copy_state->r[6] == 128) { \
        Sh2FunctionResult copy_result; \
        if (saturn_function_linear_copy(context, &copy_result)) return copy_result; \
    } \
} while (0)

#endif
