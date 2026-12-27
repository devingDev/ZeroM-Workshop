#pragma once
#include <stdint.h>
#include "workshop_marks.h"

#define WORKSHOP_BOOK_SERVICE "workshop.book.v3"
#define WORKSHOP_NOTICE_SERVICE "workshop.notices.v2"

// API v9 service. The legacy "workshop.journal.v1" Tab
// remains the entry point for both Select+R and the ZeroM Mods menu.
// Only marks are mutable. The server publishes one snapshot, the loader
// draws from the catalogue without following any player or world pointers.
enum WorkshopIllustration {
    BOOK_ICON, BOOK_OVEN, BOOK_WIRING, BOOK_REACTOR, BOOK_SUIT, BOOK_TOOLS,
    BOOK_CONTROLLER, BOOK_CASING, BOOK_MODULE, BOOK_FLIGHT,
    BOOK_PIPES, BOOK_BUILDER, BOOK_CRYSTALS,
    BOOK_CABLE, BOOK_GRID, BOOK_CRAFT, BOOK_IMPORT, BOOK_EXPORT, BOOK_DRIVE,
    BOOK_DISK, BOOK_REMOTE, BOOK_CHANNELS, BOOK_FILTER, BOOK_UPGRADES,
    BOOK_CHAMBER, BOOK_CORE, BOOK_POOL
};
// Food, Tools, Beyond and Tips come after the chapters. Their pages have no marks, so they are never a goal.
enum { WORKSHOP_CHAPTERS = 8, WORKSHOP_FOOD = WORKSHOP_CHAPTERS, WORKSHOP_TOOLS, WORKSHOP_BEYOND, WORKSHOP_TIPS, WORKSHOP_TABS, WORKSHOP_NOTICE_PAGES = 254 };

// Transient events. Keep just the last completed page (one-based) when
// several goals arrive together. A partial suit does not trigger a notice.
#define WORKSHOP_WELCOME (1u << 30)
#define WORKSHOP_RESET   (1u << 31)

typedef struct WorkshopQuest {
    WorkshopMarks marks, prerequisite;
    uint8_t chapter, project, illustration;
    const uint8_t *icon;  // 16 x 16 RGBA
    const char *label, *title;
    const char *summary, *instructions, *tip;  // instructions are picture steps, see workshop_steps.inc
    uint16_t picture;     // without an icon: item << 5 | aux from any mod, see page_pictures.h
} WorkshopQuest;

typedef struct WorkshopBook {
    const WorkshopQuest *quests;
    const char *const *chapters;
    int count;
    const uint8_t *(*networkIcon)(WorkshopMarks marks);
    uint32_t generation;
    uint32_t words[2][2];
    // Page numbers continue after the quests. count covers the goals only.
    const WorkshopQuest *tips;
    int tipCount;
    const uint8_t *(*tipIcon)(int tip);  // for a tip without its own icon
} WorkshopBook;

// The Vita publishes aligned 32-bit words. A single server writer fills the
// inactive pair, then swaps it in. Readers never spin on a suspended writer.
static inline void workshopPublish(WorkshopBook *book, WorkshopMarks marks)
{
    uint32_t next = __atomic_load_n(&book->generation, __ATOMIC_RELAXED) + 1;
    uint32_t *pair = book->words[next & 1];
    // Publish the previous swap before reusing its old pair. A reader that
    // sees a recycled word must also see a different generation on recheck.
    __atomic_thread_fence(__ATOMIC_RELEASE);
    __atomic_store_n(&pair[0], (uint32_t)marks, __ATOMIC_RELAXED);
    __atomic_store_n(&pair[1], (uint32_t)(marks >> 32), __ATOMIC_RELAXED);
    __atomic_store_n(&book->generation, next, __ATOMIC_RELEASE);
}

static inline WorkshopMarks workshopRead(const WorkshopBook *book)
{
    for (;;) {
        uint32_t generation = __atomic_load_n(&book->generation, __ATOMIC_ACQUIRE);
        const uint32_t *pair = book->words[generation & 1];
        uint32_t low = __atomic_load_n(&pair[0], __ATOMIC_RELAXED);
        uint32_t high = __atomic_load_n(&pair[1], __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&book->generation, __ATOMIC_RELAXED) == generation)
            return low | ((WorkshopMarks)high << 32);
    }
}
