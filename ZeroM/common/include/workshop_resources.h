#pragma once
// Server-side status only. The physical tanks and the controller continue
// to own and serialize their individual balances.
#define WORKSHOP_RESOURCES_SERVICE "workshop.resources.v1"
struct WorkshopResources {
    int energyFE, water, hydrogen, oxygen, ethylene;
    int waterCapacity, gasCapacity, fluidTanks, gasTanks;
};
typedef int (*WorkshopResourceFn)(void *level, int x, int y, int z, WorkshopResources *out);
