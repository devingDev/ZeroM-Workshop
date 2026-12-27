// The recipe guide borrows these resident pixels when repainting a card.
static const uint8_t *recipeIcon(int id, int aux)
{
    static const uint8_t *const pipes[16] = {
        ZEROM_PIPE_WHITE, ZEROM_PIPE_ORANGE, ZEROM_PIPE_MAGENTA, ZEROM_PIPE_LIGHT_BLUE,
        ZEROM_PIPE_YELLOW, ZEROM_PIPE_LIME, ZEROM_PIPE_PINK, ZEROM_PIPE_GRAY,
        ZEROM_PIPE_SILVER, ZEROM_PIPE_CYAN, ZEROM_PIPE_PURPLE, ZEROM_PIPE_BLUE,
        ZEROM_PIPE_BROWN, ZEROM_PIPE_GREEN, nullptr, ZEROM_PIPE_BLACK
    };
    static const uint8_t *const disks[] = {ZEROM_DISK_1K, ZEROM_DISK_4K, ZEROM_DISK_16K, ZEROM_DISK_64K};
    if (id == PIPE_ID && aux >= 0 && aux < 16) return pipes[aux];
    if (id >= DISK_ID && id < DISK_ID + DISK_TIERS) return disks[id - DISK_ID];
    if (id == BACKPACK_ID) return ZEROM_BACKPACK;
    if (id == WAND_ID) return ZEROM_WAND;
    if (id == STONE_WAND_ID) return ZEROM_WAND_STONE;
    return id == WIRELESS_ID ? ZEROM_WIRELESS_GRID : nullptr;
}
