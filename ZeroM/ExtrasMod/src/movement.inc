// EU 1.84 (50974E2C), local player only. Keep the native hunger, blindness,
// item use, forward threshold, collision and flight logic in charge.
namespace movement {
using zitems::field;
static constexpr uint32_t LOCAL_AI_STEP = 0x817E91A4;
static constexpr int ON_GROUND = 0x15C, FLYING = 0x729;
static constexpr int SPRINT_DELAY = 0x900, SPRINT_RETURNED = 0x904;
static constexpr int AUTO_JUMP = 0x949, JUMP_DELAY = 0x94C;
static void *stepRef;
static void afterStep(Player *player);   // main.cpp

static void aiStep(Player *player)
{
    if (!player || zm->Player != player || !zm->Server)
        return ZEROM_NEXT(aiStep, stepRef, player);

    // The game copies its profile choice here in sendPosition. Scope our
    // choice to this step so switching packs never changes the profile.
    uint8_t &jump = field<uint8_t>(player, AUTO_JUMP);
    const uint8_t savedJump = jump;
    const bool walking = !field<uint8_t>(player, FLYING) && !player->isPassenger();
    jump = walking && featureEnabled(F_JUMP);
    if (!jump && field<int>(player, JUMP_DELAY) > 0)
        field<int>(player, JUMP_DELAY) = 0;  // cancel only a pending automatic step

    // Prime the native double-tap window for a single input sample. The
    // engine decrements it first, then checks for a fresh crossing of 0.8.
    // Partial tilt still walks. Releasing the stick still ends a sprint.
    int &delay = field<int>(player, SPRINT_DELAY);
    uint8_t &returned = field<uint8_t>(player, SPRINT_RETURNED);
    const int savedDelay = delay;
    const uint8_t savedReturn = returned;
    const bool prime = walking && featureEnabled(F_SPRINT) && field<uint8_t>(player, ON_GROUND) &&
                       !player->isSprinting() && !player->isInWater() && !player->isSneaking() &&
                       !player->isUsingItem();
    if (prime) {
        delay = 2;
        returned = 1;
    }
    ZEROM_NEXT(aiStep, stepRef, player);
    jump = savedJump;
    if (prime && delay == 1) {
        // This step did not use the assist. Do not leave a synthetic tap
        // behind when the player turns the option off or leaves the ground.
        delay = savedDelay > 0 ? savedDelay - 1 : 0;
        returned = savedReturn;
    }
    afterStep(player);
}

static bool install()
{
    stepRef = zm->hookGameFunction(LOCAL_AI_STEP, reinterpret_cast<const void *>(aiStep));
    return stepRef != nullptr;
}
} // namespace movement
