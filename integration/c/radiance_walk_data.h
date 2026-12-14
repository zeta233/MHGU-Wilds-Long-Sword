#ifndef RADIANCE_WALK_DATA_H
#define RADIANCE_WALK_DATA_H
enum {
    RADIANCE_WALK_SLOT=79, RADIANCE_HOLD_SLOT=230, RADIANCE_HOLD_FRAME=86,
    RADIANCE_STRIDE_FRAMES=68
};
/* The shipped entry clip is authored over 80 frames but the stance opens after
 * 48 samples, so GU plays the sheathe at 80/48. The composite walk clip keeps
 * the same entry pacing, and its entry-region leg cycle is pre-stretched by the
 * inverse so ground contact still advances one gait frame per sample. */
#define RADIANCE_ENTRY_SPEED (80.f/48.f)
#endif
