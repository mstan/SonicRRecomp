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

static Sh2StepResult test_clipped_x(Sh2Context *context)
{
    const uint32_t *r = context->state.r;
    const uint32_t bottom = r[9];
    /* The clipping jump table also handles vertices above and below the
       viewport. Keep its original classification for those intersections. */
    const bool horizontal_only = r[1] < bottom && r[10] < bottom && r[3] < bottom && r[12] < bottom;
    return compare_projected_x(context, horizontal_only ? saturn_sh2_wide_margin(context) : 0);
}

/* MK-81800 V1.000 compares scaled depth with |camera X| minus a bounding
 * radius in the terrain and trackside lists, before projecting vertices. */
static const Sh2NativeEntry widescreen_entries[] = {
    {0x060041d2, 0x3347, test_track_sector},
    {0x060043c6, 0x3202, test_projected_x},
    {0x060043ca, 0x3b02, test_projected_x},
    {0x060043ce, 0x3d02, test_projected_x},
    {0x060043d2, 0x3e02, test_projected_x},
    {0x060044aa, 0x3b02, test_projected_x},
    {0x060044ae, 0x3d02, test_projected_x},
    {0x060044b2, 0x3e02, test_projected_x},
    {0x0600453a, 0x3282, test_clipped_x},
    {0x06004544, 0x3b82, test_clipped_x},
    {0x0600454e, 0x3e82, test_clipped_x},
    {0x06004558, 0x3d82, test_clipped_x},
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
