#ifndef ENHANCED_SHEATHE_DATA_H
#define ENHANCED_SHEATHE_DATA_H
/* Frame 80 is where the inserted blade/scabbard tracks settle (the last ease ends
 * at 80) and it is the frame the pose rebind already uses when it re-enters the
 * boosted stance, so every re-entry has to start there - the radiance hold frame
 * 86 is the plain hold's, not this clip's. */
enum { ENHANCED_SHEATHE_SLOT=111, ENHANCED_SHEATHE_BLEND=12, ENHANCED_SHEATHE_FRAME=80 };
#endif
