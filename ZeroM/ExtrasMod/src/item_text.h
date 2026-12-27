#pragma once
#include <stdint.h>

// What an item says about itself, cut into lines for its hover box. No game calls here.
// Whole sentences only, and no more than LINES lines: a long text stops at the last sentence that fits.
namespace itemText {
enum { WIDE = 36, LINES = 3 };

static int wordEnd(const uint16_t *s, int i) { while (s[i] && s[i] != ' ') ++i; return i; }

// Lines a text takes up to `end`.
static int linesOf(const uint16_t *s, int end)
{
    int lines = 0, used = 0;
    for (int i = 0; i < end;) {
        if (s[i] == ' ') { ++i; continue; }
        const int stop = wordEnd(s,i), n = stop - i;
        if (!lines || used + 1 + n > WIDE) { ++lines; used = n; }
        else used += 1 + n;
        i = stop;
    }
    return lines;
}
// Where the text shown ends. The first sentence is always shown.
static int shownEnd(const uint16_t *s)
{
    int best = 0;
    for (int i = 0; s[i]; ++i)
        if ((s[i] == '.' && (s[i+1] == ' ' || !s[i+1])) || !s[i+1]) {
            const int end = i + 1;
            if (best && linesOf(s,end) > LINES) break;
            best = end;
        }
    if (best > 1 && s[best-1] == '.' && s[best-2] != '.') {      // one sentence needs no full stop, like the names in the game
        bool more = false;
        for (int i = 0; i < best - 1; ++i) more |= s[i] == '.' && s[i+1] == ' ';
        if (!more) --best;
    }
    return best;
}
template<class Line> static int describe(const uint16_t *s, Line line)
{
    char out[128];
    const int end = s ? shownEnd(s) : 0;
    int used = 0, lines = 0;
    for (int i = 0; i < end;) {
        if (s[i] == ' ') { ++i; continue; }
        int stop = wordEnd(s,i);
        if (stop > end) stop = end;
        const int n = stop - i;
        if (used && used + 1 + n > WIDE) { out[used] = 0; line(out); ++lines; used = 0; }
        if (used) out[used++] = ' ';
        for (int k = i; k < stop && used < int(sizeof out) - 2; ++k) out[used++] = s[k] < 256 ? char(s[k]) : '?';
        i = stop;
    }
    if (used) { out[used] = 0; line(out); ++lines; }
    return lines;
}
} // namespace itemText
