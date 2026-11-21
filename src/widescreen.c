#include "saturnllr/machine.h"
#include "sh2_recomp/operations.h"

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
    return sh2_op_t(context, saturn_sh2_wide_frustum(context,
        (int32_t)context->state.r[6], (int32_t)context->state.r[11]));
}

static Sh2StepResult compare_projected_x(Sh2Context *context, unsigned margin)
{
    uint16_t word;
    const Sh2StepResult fetched = sh2_fetch16(context, &word);
    if (fetched != SH2_STEP_OK)
        return fetched;
    margin <<= 16;
    const uint32_t x = context->state.r[word >> 8 & 15] + margin;
    const uint32_t limit = context->state.r[word >> 4 & 15] + 2 * margin;
    /* The unsigned range test also rejects negative positions. Translating
       both endpoints admits the extra pixels without wrapping the left edge. */
    return sh2_op_t(context, (word & 15) == 2 ? x >= limit : x > limit);
}

static Sh2StepResult test_projected_x(Sh2Context *context)
{
    return compare_projected_x(context, saturn_sh2_wide_margin(context));
}

static Sh2StepResult reject_track_span(Sh2Context *context)
{
    const uint32_t *r = context->state.r;
    const int32_t extension = (int32_t)saturn_sh2_wide_margin(context) << 16;
    if (!extension)
        return sh2_op_t(context, r[14] >= r[0]);
    if (r[0] != (352u << 16))
        return compare_projected_x(context, (unsigned)extension >> 16);

    /* The other three X tests already missed. Opposite sides of the
       rectangle can still bound a polygon that crosses the whole viewport. */
    const int32_t right = (int32_t)r[0] + extension;
    const int32_t a = (int32_t)r[13], b = (int32_t)r[2], c = (int32_t)r[11], d = (int32_t)r[14];
    return sh2_op_t(context, (a < -extension && b < -extension && c < -extension && d < -extension) ||
                             (a >= right && b >= right && c >= right && d >= right));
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

static Sh2StepResult draw_wide_track_quad(Sh2Context *context)
{
    const uint32_t *r = context->state.r;
    const int32_t extension = (int32_t)saturn_sh2_wide_margin(context) << 16;
    /* 45ac emits the full quad. Other entries in this table reshape or
       drop it before VDP1 sees it. */
    const uint32_t target = extension && r[0] != 0x060045ac && wide_track_quad(r, extension) ?
                            0x060045ac : r[0];
    return sh2_op_branch(context, target, true, true, false);
}

/* MK-81800 V1.000 compares scaled depth with |camera X| minus a bounding
 * radius in the terrain and trackside lists, before projecting vertices. */
static const Sh2NativeEntry widescreen_entries[] = {
    {0x060041d2, 0x3347, test_track_sector},
    {0x060043c6, 0x3202, test_projected_x},
    {0x060043ca, 0x3b02, test_projected_x},
    {0x060043ce, 0x3d02, test_projected_x},
    {0x060043d2, 0x3e02, reject_track_span},
    {0x060044aa, 0x3b02, test_projected_x},
    {0x060044ae, 0x3d02, test_projected_x},
    {0x060044b2, 0x3e02, test_projected_x},
    {0x06004564, 0x402b, draw_wide_track_quad},
    {0x06004ba8, 0x36b7, test_trackside_object},
    {0x06005624, 0x3206, test_projected_x},
    {0x06005628, 0x3b06, test_projected_x},
    {0x0600562c, 0x3d06, test_projected_x},
    {0x06005630, 0x3e06, test_projected_x},
    {0x060056b2, 0x3b06, test_projected_x},
    {0x060056b6, 0x3d06, test_projected_x},
    {0x060056ba, 0x3e06, test_projected_x},
    {0x06005d58, 0x3357, test_track_model},
    {0x06005ece, 0x3206, test_projected_x},
    {0x06005ed2, 0x3b06, test_projected_x},
    {0x06005ed6, 0x3d06, test_projected_x},
    {0x06005eda, 0x3e06, test_projected_x},
    {0x06005f88, 0x3b06, test_projected_x},
    {0x06005f8c, 0x3d06, test_projected_x},
    {0x06005f90, 0x3e06, test_projected_x},
    {0x06006360, 0x3206, test_projected_x},
    {0x06006b08, 0x36b7, test_trackside_object},
    {0x06006ce6, 0x36b7, test_trackside_object},
    {0x06006f88, 0x36b7, test_trackside_object},
    {0x0600722e, 0x36b7, test_trackside_object},
    {0x060073d2, 0x36b7, test_trackside_object},
    {0x06007554, 0x36b7, test_trackside_object},
};

const Sh2Catalog sonic_r_widescreen_catalog = {
    .entries = widescreen_entries,
    .count = sizeof(widescreen_entries) / sizeof(widescreen_entries[0]),
};
