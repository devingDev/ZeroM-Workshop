#pragma once
#include <stddef.h>
#include "workshop_recipes.h"

// A diagram shows one production cycle, even if the shopping list has to
// cover several. A slot's source is the 1-based supply row that highlights
// it. Outputs, stored infusion points and intermediates need no new items.
typedef struct WorkshopSlot {
    uint8_t item, count, source;
} WorkshopSlot;
typedef struct WorkshopPass {
    WorkshopSlot left, centre, right;
} WorkshopPass;
enum WorkshopResource {
    WS_NONE, WS_CARBON, WS_REDSTONE, WS_DIAMOND, WS_WATER,
    WS_HYDROGEN, WS_OXYGEN, WS_ETHYLENE
};
typedef struct WorkshopMeter {
    uint8_t kind, source;
    int16_t change; // consumed (< 0) or produced (> 0) per cycle
} WorkshopMeter;
typedef struct WorkshopMachine {
    const char *left, *centre, *right;
    WorkshopPass pass[2];
    WorkshopMeter meters[3];
    uint8_t powered;
} WorkshopMachine;

static inline const char *workshopResourceName(int kind)
{
    static const char *const names[] = {
        "", "Carbon", "Redstone", "Diamond", "Water", "Hydrogen", "Oxygen", "Ethylene"
    };
    return kind >= WS_NONE && kind <= WS_ETHYLENE ? names[kind] : "";
}

static inline WorkshopSlot workshopSlot(int item, int count, int source)
{
    WorkshopSlot result = {(uint8_t)item, (uint8_t)count, (uint8_t)source};
    return result;
}
static inline WorkshopSlot workshopInput(const WorkshopProcess *p, int source)
{
    const WorkshopSupply *s = &p->inputs[source-1];
    return workshopSlot(s->item, s->amount, source);
}
static inline WorkshopMeter workshopMeter(int kind, int source, int change)
{
    WorkshopMeter result = {(uint8_t)kind, (uint8_t)source, (int16_t)change};
    return result;
}
static inline WorkshopMeter workshopFluid(const WorkshopProcess *p, int kind, int source)
{
    return workshopMeter(kind,source,-(int)p->inputs[source-1].amount);
}

static inline WorkshopMachine workshopMachine(const WorkshopProcess *p)
{
    WorkshopMachine m = {"Filter","Input","Output",{{{0,0,0},{0,0,0},{0,0,0}}}, {{0,0,0}}, 1};
    WorkshopPass *first = &m.pass[0], *next = &m.pass[1];
    const int extra = p->layout.extra;
    first->centre = workshopInput(p,1);
    first->right = workshopSlot(p->product,p->yield,0);
    switch (p->layout.face) {
    case FACE_FUEL:
        m.left = "Fuel";
        break;
    case FACE_COKE:
        m.left = "Coke";
        m.powered = 0;
        if (extra) {
            // Bake the coal in the centre. Move that very coke to the left.
            next->right = first->right;
            next->left = first->right = workshopSlot(extra,1,0);
            next->centre = workshopInput(p,2);
        }
        break;
    case FACE_CARBON:
    case FACE_REDSTONE:
    case FACE_DIAMOND:
        m.left = "Infuse";
        first->left = workshopInput(p,2);
        if (extra) {
            // The same coke supplies both passes. Reinsert Enriched Iron.
            next->right = first->right;
            next->centre = first->right = workshopSlot(extra,1,0);
        }
        m.meters[0] = p->layout.face == FACE_CARBON ?
            workshopMeter(WS_CARBON,2,extra ? -20 : -10) : workshopMeter(WS_CARBON,0,0);
        m.meters[1] = p->layout.face == FACE_REDSTONE ?
            workshopMeter(WS_REDSTONE,2,-10 * first->left.count) : workshopMeter(WS_REDSTONE,0,0);
        m.meters[2] = p->layout.face == FACE_DIAMOND ?
            workshopMeter(WS_DIAMOND,2,-20) : workshopMeter(WS_DIAMOND,0,0);
        break;
    case FACE_FILTER:
        break;
    case FACE_HYDROGEN:
    case FACE_DISSOLVE:
        m.meters[0] = workshopFluid(p,WS_HYDROGEN,2);
        if (p->layout.face == FACE_DISSOLVE) m.meters[1] = workshopFluid(p,WS_OXYGEN,3);
        break;
    case FACE_OXYGEN:
        m.meters[0] = workshopFluid(p,WS_OXYGEN,2);
        break;
    case FACE_WASH:
        m.meters[0] = workshopFluid(p,WS_WATER,2);
        break;
    case FACE_CLOCHE:
        m.left = NULL;
        m.centre = "Plant";
        m.right = "Crop";
        m.meters[0] = workshopFluid(p,WS_WATER,2);
        break;
    case FACE_REACTION:
        m.centre = "Bio Fuel";
        m.right = "Substrate";
        // The real gauge order is water first. The list links hydrogen first.
        m.meters[0] = workshopFluid(p,WS_WATER,3);
        m.meters[1] = workshopFluid(p,WS_HYDROGEN,2);
        m.meters[2] = workshopMeter(WS_ETHYLENE,0,100);
        break;
    case FACE_SEPARATOR:
        // The two slots show one optional refill. Water is taken from the
        // tank (or a renewable source), not a whole bucket for each split.
        m.left = NULL;
        m.centre = "Water";
        m.right = "Bucket";
        first->centre = workshopSlot(extra,1,1);
        first->right = workshopSlot(p->layout.returnItem,1,0);
        m.meters[0] = workshopFluid(p,WS_WATER,1);
        m.meters[1] = workshopMeter(WS_HYDROGEN,0,2);
        m.meters[2] = workshopMeter(WS_OXYGEN,0,1);
        break;
    case FACE_REACTOR:
        m.left = "Water";
        m.centre = "Fuel";
        m.right = "Waste";
        first->left = workshopSlot(extra,1,2);
        m.meters[0] = workshopFluid(p,WS_WATER,2);
        break;
    case FACE_BARREL:
        m.left = NULL;
        m.centre = "Waste";
        m.right = "Core";
        m.powered = 0;
        break;
    }
    return m;
}
