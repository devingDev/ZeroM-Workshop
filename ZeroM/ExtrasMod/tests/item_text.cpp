// The hover texts of all our items: no line too wide, whole sentences, never empty.
#include <assert.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "../src/item_text.h"
using std::string;

static std::vector<string> show(const string &text)
{
    std::vector<uint16_t> wide(text.begin(),text.end());
    wide.push_back(0);
    std::vector<string> out;
    const int n = itemText::describe(wide.data(),[&](const char *line) { out.push_back(line); });
    assert(n == int(out.size()));
    return out;
}
int main()
{
    assert(show("").empty() && !itemText::describe(nullptr,[](const char *) {}));
    assert(show("Osmium.") == std::vector<string>{"Osmium"});
    assert(show("Keep it in your bag: you heal slowly") == std::vector<string>{"Keep it in your bag: you heal slowly"});
    const auto two = show("Jump high. No fall hurts.");
    assert(two.size() == 1 && two[0] == "Jump high. No fall hurts.");
    const auto cut = show("One sentence that is just long enough to fill a line and more. A second one that takes the rest of the room here. And a third one that has no room left.");
    assert(cut.size() == 3 || cut.size() == 2);
    for (auto &l : cut) assert(l.size() <= itemText::WIDE);
    assert(cut.back().back() != ',' && cut.back().find("third") == string::npos);
    const auto lone = show("This only sentence goes on and on and needs more than three lines, but the first sentence is always shown whole, whatever it takes");
    assert(lone.size() == 4);
    for (int seed = 1; seed < 20000; ++seed) {                  // any text: nothing lost inside, nothing too wide
        unsigned r = seed;
        string t;
        for (int w = 0; w < 1 + seed % 30; ++w) { r = r * 1103515245u + 12345; t += string(1 + (r >> 16) % 12,'a' + w % 26); t += (r >> 24) % 5 ? " " : ". "; }
        string joined;
        for (auto &l : show(t)) { assert(!l.empty() && l.size() <= itemText::WIDE && l[0] != ' '); joined += (joined.empty() ? "" : " ") + l; }
        assert(!joined.empty() && t.compare(0,joined.size(),joined) == 0);
    }
    printf("PASS  hover texts: whole sentences, at most %d letters a line and %d lines\n",int(itemText::WIDE),int(itemText::LINES));
}
