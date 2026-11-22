#ifndef SONIC_R_WIDESCREEN_SITES_H
#define SONIC_R_WIDESCREEN_SITES_H

#define SONIC_R_WIDE_JUMP_PC 0x06004564
#define SONIC_R_WIDE_JUMP_WORD 0x402b

#define SONIC_R_WIDE_SITES(bind, jump) \
    bind(0x060041d2, 0x3347, test_track_sector, frustum) \
    bind(0x060043c6, 0x3202, test_projected_x, projected) \
    bind(0x060043ca, 0x3b02, test_projected_x, projected) \
    bind(0x060043ce, 0x3d02, test_projected_x, projected) \
    bind(0x060043d2, 0x3e02, reject_track_span, span) \
    bind(0x060044aa, 0x3b02, test_projected_x, projected) \
    bind(0x060044ae, 0x3d02, test_projected_x, projected) \
    bind(0x060044b2, 0x3e02, test_projected_x, projected) \
    jump(SONIC_R_WIDE_JUMP_PC, SONIC_R_WIDE_JUMP_WORD) \
    bind(0x06004ba8, 0x36b7, test_trackside_object, frustum) \
    bind(0x06005624, 0x3206, test_projected_x, projected) \
    bind(0x06005628, 0x3b06, test_projected_x, projected) \
    bind(0x0600562c, 0x3d06, test_projected_x, projected) \
    bind(0x06005630, 0x3e06, test_projected_x, projected) \
    bind(0x060056b2, 0x3b06, test_projected_x, projected) \
    bind(0x060056b6, 0x3d06, test_projected_x, projected) \
    bind(0x060056ba, 0x3e06, test_projected_x, projected) \
    bind(0x06005d58, 0x3357, test_track_model, frustum) \
    bind(0x06005ece, 0x3206, test_projected_x, projected) \
    bind(0x06005ed2, 0x3b06, test_projected_x, projected) \
    bind(0x06005ed6, 0x3d06, test_projected_x, projected) \
    bind(0x06005eda, 0x3e06, test_projected_x, projected) \
    bind(0x06005f88, 0x3b06, test_projected_x, projected) \
    bind(0x06005f8c, 0x3d06, test_projected_x, projected) \
    bind(0x06005f90, 0x3e06, test_projected_x, projected) \
    bind(0x06006360, 0x3206, test_projected_x, projected) \
    bind(0x06006b08, 0x36b7, test_trackside_object, frustum) \
    bind(0x06006ce6, 0x36b7, test_trackside_object, frustum) \
    bind(0x06006f88, 0x36b7, test_trackside_object, frustum) \
    bind(0x0600722e, 0x36b7, test_trackside_object, frustum) \
    bind(0x060073d2, 0x36b7, test_trackside_object, frustum) \
    bind(0x06007554, 0x36b7, test_trackside_object, frustum)

static inline bool sonic_r_wide_projected_x(uint32_t x, uint32_t limit, unsigned margin, bool inclusive)
{
    margin <<= 16;
    /* Translate the signed left edge into an unsigned range test. */
    x += margin;
    limit += 2 * margin;
    return inclusive ? x >= limit : x > limit;
}

#endif
