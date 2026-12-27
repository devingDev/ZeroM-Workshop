#pragma once
// What each MekaSuit piece does by itself. Pure rules, used by suit.inc and the PC tests.
// The helmet, bodyarmor and leggings use the game's own status effects.
namespace suit {
enum Piece { BOOTS, LEGGINGS, BODY, HELMET, PIECES };
enum { LONG = 440, RENEW = 240 };       // ticks. Night vision starts to flicker below 200
enum Action { LEAVE, GIVE, TAKE };

struct Effect { bool there; int ticks, level; bool ambient; };

// `ours` says whether we gave the effect that is on the player now. A potion or a beacon is never taken away.
static Action effect(bool &ours, bool wanted, const Effect &now)
{
    if (wanted) {
        if (now.there && (now.level > 0 || now.ticks > RENEW)) return LEAVE;
        ours = true;
        return GIVE;
    }
    const bool take = ours && now.there && now.ambient && now.level == 0 && now.ticks <= LONG;
    ours = false;
    return take ? TAKE : LEAVE;
}

// The height a player walks up without jumping. Sneaking keeps the game's own, to stay on an edge.
static float stride(float &normal, float now, bool wanted, bool sneaking)
{
    static const float FULL = 1.0f;
    if (now > 0.0f && now < FULL) normal = now;
    if (!(normal > 0.0f)) return now;
    return wanted && !sneaking ? FULL : normal;
}
} // namespace suit
