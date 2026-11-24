#include "saturnllr/machine.h"
#include "sh2_recomp/operations.h"
#include "widescreen_sites.h"
#ifdef SATURNLLR_FUNCTION_CPU
#include "widescreen_functions.h"
#endif

static bool vdp2_register_is(const SaturnMachine *machine, unsigned reg, uint16_t expected)
{
    uint16_t value;
    return saturn_machine_peek_vdp2_register(machine, reg, &value) && value == expected;
}

const SaturnWideHudLayout *sonic_r_wide_hud(const SaturnMachine *machine)
{
    static const SaturnWideHudLayout race = {.layer = 2, .count = 5, .regions = {
        {16, 8, 96, 24, -1},   /* Rings and ring count */
        {16, 40, 80, 160, -1}, /* Position portraits and labels */
        {16, 200, 64, 216, -1}, /* Tokens */
        {264, 8, 336, 56, 1},  /* Race and lap times */
        {248, 136, 344, 216, 1} /* Course map and markers */
    }};
    unsigned native_width;
    if (!saturn_machine_wide_margin(machine, &native_width) || native_width != 352 ||
        !vdp2_register_is(machine, 0x034, 0xc000) || !vdp2_register_is(machine, 0x048, 0x0101) ||
        !vdp2_register_is(machine, 0x090, 0) || !vdp2_register_is(machine, 0x092, 0))
        return NULL;

    /* The full-width race uses a fixed course map tile grid. The game blanks
       the RINGS label when it flashes, and timing text can change independently. */
    size_t bytes;
    const uint8_t *vram = saturn_machine_vdp2_vram(machine, &bytes);
    const unsigned map = 0x2000 + (17 * 64 + 31) * 2;
    static const uint8_t map_tiles[] = {0xd5, 0x80, 0xd5, 0x81, 0xd5, 0x82};
    if (bytes < map + sizeof(map_tiles))
        return NULL;
    for (unsigned i = 0; i < sizeof(map_tiles); ++i)
        if (vram[map + i] != map_tiles[i])
            return NULL;
    return &race;
}

static Sh2StepResult test_track_sector(Sh2Context *context)
{
    return sh2_op_t(context, saturn_sh2_wide_frustum(context,
        (int32_t)context->state.r[3], (int32_t)context->state.r[4]));
}

static Sh2StepResult test_track_model(Sh2Context *context)
{
    return sh2_op_t(context, saturn_sh2_wide_frustum(context,
        (int32_t)context->state.r[3], (int32_t)context->state.r[5]));
}

static Sh2StepResult test_trackside_object(Sh2Context *context)
{
    const uint32_t *r = context->state.r;
    return sh2_op_t(context, sonic_r_item_in_view(
        (int32_t)r[6], (int32_t)r[11], (int32_t)r[0], saturn_sh2_wide_margin(context)));
}

static Sh2StepResult test_racer(Sh2Context *context)
{
    return sh2_op_t(context, saturn_sh2_wide_frustum(context,
        (int32_t)context->state.r[10], (int32_t)context->state.r[0]));
}

static Sh2StepResult test_item_range(Sh2Context *context)
{
    return sh2_op_t(context, (int32_t)context->state.r[0] <= SONIC_R_LAST_ITEM_DEPTH);
}

static Sh2StepResult test_fog_palette(Sh2Context *context)
{
    const uint32_t *r = context->state.r;
    uint32_t control;
    if (r[3] <= r[8])
        return sh2_op_t(context, r[3] > r[11]);
    const Sh2BusResult result = context->bus.read(context->user, r[5] - 2, 2, &control);
    if (result != SH2_BUS_OK)
        return result == SH2_BUS_WAIT ? SH2_STEP_WAIT : SH2_STEP_BUS_FAULT;
    return sh2_op_t(context, !sonic_r_item_sprite(control));
}

static Sh2StepResult compare_projected_x(Sh2Context *context, unsigned margin)
{
    uint16_t word;
    const Sh2StepResult fetched = sh2_fetch16(context, &word);
    if (fetched != SH2_STEP_OK)
        return fetched;
    const uint32_t *r = context->state.r;
    return sh2_op_t(context, sonic_r_wide_projected_x(r[word >> 8 & 15], r[word >> 4 & 15], margin, (word & 15) == 2));
}

static Sh2StepResult test_projected_x(Sh2Context *context)
{
    return compare_projected_x(context, saturn_sh2_wide_margin(context));
}

static bool span_outside(const uint32_t r[16], unsigned margin, bool inclusive)
{
    if (!margin || r[0] != (352u << 16))
        return sonic_r_wide_projected_x(r[14], r[0], margin, inclusive);

    /* The other three X tests already missed. Opposite sides of the
       rectangle can still bound a polygon that crosses the whole viewport. */
    const int32_t extension = (int32_t)margin << 16;
    const int32_t right = (int32_t)r[0] + extension + !inclusive;
    const int32_t a = (int32_t)r[13], b = (int32_t)r[2], c = (int32_t)r[11], d = (int32_t)r[14];
    return (a < -extension && b < -extension && c < -extension && d < -extension) ||
           (a >= right && b >= right && c >= right && d >= right);
}

static Sh2StepResult reject_track_span(Sh2Context *context)
{
    return sh2_op_t(context, span_outside(context->state.r, saturn_sh2_wide_margin(context), true));
}

static Sh2StepResult reject_model_span(Sh2Context *context)
{
    return sh2_op_t(context, span_outside(context->state.r, saturn_sh2_wide_margin(context), false));
}

static bool wide_track_quad(const uint32_t r[16], int32_t extension)
{
    const int32_t x[] = {(int32_t)r[13], (int32_t)r[2], (int32_t)r[11], (int32_t)r[14]};
    const int32_t y[] = {(int32_t)r[12], (int32_t)r[1], (int32_t)r[10], (int32_t)r[3]};
    const int32_t width = (int32_t)r[8], height = (int32_t)r[9];
    if (width != (352 << 16) || height <= 0 || height > (256 << 16))
        return false;

    /* Reject wraparound and folded quads before handing the original
       projected points to VDP1's pixel clipper. Keep texture coordinates
       tied to those original points when the polygon crosses a margin. */
    const int32_t coordinate_limit = 1024 << 16;
    unsigned common_outcode = 15;
    bool reaches_margin = false;
    for (unsigned i = 0; i < 4; ++i) {
        if (x[i] < -coordinate_limit || x[i] >= coordinate_limit ||
            y[i] < -coordinate_limit || y[i] >= coordinate_limit)
            return false;
        const unsigned outcode = (x[i] < -extension ? 1u : 0u) | (x[i] >= width + extension ? 2u : 0u) |
                                 (y[i] < 0 ? 4u : 0u) | (y[i] >= height ? 8u : 0u);
        common_outcode &= outcode;
        reaches_margin |= x[i] < 0 || x[i] >= width;
    }
    if (!reaches_margin || common_outcode)
        return false;

    bool positive = false, negative = false;
    for (unsigned i = 0; i < 4; ++i) {
        const unsigned j = (i + 1) & 3, k = (i + 2) & 3;
        const int64_t turn = (int64_t)(x[j] - x[i]) * (y[k] - y[j]) -
                             (int64_t)(y[j] - y[i]) * (x[k] - x[j]);
        positive |= turn > 0;
        negative |= turn < 0;
    }
    return positive != negative;
}

static uint32_t track_quad_target(const uint32_t r[16], unsigned margin)
{
    const int32_t extension = (int32_t)margin << 16;
    /* 45ac emits the full quad. Other entries in this table reshape or
       drop it before VDP1 sees it. */
    return extension && r[0] != 0x060045ac && wide_track_quad(r, extension) ? 0x060045ac : r[0];
}

static Sh2StepResult draw_wide_track_quad(Sh2Context *context)
{
    return sh2_op_branch(context, track_quad_target(context->state.r, saturn_sh2_wide_margin(context)),
                        true, true, false);
}

#ifdef SATURNLLR_FUNCTION_CPU
bool sonic_r_function_fog_palette(const Sh2FunctionContext *context, uint32_t control_address)
{
    uint32_t control;
    return !sh2_function_mapped_read(context, control_address, 2, &control) || !sonic_r_item_sprite(control);
}

bool sonic_r_function_span_outside(const Sh2FunctionContext *context, const uint32_t r[16], bool inclusive)
{
    return span_outside(r, saturn_function_wide_margin(context), inclusive);
}

uint32_t sonic_r_function_track_target(const Sh2FunctionContext *context, const uint32_t r[16])
{
    return track_quad_target(r, saturn_function_wide_margin(context));
}
#endif

/* MK-81800 V1.000 compares scaled depth with |camera X| minus a bounding
 * radius in the terrain and trackside lists, before projecting vertices. */
static const Sh2NativeEntry widescreen_entries[] = {
#define SONIC_R_CATALOG_TEST(pc, word, callback, kind) {pc, word, callback},
#define SONIC_R_CATALOG_JUMP(pc, word) {pc, word, draw_wide_track_quad},
    SONIC_R_WIDE_SITES(SONIC_R_CATALOG_TEST, SONIC_R_CATALOG_JUMP)
#undef SONIC_R_CATALOG_TEST
#undef SONIC_R_CATALOG_JUMP
};

const Sh2Catalog sonic_r_widescreen_catalog = {
    .entries = widescreen_entries,
    .count = sizeof(widescreen_entries) / sizeof(widescreen_entries[0]),
};
