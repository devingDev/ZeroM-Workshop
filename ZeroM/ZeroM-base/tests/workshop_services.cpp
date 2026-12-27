// Exercise the loader's service index, including the original pack
// registration order. No SDK or Minecraft files required.
#include "../include/service_table.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

static const char *const names[] = {
    "zerom.panel.v1", "zerom.blockName.v1", "zerom.staticIcon.v1",
    "pipez.storage", "pipez.leave.v1", "pipez.recipeIcon.v1", "zerom.pipefaces.v1",
    "workshop.journal.v1", "workshop.book.v2", "workshop.recipes.v6",
    "workshop.notices.v2", "workshop.storage.v1", "workshop.flight.v1",
    "workshop.leave.v1", "workshop.flightTick.v1", "workshop.discover.v1"
};

static void pack()
{
    ServiceTable table = {};
    int values[32] = {};
    int comparisons = 0, linear = 0;
    for (int i = 0; i < 16; ++i) {
        std::string transient(names[i]);
        assert(!serviceSet(&table,transient.c_str(),values+i));
    }
    for (int i = 0; i < 16; ++i) {
        assert(serviceGet(&table,names[i]) == values+i);
        linear += i+1;
        for (int slot = serviceBucket(names[i]); ; slot = (slot+1) % SERVICE_SLOTS) {
            ++comparisons;
            assert(table.index[slot]);
            if (table.index[slot] == i+1) break;
        }
    }
    assert(!serviceGet(&table,"workshop.recipes.v5"));
    assert(!serviceGet(&table,"workshop.recipes.v3"));
    assert(!serviceGet(&table,"Workshop.book.v2"));
    assert(table.count == 16 && comparisons <= 20);
    printf("PASS  16 pack services, %d -> %d name comparisons per full sweep, %zu extra bytes\n",
           linear,comparisons,sizeof table.index);
    memset(&table,0,sizeof table);
    for (const auto *name : names) assert(!serviceGet(&table,name));
    assert(!serviceSet(&table,names[0],values+18) && serviceGet(&table,names[0]) == values+18);
}

static void collisions()
{
    ServiceTable table = {};
    std::vector<std::string> keys;
    int values[SERVICE_CAPACITY+1] = {};
    for (int i = 0; keys.size() <= SERVICE_CAPACITY; ++i) {
        auto name = "test." + std::to_string(i);
        if (serviceBucket(name.c_str()) == SERVICE_SLOTS-1) keys.push_back(name);
    }
    for (int i = 0; i < SERVICE_CAPACITY; ++i)
        assert(!serviceSet(&table,keys[i].c_str(),values+i));
    assert(!serviceGet(&table,keys.back().c_str()));
    assert(serviceSet(&table,keys.back().c_str(),values) == -1);
    for (int i = SERVICE_CAPACITY-1; i >= 0; --i) {
        const char *name = keys[i].c_str();
        assert(serviceGet(&table,name) == values+i);
        assert(!serviceSet(&table,name,nullptr) && !serviceGet(&table,name));
        assert(!serviceSet(&table,name,values+i+1) && serviceGet(&table,name) == values+i+1);
    }
    assert(table.count == SERVICE_CAPACITY);
    memset(&table,0,sizeof table);
    const std::string limit(SERVICE_BYTES-1,'a'), tooLong = limit + 'x';
    assert(!serviceSet(&table,limit.c_str(),values));
    const char unterminated[SERVICE_BYTES] = {
        'a','a','a','a','a','a','a','a','a','a','a','a','a','a','a','a',
        'a','a','a','a','a','a','a','a','a','a','a','a','a','a','a','a'};
    const char *bad[] = {nullptr,"",tooLong.c_str(),unterminated};
    for (const auto *name : bad) {
        assert(!serviceGet(&table,name));
        assert(serviceSet(&table,name,values+1) == -1);
        assert(serviceGet(&table,limit.c_str()) == values);
    }
    printf("PASS  %d colliding service names, wrap, full replacements, null, length and reload\n", SERVICE_CAPACITY);
}

static void replace()
{
    ServiceTable table = {};
    std::atomic<bool> go(false);
    int values[2] = {};
    const char *name = "test.replace";
    assert(!serviceSet(&table,name,values));
    auto read = [&] {
        while (!go.load()) std::this_thread::yield();
        for (int i = 0; i < 100000; ++i) {
            void *p = serviceGet(&table,name);
            assert(p == values || p == values+1);
            assert(!serviceGet(&table,"test.absent"));
        }
    };
    std::thread reader1(read), reader2(read);
    go.store(true);
    for (int i = 0; i < 100000; ++i) assert(!serviceSet(&table,name,values+(i&1)));
    reader1.join();
    reader2.join();
    assert(table.count == 1 && serviceGet(&table,name) == values+1);
    puts("PASS  100000 service updates and two readers without retaining old service pointers");
}

int main()
{
    pack();
    collisions();
    replace();
    return 0;
}
