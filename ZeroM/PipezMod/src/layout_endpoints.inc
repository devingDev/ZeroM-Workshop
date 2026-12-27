// Private walk results, copied verbatim to the storage and pull caches.
// LayoutQuery::read rejects heights outside 0..255 before either walk
// records an endpoint. The receiving face is opposite(d) for d in 0..5.
struct Store { int x, z; uint8_t y, face; bool compound; };
struct Dest { int x, z; uint8_t y, face; };
static_assert(sizeof(Store) == 12 && sizeof(Dest) == 12, "Pipez endpoint size");
