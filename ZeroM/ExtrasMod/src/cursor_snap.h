#pragma once
// Which slot a D-pad press goes to when the free pointer rests between slots.
// No game calls here. Up is negative y, as on the screen.
namespace cursor {
enum Tap { TAP_NONE, TAP_UP, TAP_DOWN, TAP_LEFT, TAP_RIGHT, TAP_NO_MOVE, TAP_CANCELLED };  // the game's m_tapState
struct Point { float x, y; };

struct Nearest {
    Point from;
    int tap;
    bool found, ahead;
    float cost;
    Point best;

    Nearest(Point p, int t) : from(p), tap(t), found(false), ahead(false), cost(0), best(p) {}

    // A slot in the direction pressed always wins. Going straight counts more
    // than being close, so Right from a gap stays in its own row.
    void offer(Point centre)
    {
        const float dx = centre.x - from.x, dy = centre.y - from.y;
        const float along = tap == TAP_UP ? -dy : tap == TAP_DOWN ? dy : tap == TAP_LEFT ? -dx : dx;
        const float across = tap == TAP_UP || tap == TAP_DOWN ? dx : dy, off = across < 0 ? -across : across;
        const bool front = along > 1.f && off <= 2 * along + 1.f;
        const float c = front ? along + 2 * off : dx * dx + dy * dy;
        if (found && (front != ahead ? !front : c >= cost)) return;
        found = true;
        ahead = front;
        cost = c;
        best = centre;
    }
};
inline bool isTap(int tap) { return tap >= TAP_UP && tap <= TAP_RIGHT; }
} // namespace cursor
