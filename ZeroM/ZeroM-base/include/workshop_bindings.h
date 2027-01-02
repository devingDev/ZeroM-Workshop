#pragma once
#include "native_slots.h"
#include "../../common/include/workshop_ids.h"
#define ZEROM_WORKSHOP_LOADER
#include "../../common/include/zerom_workshop_keys.h"
#undef ZEROM_WORKSHOP_LOADER

/* A closed permutation lets a mod see ordinary third-party items even
 * when their live numbers happen to equal private recipe symbols. Moving
 * one symbol changes only its currently paired value and the inverse. */
static inline void wsSwap(uint16_t *toGame, uint16_t *toSymbol,
                          unsigned symbol, unsigned number)
{
    uint16_t other = toSymbol[number], previous = toGame[symbol];
    toGame[other] = previous;
    toSymbol[previous] = other;
    toGame[symbol] = (uint16_t)number;
    toSymbol[number] = (uint16_t)symbol;
}

static inline int wsBind(WorkshopIds *ids, NativePlan *plan)
{
    for (unsigned i=0;i<WS_ITEM_RANGE;++i) ids->itemSymbols[i]=ids->items[i]=(uint16_t)i;
    for (unsigned i=0;i<WS_BLOCK_RANGE;++i) ids->blockSymbols[i]=ids->blocks[i]=(uint16_t)i;
    if (!plan) return 1;
    for (unsigned i=0;i<sizeof workshop_families/sizeof *workshop_families;++i) {
        const WorkshopSymbol *s=workshop_families+i;
        unsigned pos=*nativeSlot(plan,s->key);
        if (!pos) continue;
        const NativeRecord *r=plan->book.rows+pos-1;
        if (r->kind != ZEROM_NATIVE_FAMILY || !nativeFamilyNumber(s->symbol)) return 0;
        wsSwap(ids->blocks,ids->blockSymbols,s->symbol,r->number);
        wsSwap(ids->items,ids->itemSymbols,nativeCompanion(s->symbol),nativeCompanion(r->number));
    }
    for (unsigned i=0;i<sizeof workshop_items/sizeof *workshop_items;++i) {
        const WorkshopSymbol *s=workshop_items+i;
        unsigned pos=*nativeSlot(plan,s->key);
        if (!pos) continue;
        const NativeRecord *r=plan->book.rows+pos-1;
        if (r->kind != ZEROM_NATIVE_ITEM || s->symbol >= WS_ITEM_RANGE) return 0;
        wsSwap(ids->items,ids->itemSymbols,s->symbol,r->number);
    }
    return 1;
}
