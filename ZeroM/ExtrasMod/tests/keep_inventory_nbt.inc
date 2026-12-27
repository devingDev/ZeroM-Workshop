// Stand-ins for game-owned NBT. Each compound owns its current child.
// Erase relinquishes ownership, while put replaces and deletes the child.
static int valuesAlive, inserts, erases, nativeSaves, nativeLoads;
static bool failAlloc, failPut, failErase;
static void *byteTable[7], *otherTable[7];
struct Value {
    void **table;
    uint8_t byte;
    Value(void **t, uint8_t b) : table(t), byte(b) { ++valuesAlive; }
    ~Value() { --valuesAlive; }
};
static void *deleteValue(void *p) { delete static_cast<Value *>(p); return nullptr; }
struct Tag {
    Player vanilla = {};
    Value *marker = nullptr;
    Tag() = default;
    Tag(const Tag &) = delete;
    Tag &operator=(const Tag &) = delete;
    ~Tag() { delete marker; }
};

static void native_save(ServerPlayer *player, void *tag)
{
    ++nativeSaves;
    if (player && tag) static_cast<Tag *>(tag)->vanilla = *player;
}
static void native_load(ServerPlayer *player, void *tag)
{
    ++nativeLoads;
    if (player && tag) *static_cast<Player *>(player) = static_cast<Tag *>(tag)->vanilla;
}

namespace zitems {
struct GameWString { const char16_t *value; };
struct GameString {
    GameWString s;
    explicit GameString(const char16_t *name) : s{name} {}
};
static void *gameText(uint32_t address)
{
    assert(address == 0x81CFA8A0);
    return byteTable;
}
static void *gameNew(size_t size)
{
    assert(size == 8);
    return failAlloc ? nullptr : new Value(nullptr, 0);
}
static void *construct(void *p, uint8_t byte)
{
    Value *value = static_cast<Value *>(p);
    assert(value && !value->table && byte == 1);
    value->table = byteTable;
    value->byte = byte;
    return value;
}
static void *lookup(void *tag, GameWString *key)
{
    assert(tag && key && std::u16string(key->value) == u"Zm.Keep");
    return static_cast<Tag *>(tag)->marker;
}
static void put(void *tag, GameWString *key, void *value)
{
    ++inserts;
    assert(value);
    if (failPut) { deleteValue(value); return; }
    deleteValue(lookup(tag,key));
    static_cast<Tag *>(tag)->marker = static_cast<Value *>(value);
}
static void remove(void *tag, GameWString *key)
{
    ++erases;
    assert(lookup(tag,key));
    if (!failErase) static_cast<Tag *>(tag)->marker = nullptr;
}
template<class T> static T gameFn(uint32_t address);
template<> decltype(&construct) gameFn(uint32_t address) { assert(address == 0x810C5B7A); return construct; }
template<> decltype(&lookup) gameFn(uint32_t address) { assert(address == 0x81102C98); return lookup; }
template<> decltype(&put) gameFn(uint32_t address) { assert(address == 0x81102E58); return put; }
template<> decltype(&remove) gameFn(uint32_t address) { assert(address == 0x81103CAA); return remove; }
}
