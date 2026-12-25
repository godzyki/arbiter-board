#include "pwm_guard.h"

void pwm_guard_init(pwm_guard_t *g, uint16_t t) { g->last_ms = 0; g->timeout_ms = t; g->fed = 0; }
void pwm_guard_feed(pwm_guard_t *g, uint32_t now) { g->last_ms = now; g->fed = 1; }
int  pwm_guard_ok(const pwm_guard_t *g, uint32_t now)
{
    return g->fed && (uint32_t)(now - g->last_ms) <= g->timeout_ms;
}
