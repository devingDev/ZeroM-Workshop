// MekaSuit powers that need no charge and no full set (EU 1.84), rules in suit.h.
// MobEffect pointers lie in a row by effect number: 11 and 12 are read by GoldenAppleItem::addEatEffect
// 0x811E0F0A, 25 (levitation) by ServerPlayer::addEffect 0x8184C892. MobEffectInstance is 0x14 bytes:
// effect, ticks +4, level +8, ambient +0xD, particles +0xF. The player owns it after addEffect.
// Entity +0x1D8 is the step height Entity::move uses, 1.0 for an Enderman.
namespace suit {
static constexpr uint32_t EFFECTS = 0x81DA6410 - 10 * 4, EFFECT_CTOR = 0x81302198;
static constexpr int P_CLEAR_FIRE = 26, P_GET_EFFECT = 282, P_ADD_EFFECT = 283, P_REMOVE_EFFECT = 288, STEP = 0x1D8;
static const struct { Piece piece; int number; const char *service, *name; } POWERS[] = {
    {HELMET, 16, "extras.suitVision.v1", "night vision"},
    {BODY, 12, nullptr, "fire resistance"},
    {LEGGINGS, 1, "extras.suitSpeed.v1", "speed"},
};
enum { COUNT = sizeof POWERS / sizeof *POWERS };
struct Wearer { void *player; bool ours[COUNT]; };
static Wearer wearers[8];
static float serverStep, localStep;

static bool on(const char *service)     // without Extras everything works
{
    const bool *setting = service ? static_cast<const bool *>(zm->getService(service)) : nullptr;
    return !setting || __atomic_load_n(setting,__ATOMIC_RELAXED);
}
static void step(void *player, float &normal, bool wanted)
{
    if (!player) return;
    float &now = field<float>(player,STEP);
    const float next = stride(normal,now,wanted,static_cast<Player *>(player)->isSneaking());
    if (now != next) now = next;
}
static void forget(void *player)
{
    for (auto &w : wearers) if (w.player == player) w = {};
}

static void tick(ServerPlayer *sp, bool alive)
{
    void *inv = field<void *>(sp,flight::INVENTORY);
    const bool ready = alive && inv && vslot<int (*)(void *)>(inv,C_GET_SIZE)(inv) >= 40;
    if (sp == zm->Server) {     // both sides move the player, so both need the same step
        const bool boots = ready && flight::worn(inv,BOOTS) && on("extras.suitSpeed.v1");
        step(sp,serverStep,boots);
        step(zm->Player,localStep,boots);
    }
    if (!ready) return;
    Wearer *w = nullptr;
    for (auto &c : wearers) if (c.player == sp) w = &c;
    if (!w) for (auto &c : wearers) if (!c.player) { w = &c; w->player = sp; break; }
    if (!w) return;
    for (int i = 0; i < COUNT; ++i) {
        const auto &power = POWERS[i];
        const bool wanted = flight::worn(inv,power.piece) && on(power.service);
        if (!wanted && !w->ours[i]) continue;
        void *kind = *static_cast<void **>(gameData(EFFECTS + power.number * 4));
        if (!kind) continue;
        void *has = vslot<void *(*)(void *, void *)>(sp,P_GET_EFFECT)(sp,kind);
        const Effect now = {has != nullptr, has ? field<int>(has,4) : 0, has ? field<int>(has,8) : 0,
                            has && field<uint8_t>(has,0xD)};
        const bool before = w->ours[i];
        const Action action = effect(w->ours[i],wanted,now);
        if (action == GIVE) {
            void *fresh = gameNew(0x14);
            if (!fresh) continue;
            gameFn<void (*)(void *, void *, int, int, int, int)>(EFFECT_CTOR)(fresh,kind,LONG,0,true,false);
            SharedPtr nobody = {};
            vslot<void (*)(void *, void *, SharedPtr *)>(sp,P_ADD_EFFECT)(sp,fresh,&nobody);
        } else if (action == TAKE) {
            vslot<void (*)(void *, void *)>(sp,P_REMOVE_EFFECT)(sp,kind);
        }
        if (before != w->ours[i]) LOG("suit: %s %s",power.name,w->ours[i] ? "on" : "off");
        if (power.piece == BODY && wanted) vslot<void (*)(void *)>(sp,P_CLEAR_FIRE)(sp);   // no flames on the screen
    }
}
} // namespace suit
