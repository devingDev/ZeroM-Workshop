// The number in "slot_12", with the result of sscanf(text, "slot_%d", out) (container_slots.cpp, tests/slot_name.cpp).
#pragma once
namespace slot_name {
inline int number(const char *t, int *out)
{
    const char *want = "slot_";
    for (; *want; ++want, ++t) {
        if (!*t) return -1;                         // the end before anything was read: EOF
        if (*t != *want) return 0;
    }
    while (*t == ' ' || (*t >= '\t' && *t <= '\r')) ++t;
    if (!*t) return -1;
    const bool minus = *t == '-';
    if (*t == '-' || *t == '+') ++t;
    if (*t < '0' || *t > '9') return 0;
    unsigned n = 0;
    for (; *t >= '0' && *t <= '9'; ++t) n = n * 10 + unsigned(*t - '0');
    *out = minus ? -int(n) : int(n);
    return 1;
}
} // namespace slot_name
