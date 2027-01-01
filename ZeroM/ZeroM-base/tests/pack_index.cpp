// Exercise the same loader registry with a full table, independent of the game.
#include <cassert>
#include <cstdio>
#include "../include/pack_index.h"

int main() {
    PackIndex d{};
    static const ZeroMFixed base[] = {
        {"example_grid","Grid",254,254,10},
        {"example_pipe","Pipe",254,254,0},
        {"example_tool","Hammer",1401,0,0}
    };
    assert(!packRegisterGroup(&d,base,3));
    assert(packNativeItem(&d,254,0)==&base[1] && !packNativeItem(&d,254,1));
    assert(packNativeItem(&d,254,10)==base && !packNativeItem(&d,254,16));
    assert(packNativeItem(&d,1401,55)==&base[2] && !packNativeItem(&d,1401,-1));
    assert(!packKeyValid(nullptr) && !packKeyValid("") && !packKeyValid("1_bad") &&
           !packKeyValid("a:b") && !packKeyValid("abcdefghijklmnopqrstuvwxyz0") &&
           packKeyValid("abcdefghijklmnopqrstuvwxyz"));
    static const ZeroMFixed collisions[] = {
        {"example_tool","Other",1901,0,0}, {"other","Other",254,310,10},
        {"other","Other",1402,254,0}, {"other","Other",1401,310,1},
        {"other","Other",1402,0,1}, {"0","Other",1403,0,0}, {"missing",nullptr,1,0,0}
    };
    for (auto &bad : collisions) {
        ZeroMFixed trial[] = {{"temporary","Temp",1999,300,5},bad};
        assert(packRegisterGroup(&d,trial,2));
        assert(d.used==3 && !*packNamedSlot(&d,"temporary") && !packNativeItem(&d,1999,5));
        assert(!*packNumberSlot(d.states,300,5,1) && *packNamedSlot(&d,"example_grid")==base);
    }
    static ZeroMFixed group[PACK_NATIVE_LIMIT];
    static char names[PACK_NATIVE_LIMIT][24];
    for (int i=0; i<PACK_NATIVE_LIMIT-3; ++i) {
        std::snprintf(names[i],sizeof(names[i]),"kitchen_item_%d",i);
        group[i] = {names[i],"Piece",uint16_t(2000+i),0,0};
    }
    auto last = group[PACK_NATIVE_LIMIT-4];
    group[PACK_NATIVE_LIMIT-4]=group[13];
    assert(packRegisterGroup(&d,group,PACK_NATIVE_LIMIT-3));
    assert(d.used==3 && !*packNamedSlot(&d,names[13]));
    group[PACK_NATIVE_LIMIT-4]=last;
    assert(!packRegisterGroup(&d,group,PACK_NATIVE_LIMIT-3));
    for (int i=0; i<PACK_NATIVE_LIMIT-3; ++i) {
        assert(*packNamedSlot(&d,names[i])==group+i && packNativeItem(&d,2000+i,200)==group+i);
    }
    assert(packRegisterGroup(&d,group,1) && packRegisterGroup(&d,nullptr,0));
    std::puts("PASS  Named Workshop content, exact variants, rollback and capacity");
}
