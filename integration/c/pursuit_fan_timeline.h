#ifndef PURSUIT_FAN_TIMELINE_H
#define PURSUIT_FAN_TIMELINE_H
/* Action-local frames, not wall seconds. The hit spark has its own clock. */
typedef struct { float opacity, near_radius, far_radius, width; } PursuitFanPose;
static inline PursuitFanPose pursuit_fan_pose(float frame)
{
    static const float keys[6]={.65f,2.6f,5.45f,7.8f,9.70f,11.30f};
    static const PursuitFanPose poses[6]={
        {0.f,6.f,47.f,.64f},
        {1.f,8.f,59.f,.91f},
        {1.f,12.f,68.f,1.f},
        {.65f,15.f,75.f,.90f},
        {.24f,18.f,78.f,.68f},
        {0.f,20.f,81.f,.50f}
    };
    PursuitFanPose off={0.f,6.f,47.f,0.f};
    if (!(frame>=keys[0] && frame<keys[5])) return off;
    unsigned i=0;
    while (i+1<5 && frame>=keys[i+1]) ++i;
    float t=(frame-keys[i])/(keys[i+1]-keys[i]);
    float ease=t*t*(3.f-2.f*t);
    PursuitFanPose a=poses[i], b=poses[i+1];
    PursuitFanPose out={
       a.opacity+(b.opacity-a.opacity)*ease,
       a.near_radius+(b.near_radius-a.near_radius)*t,
       a.far_radius+(b.far_radius-a.far_radius)*t,
       a.width+(b.width-a.width)*ease
    };
    return out;
}
#endif