#ifndef RADIANCE_TIMER_H
#define RADIANCE_TIMER_H
#include "world_core.h"
#include "radiance_pursuit_data.h"

/* Reference `timer_frozen` = owns && stage~='follow_brake' && frozen(phase).
 * GU assigns RADIANCE_HOLD as soon as the entry starts, so without `ready` the
 * entry would freeze Boost although the reference phase 'entry' drains it. */
static inline unsigned w_radiance_stance_timer_frozen(unsigned holding,unsigned ready)
{
    return holding&&ready;
}
/* The follow-up freezes through handoff and run; its planted brake resumes the
 * count, matching the reference exclusion of stage 'follow_brake'. */
static inline unsigned w_radiance_chase_timer_frozen(unsigned chasing,unsigned brake)
{
    return chasing&&!brake;
}

/* The reference freezes Boost throughout followup cuts, including hit-stop.
 * Valor keeps its separate immediate-offset behaviour. */
static inline unsigned w_radiance_follow_timer_frozen(const WState *s,const WObservation *o,
    unsigned following,unsigned independent,unsigned valor_flash)
{
    const MLObservation *b=&o->base;
    return following&&independent&&!valor_flash&&!o->valor_style&&
        s->actor==b->actor&&s->epoch==b->epoch&&s->move==W_SMALL&&
        (s->slot==PURSUIT_FIRST_SLOT||s->slot==PURSUIT_SECOND_SLOT)&&
        o->alive&&o->drawn&&o->resources_ready&&o->state==16&&
        b->native_action==w_action(W_SMALL)&&b->motion==0x500+s->slot;
}
#endif
