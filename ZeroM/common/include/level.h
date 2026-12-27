#ifndef ZEROM_LEVEL_H
#define ZEROM_LEVEL_H
/* Level (world) access for v1.84 (module NID 0x50974E2C). C++ only.
 *
 *   Level *lvl = player->getLevel();
 *   for (auto &sp : lvl->entities()) { Entity *e = sp.ptr; ... }
 *
 * Offsets come from the game binary:
 *   Entity+0xFC  Level*                        Entity::getCommandSenderWorld / Entity::setLevel
 *   Level+0x08   CRITICAL_SECTION mEntityMutex Level::addEntity
 *   Level+0x28   vector<shared_ptr<Entity>>    Level::addEntity (mEntities.push_back)
 *   Level+0xB0   vector<shared_ptr<Player>>    Level::addEntity (mPlayers find/push_back)
 *   Entity+0x118/0x120/0x128  double x, y, z   Level::addEntity (chunk = floor(x / 16))
 * In this build a shared_ptr element is 12 bytes and a vector is {?, first, last, end}.
 *
 * The game changes these lists while it ticks: read them from a game-thread hook
 * (e.g. zerom_on_local_player_tick), not from the ZeroM thread. */
#ifdef __cplusplus
#include <stddef.h>
#include <stdint.h>

extern "C++" {   /* templates: stays valid even when included inside an extern "C" block */

template <class T> struct GameSharedPtr {
    T *ptr;
    void *ctrl;
    void *extra;
};
static_assert(sizeof(GameSharedPtr<int>) == 12, "game shared_ptr element is 12 bytes in v1.84");

template <class T> struct GameVector {
    void *proxy;
    GameSharedPtr<T> *first;
    GameSharedPtr<T> *last;
    GameSharedPtr<T> *capEnd;
    size_t size() const { return first ? (size_t)(last - first) : 0; }
    GameSharedPtr<T> *begin() const { return first; }
    GameSharedPtr<T> *end() const { return last; }
    T *operator[](size_t i) const { return first[i].ptr; }
};

struct Entity;
struct Player;

struct Level {
    Level() = delete;
    GameVector<Entity> &entities() { return *reinterpret_cast<GameVector<Entity> *>((char *)this + 0x28); }
    GameVector<Player> &players() { return *reinterpret_cast<GameVector<Player> *>((char *)this + 0xB0); }
};

} /* extern "C++" */

/* Data accessors that work on any entity (methods, so they don't change the class layout). */
#define ZEROM_ENTITY_EXTRA                                                                        \
    Level *getLevel() { return *reinterpret_cast<Level **>((char *)this + 0xFC); }                \
    double getX() { return *reinterpret_cast<double *>((char *)this + 0x118); }                   \
    double getY() { return *reinterpret_cast<double *>((char *)this + 0x120); }                   \
    double getZ() { return *reinterpret_cast<double *>((char *)this + 0x128); }                   \
    /* RTTI class name, e.g. "6Zombie" (length-prefixed, as the compiler stores it) */            \
    const char *rttiName() {                                                                      \
        void **vt = *reinterpret_cast<void ***>(this);                                            \
        return vt ? reinterpret_cast<const char *const *>(vt[-1])[1] : "?";                       \
    }

#endif /* __cplusplus */
#endif
