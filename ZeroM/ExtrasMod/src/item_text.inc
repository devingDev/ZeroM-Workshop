// Every item of ours says in its hover box what it does. The texts are the ones each mod registers with its names.
#include "item_text.h"

namespace itemText {
using zitems::field;
using zitems::gameFn;
enum { NAME_ID = 20, TEXT_ID = 22, HOVER = 31 };                // Item vtable, with the stack as argument
static const uint32_t PLAIN_HOVER = 0x812240EE, BLOCK_HOVER = 0x810B4B9A;
typedef const uint16_t *(*Lookup)(uint32_t id);

static void add(void *lines, void *stack)
{
    static Lookup lookup;
    if (!lookup && !(lookup = reinterpret_cast<Lookup>(zm->getService("zerom.strings.v1")))) return;
    void *item = stack && !field<uint8_t>(stack,foodInfo::STACK_EMPTY) ? field<void *>(stack,foodInfo::STACK_ITEM) : nullptr;
    void **methods = item ? field<void **>(item,0) : nullptr;
    if (!methods) return;
    // The forge's tools and armour write lines of their own.
    if (methods[HOVER] != gameFn<void *>(PLAIN_HOVER) && methods[HOVER] != gameFn<void *>(BLOCK_HOVER)) return;
    foodInfo::StackRef ref = {stack,nullptr};
    const uint32_t name = reinterpret_cast<uint32_t (*)(void *, foodInfo::StackRef *)>(methods[NAME_ID])(item,&ref);
    const uint32_t text = reinterpret_cast<uint32_t (*)(void *, foodInfo::StackRef *)>(methods[TEXT_ID])(item,&ref);
    if (text != name && lookup(name)) describe(lookup(text),[&](const char *line) { foodInfo::addLine(lines,line); });
}
} // namespace itemText
