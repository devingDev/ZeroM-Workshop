#pragma once
// Pictures inside a page row, for every mod. A row's text may hold item pictures: people read those faster than names.
//   PICTURE  the item in full colour, the text after it is a plain count
//   LACKING  the same dimmed, the text after it is red: not enough of it
//   FAINT    only a colour: the text after it is grey, up to the next picture
// A picture is its mark and three characters, so no item number can look like a tab or an end. Rows with one are taller.
// A mod offers its own pictures through the service: a function of item number and aux that returns 16 x 16 RGBA or null.
// Numbers from 1900 to 1999 are never items. The Kitchen has its symbols there.
#include <stdint.h>
#define PAGE_PICTURES "zerom.pictures.v1"
enum { PAGE_PICTURE = 1, PAGE_LACKING = 2, PAGE_FAINT = 3, PAGE_WORK = 4 /* the fourth row of a station at work, see panelWork */, PAGE_TANK = 5 /* the ninth row of the Big Smeltery, see panelTank */, PAGE_PICTURE_BYTES = 4 };
typedef const uint8_t *(*PagePicture)(int id, int aux);
typedef void (*AddPagePictures)(PagePicture);
static inline char *pagePicture(char *out, int id, int aux, int lacking)       // the end, already closed with a zero
{
    unsigned code = (unsigned)(id & 2047) << 5 | (unsigned)(aux & 31);
    out[0] = lacking ? PAGE_LACKING : PAGE_PICTURE;
    out[1] = (char)(48 + (code >> 12));
    out[2] = (char)(48 + (code >> 6 & 63));
    out[3] = (char)(48 + (code & 63));
    out[4] = 0;
    return out + 4;
}
static inline unsigned pagePictureCode(const char *s) { return (unsigned)(s[1] - 48) << 12 | (unsigned)(s[2] - 48) << 6 | (unsigned)(s[3] - 48); }
