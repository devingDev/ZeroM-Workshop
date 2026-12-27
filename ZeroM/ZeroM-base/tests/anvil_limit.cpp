// The number of earlier jobs an item remembers never overflows, however often it is repaired.
#include "../include/anvil_limit.h"
#include <assert.h>
#include <stdio.h>

int main()
{
    int cost = 0;
    for (int job = 1; job <= 100; ++job) {
        const int before = cost;
        cost = anvil_prior_work(2 * cost + 1);          // what AnvilMenu::createResult computes
        assert(cost > 0 && cost >= before && cost <= ANVIL_PRIOR_WORK);
        assert(job > 9 || cost == (1 << job) - 1);      // the prices of the first jobs stay the game's own
        assert(job < 6 || cost >= 40);                  // and never get cheap again
    }
    assert(anvil_prior_work(0) == 0 && anvil_prior_work(-5) == ANVIL_PRIOR_WORK);
    puts("anvil ok: 100 jobs on one item");
}
