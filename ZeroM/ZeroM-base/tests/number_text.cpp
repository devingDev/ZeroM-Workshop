// Numbers written directly must read as the standard library writes them.
#include "../include/number_text.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

int main()
{
    int count = 0;
    for (int v = 0; v <= number_text::MOST; v += v < 200000 ? 1 : 37, ++count) {
        number_text::WideString s;
        std::memset(&s, 0xA5, sizeof s);
        number_text::write(&s, v);
        const std::string want = std::to_string(v);
        assert(number_text::fits(v) && s.length == want.size() && s.room == 7 && s.unused == 0xA5A5A5A5u && !s.text[s.length]);
        for (size_t i = 0; i < want.size(); ++i) assert(s.text[i] == want[i]);
    }
    number_text::WideString s;
    number_text::write(&s, number_text::MOST);
    assert(s.length == 7 && s.text[6] == '9');
    assert(!number_text::fits(-1) && !number_text::fits(10000000) && !number_text::fits(-2147483647 - 1));
    std::printf("Numbers: %d texts as the standard library writes them\n", count);
}
