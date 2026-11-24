#ifndef SONIC_R_WIDESCREEN_FUNCTIONS_H
#define SONIC_R_WIDESCREEN_FUNCTIONS_H

#include "saturnllr/machine.h"
#include "widescreen_sites.h"

bool sonic_r_function_span_outside(const Sh2FunctionContext *context, const uint32_t r[16], bool inclusive);
bool sonic_r_function_fog_palette(const Sh2FunctionContext *context, uint32_t control_address);
uint32_t sonic_r_function_track_target(const Sh2FunctionContext *context, const uint32_t r[16]);

/* The first-read emitter supplies literal guest sites and opcodes. Each
   switch disappears at compilation, including in the standard aspect. */
#define SONIC_R_COMPARE_frustum() saturn_function_wide_frustum(context, (int32_t)regs.r[rn], (int32_t)regs.r[rm])
#define SONIC_R_COMPARE_item_frustum() sonic_r_item_in_view((int32_t)regs.r[rn], (int32_t)regs.r[rm], \
                                                            (int32_t)regs.r[0], saturn_function_wide_margin(context))
#define SONIC_R_COMPARE_item_range() ((int32_t)regs.r[rm] <= SONIC_R_LAST_ITEM_DEPTH)
#define SONIC_R_COMPARE_fog_palette() (regs.r[rn] > regs.r[rm] && (regs.r[rn] <= regs.r[8] || \
                                                                sonic_r_function_fog_palette(context, regs.r[5] - 2)))
#define SONIC_R_COMPARE_projected() sonic_r_wide_projected_x(regs.r[rn], regs.r[rm], \
                                                              saturn_function_wide_margin(context), \
                                                              (sonic_r_opcode & 15) == 2)
#define SONIC_R_COMPARE_span() sonic_r_function_span_outside(context, regs.r, true)
#define SONIC_R_COMPARE_model_span() sonic_r_function_span_outside(context, regs.r, false)
#define SONIC_R_FUNCTION_TEST(site, word, callback, kind) \
    case site: { \
        _Static_assert(sonic_r_site != site || sonic_r_opcode == word, "Unexpected Sonic R widescreen compare"); \
        sh2_op_t(context, SONIC_R_COMPARE_##kind()); \
        break; \
    }
#define SONIC_R_FUNCTION_SKIP_JUMP(pc, word)
#define SH2_BIND_COMPARE(pc, opcode, original) do { \
    enum { sonic_r_site = (pc), sonic_r_opcode = (opcode) }; \
    switch (sonic_r_site) { \
        SONIC_R_WIDE_SITES(SONIC_R_FUNCTION_TEST, SONIC_R_FUNCTION_SKIP_JUMP) \
        default: original; break; \
    } \
} while (0)

#define SH2_BIND_JUMP(pc, opcode, original) \
    ((void)sizeof(char[((pc) != SONIC_R_WIDE_JUMP_PC || (opcode) == SONIC_R_WIDE_JUMP_WORD) ? 1 : -1]), \
     (pc) == SONIC_R_WIDE_JUMP_PC ? sonic_r_function_track_target(context, regs.r) : (original))

#endif
