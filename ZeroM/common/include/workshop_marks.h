#ifndef ZEROM_WORKSHOP_MARKS_H
#define ZEROM_WORKSHOP_MARKS_H

#include <stdint.h>

typedef uint64_t WorkshopMarks;

// Stable ZmWorkshop discovery flags. A page's position never controls its
// save bit. The six individual equipment flags occupy bits 15 through 20.
#ifdef __cplusplus
enum WorkshopMark : uint32_t {
#else
enum WorkshopMark {
#endif
    Q_OVEN         = 1u << 0,
    Q_STEEL        = 1u << 1,
    Q_HEAT         = 1u << 2,
    Q_INFUSER      = 1u << 3,
    Q_CIRCUIT      = 1u << 4,
    Q_ENRICH       = 1u << 5,
    Q_BIO          = 1u << 6,
    Q_SEPARATOR    = 1u << 7,
    Q_SUBSTRATE    = 1u << 8,
    Q_BUILDER      = 1u << 9,
    Q_CLUMP        = 1u << 10,
    Q_SHARD        = 1u << 11,
    Q_CRYSTAL      = 1u << 12,
    Q_REACTOR      = 1u << 13,
    Q_CORE         = 1u << 14,
    Q_SUIT         = 15u << 15,
    Q_TOOLS        = 3u << 19,
    Q_CONTROLLER   = 1u << 21,
    Q_GRID         = 1u << 22,
    Q_FACTORY      = 1u << 23,
    Q_GAS_POWER    = 1u << 24,
    Q_CHARGE       = 1u << 25,
    Q_DOUBLE       = 1u << 26,
    Q_BURN         = 1u << 27,
    Q_DIG          = 1u << 28,
    Q_GRAVITY      = 1u << 29,
    Q_FLIGHT       = 1u << 30,
    Q_WIRELESS     = 1u << 31
};

// New discoveries use a separate positive integer, ZmWorkshopMore. The
// original 31 bits and ZmWorkshopPlus (wireless flight) retain their format.
#define Q_CABLE          (UINT64_C(1) << 32)
#define Q_STORAGE_CRAFT  (UINT64_C(1) << 33)
#define Q_IMPORTER       (UINT64_C(1) << 34)
#define Q_EXPORTER       (UINT64_C(1) << 35)
#define Q_DRIVE          (UINT64_C(1) << 36)
#define Q_DISK           (UINT64_C(1) << 37)
#define Q_REMOTE         (UINT64_C(1) << 38)
#define Q_SMELTER        (UINT64_C(1) << 39)
#define Q_SPEED          (UINT64_C(1) << 40)
#define Q_ENERGY         (UINT64_C(1) << 41)
#define Q_ADV_CIRCUIT    (UINT64_C(1) << 42)
#define Q_PIPE           (UINT64_C(1) << 43)
#define Q_WRENCH         (UINT64_C(1) << 44)
#define Q_UNIVERSAL      (UINT64_C(1) << 45)
#define Q_EXTRACT        (UINT64_C(1) << 46)
#define Q_FILTER         (UINT64_C(1) << 47)
#define Q_RF_PIPE        (UINT64_C(1) << 48)
#define Q_FLUID_PIPE     (UINT64_C(1) << 49)
#define Q_GAS_PIPE       (UINT64_C(1) << 50)
#define Q_BIO_GEN        (UINT64_C(1) << 51)
#define Q_REACTION       (UINT64_C(1) << 52)
#define Q_WATER_TANK     (UINT64_C(1) << 53)
#define Q_GAS_TANK       (UINT64_C(1) << 54)
#define Q_DISSOLVE       (UINT64_C(1) << 55)
#define Q_WASHER         (UINT64_C(1) << 56)
#define Q_REACTOR_SHELL  (UINT64_C(1) << 57)
#define Q_STEEL_CASING   (UINT64_C(1) << 58)
#define Q_OSMIUM_BLOCK   (UINT64_C(1) << 59)
#define Q_POWER_STEEL    (UINT64_C(1) << 60)
#define Q_SINK           (UINT64_C(1) << 61)
#define Q_CLOCHE         (UINT64_C(1) << 62)
#define WORKSHOP_ALL     ((Q_CLOCHE << 1) - 1)

// Pipez sends these events from server interactions only. Ordinary placements
// use the block's metadata (0..15). No layout scan or tick hook is needed.
#define WORKSHOP_STORAGE_SERVICE "workshop.storage.v1"
enum WorkshopStorageEvent {
    WORKSHOP_GRID_OPENED = 16, WORKSHOP_GRID_CRAFTED, WORKSHOP_REMOTE_OPENED,
    WORKSHOP_LOADED_DRIVE
};
typedef void (*WorkshopStorageEventFn)(void *level, int event);

static inline WorkshopMarks workshopPipeMark(int variant)
{
    static const WorkshopMarks parts[] = {
        Q_PIPE, Q_EXTRACT, Q_RF_PIPE, Q_FLUID_PIPE, Q_GAS_PIPE, Q_UNIVERSAL, Q_FILTER, Q_SINK,
        Q_CONTROLLER, Q_CABLE, Q_GRID, Q_IMPORTER, Q_EXPORTER, Q_DRIVE
    };
    return (unsigned)variant < sizeof parts / sizeof *parts ? parts[variant] : 0;
}

#endif
