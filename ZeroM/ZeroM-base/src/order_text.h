#pragma once
// What storage says about an order, on the recipe card and under the block in
// view. No game calls. The tones have the values of BlockTone.
#include <string.h>
#include "../../common/include/workshop_recipes.h"
enum { JOB_LINE = 96 };
enum { SAY_NONE, SAY_INFO, SAY_GOOD, SAY_WAIT };

static void jobAdd(char *out, const char *text)
{
    size_t n = strlen(out), k = strlen(text);
    if (n + k < JOB_LINE) memcpy(out+n,text,k+1);
}
// How the order for a card is doing, in a few words. Returns a tone.
static int orderSay(const WorkshopRecipes *data, uint32_t order, char *out)
{
    int item = orderItem(order), n = orderCount(order);
    const char *name = item > 0 && item < data->itemCount ? workshopItemTitle(&data->items[item]) : NULL;
    out[0] = 0;
    switch (order & 15) {
    case ORDER_CHECK: jobAdd(out,"Asking the machines..."); return SAY_INFO;
    case ORDER_MAKING: case ORDER_NEEDS: {
        int making = (order & 15) == ORDER_MAKING;
        jobAdd(out,making ? "Making " : "Bring ");
        if (!name) jobAdd(out,making ? "the parts" : "more parts");
        else {
            char text[6];
            int k = 5;
            text[k] = 0;
            text[--k] = ' ';
            for (; k && n; n /= 10) text[--k] = (char)('0' + n%10);
            jobAdd(out,text+k);
            jobAdd(out,name);
        }
        return making ? SAY_INFO : SAY_WAIT;
    }
    case ORDER_MACHINE: jobAdd(out,"Connect: "); jobAdd(out,name ? name : "a machine"); return SAY_WAIT;
    case ORDER_STUCK:
        jobAdd(out,name ? name : "Machine");
        jobAdd(out,": ");
        jobAdd(out,data->bench && data->bench->status ? data->bench->status(n) : "paused");
        return SAY_WAIT;
    case ORDER_FULL: jobAdd(out,"Storage is full"); return SAY_WAIT;
    case ORDER_AWAY: jobAdd(out,"Storage is out of reach"); return SAY_WAIT;
    case ORDER_READY: jobAdd(out,"All parts are ready"); return SAY_GOOD;
    default: return SAY_NONE;
    }
}
