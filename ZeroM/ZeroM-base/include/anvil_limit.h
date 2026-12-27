#ifndef ANVIL_LIMIT_H
#define ANVIL_LIMIT_H
#ifdef __cplusplus
extern "C" {
#endif
/* The game computes 2n + 1 from the last value. Stay far from an overflow. */
enum { ANVIL_PRIOR_WORK = 1023 };
static inline int anvil_prior_work(int cost)
{
    return cost > ANVIL_PRIOR_WORK || cost < 0 ? ANVIL_PRIOR_WORK : cost;
}
void anvil_limit_hooks(void);
#ifdef __cplusplus
}
#endif
#endif
