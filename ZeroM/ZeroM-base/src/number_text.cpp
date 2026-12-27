// Numbers to text without a text stream (EU 1.84).
// 0x8196B0E0 (wstring *out, int) builds a std::wostringstream with its locale for every number: 44 us. The count on an
// item is drawn that way in every frame, so a full bag spent 1.3 ms on it. 143 places in the game use the function.
// Numbers from 0 to 9,999,999 are written directly. All others still go through the game's code.
extern "C" {
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include "hooks.h"
#include "number_text_api.h"
}
#include "number_text.h"

namespace {
using number_text::WideString;
tai_hook_ref_t *ref;
volatile bool off;
extern "C" void numberHook(WideString *out, int v)
{
    if (off || !number_text::fits(v)) TAI_NEXT(numberHook, *ref, out, v);
    else number_text::write(out, v);
}
} // namespace

extern "C" void number_text_hooks(void) { ref = add_taiHookFunctionOffset(0x0096B0E0, (const void *)numberHook); }
extern "C" int number_text_command(const char *arg, char *out, int cap)
{
    if (!sceClibStrcmp(arg, "on") || !sceClibStrcmp(arg, "off")) {
        off = arg[1] == 'f';
        return sceClibSnprintf(out, cap, "numbers %s", arg);
    }
    if (sceClibStrcmp(arg, "check")) return -1;
    unsigned wrong = 0, count = 0, game = 0, own = 0;
    for (int v = 0; v >= 0 && v <= number_text::MOST; v += v < 1200 ? 1 : v / 9) {
        for (int k = -1; k <= 1; ++k) {
            const int n = v + k;
            if (!number_text::fits(n)) continue;
            WideString a, b;
            const unsigned t0 = sceKernelGetProcessTimeLow();
            TAI_NEXT(numberHook, *ref, &a, n);
            const unsigned t1 = sceKernelGetProcessTimeLow();
            number_text::write(&b, n);
            own += sceKernelGetProcessTimeLow() - t1;
            game += t1 - t0;
            ++count;
            wrong += a.length != b.length || a.room != b.room || sceClibMemcmp(a.text, b.text, 2 * (b.length + 1));
        }
    }
    return sceClibSnprintf(out, cap, "numbers check: %u of %u differ from the game's text, %u ns each instead of %u", wrong,
                           count, own * 1000 / count, game * 1000 / count);
}
