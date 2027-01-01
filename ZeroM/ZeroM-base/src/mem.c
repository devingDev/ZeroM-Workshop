#include "mem.h"
#include "itemicons.h"
#include "log.h"
void *vita_mem_alloc(unsigned int type, unsigned int size, unsigned int alignment, SceUID *uid)
{
    void *mem;

    if (type == SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW) {
        size = ALIGN(size, 256 * 1024);
    } else {
        size = ALIGN(size, 4 * 1024);
    }

    *uid = sceKernelAllocMemBlock("zerom_mem", type, size, NULL);

    if (*uid < 0) {
        return NULL;
    }

    if (sceKernelGetMemBlockBase(*uid, &mem) < 0) {
        sceKernelFreeMemBlock(*uid);
        return NULL;
    }


    return mem;
}

void vita_mem_free(SceUID mem){
    sceKernelFreeMemBlock(mem);
}


// Keep a private allocator for the loader and menu. Reserve its arena
// from the game when available, leaving system memory for native modules.
// Retain the original system fallback if the game allocator is unavailable.
enum { ARENA_SIZE = 640 * 1024, PAGE = 4096 };
static void *gameArena;
static SceUID memId = -1;
SceClibMspace mspace;

int create_memspace(void)
{
    gameArena = game_malloc(ARENA_SIZE + PAGE - 1);
    if (gameArena) {
        void *aligned = (void *)ALIGN((uintptr_t)gameArena, PAGE);
        mspace = sceClibMspaceCreate(aligned, ARENA_SIZE);
        if (mspace) {
            logInfo("Loader arena: %d KiB from game memory", ARENA_SIZE/1024);
            return 1;
        }
        game_free(gameArena);
        gameArena = NULL;
    }
    void *p = vita_mem_alloc(SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_RW, ARENA_SIZE, PAGE, &memId);
    if (!p) return 0;
    mspace = sceClibMspaceCreate(p, ARENA_SIZE);
    if (!mspace) {
        vita_mem_free(memId);
        memId = -1;
        return 0;
    }
    logInfo("Loader arena: %d KiB from system memory", ARENA_SIZE/1024);
    return 1;
}
void destroy_memspace(void)
{
    if (mspace) sceClibMspaceDestroy(mspace);
    mspace = NULL;
    if (gameArena) game_free(gameArena);
    else if (memId >= 0) vita_mem_free(memId);
    gameArena = NULL;
    memId = -1;
}

void* malloc(SceSize size){
    return sceClibMspaceMalloc(mspace, size);
}
void* calloc(SceSize num, SceSize size){
    return sceClibMspaceCalloc(mspace, num, size);
}
void* realloc(void* oldMemPtr, SceSize size){
    return sceClibMspaceRealloc(mspace, oldMemPtr, size);
}
void free(void* memPtr){
    sceClibMspaceFree(mspace, memPtr);
}
char* realpath(const char *restrict file_name, char *restrict resolved_name){
    SceSize strlength = sceClibStrnlen(file_name, 512);
    sceClibStrncpy(resolved_name, file_name, strlength);
    resolved_name[strlength] = '\0';
    return resolved_name;
}
int *__errno (void){
    return 0;
}
