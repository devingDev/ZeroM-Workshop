// Machines side by side: what is handed on, and what must never be.
namespace neighbours {
static void check()
{
    assert(mayGive(M_CLOCHE,FACE_AUTO,false) && mayTake(M_CLOCHE,M_CRUSH,FACE_AUTO,FACE_AUTO));       // tomatoes
    assert(mayGive(M_CRUSH,FACE_AUTO,true) && mayTake(M_CRUSH,M_BIO,FACE_AUTO,FACE_AUTO));            // Bio Fuel
    assert(!mayGive(M_CRUSH,FACE_AUTO,false) && !mayGive(M_SMELT,FACE_AUTO,false));                  // dust and ingots stay
    assert(!mayTake(M_CLOCHE,M_SMELT,FACE_AUTO,FACE_AUTO) && !mayTake(M_CRUSH,M_CRUSH,FACE_AUTO,FACE_AUTO));
    for (int side = 0; side < FACE_COUNT; ++side) {
        assert(mayGive(M_SMELT,side,false) == (side == FACE_OUTPUT));
        assert(mayGive(M_CLOCHE,side,false) == (side == FACE_OUTPUT || side == FACE_AUTO));
        assert(mayTake(M_CLOCHE,M_CRUSH,side,FACE_AUTO) == (side == FACE_INPUT || side == FACE_AUTO));
    }
    assert(mayTake(M_ENRICH,M_SMELT,FACE_AUTO,FACE_OUTPUT));
    for (int t = 0; t < NUM_MACHINES; ++t) if (isFactory(t)) assert(!mayTake(M_ENRICH,t,FACE_INPUT,FACE_OUTPUT));
    assert(stored(PIPE_ITEMS) && !stored(PIPE_ITEMS | PIPE_NO_PUSH) && !stored(PIPE_RF));
    assert(amount(3,0,64) == 3 && amount(10,60,64) == 4 && amount(5,64,64) == 0 && amount(5,70,64) == 0);
    std::puts("PASS  machines side by side");
}
}
