// Diagrams occupy the left column of the guide. Use the same resident art
// as the network blocks in the map. No texture loading or world queries.
static void bookChest(int x, int y)
{
    bookFill(x, y, 22, 18, WB_BROWN);
    bookFrame(x, y, 22, 18, WB_AMBER);
    bookFill(x + 1, y + 6, 20, 2, WB_INK);
    bookFill(x + 9, y + 5, 4, 5, WB_WHITE);
}

static void bookStorageLine(const WorkshopBook *book, int illustration)
{
    int in = illustration == BOOK_IMPORT, out = illustration == BOOK_EXPORT;
    int transfer = in || out, starter = illustration == BOOK_CONTROLLER;
    const char *title = in ? "INTO STORAGE" : out ? "FROM STORAGE" : "TOP VIEW";
    bookCenter(59, 65, WB_ICE, title);
    if (transfer) {
        bookLink(34, 49, 87, WB_TEAL);
        bookLink(68, 83, 87, WB_TEAL);
    } else {
        bookFill(25, 86, 69, 3, WB_TEAL);
    }
    bookChest(in ? 11 : 85, 78);
    bookCenter(in ? 22 : 96, 98, WB_GOLD, "Chest");
    int side = in ? 96 : 22;
    if (starter) {
        for (int i = 0; i < book->count; ++i) {
            if (book->quests[i].marks != Q_HEAT) continue;
            bookIcon(side - 8, 79, 1, bookQuestIcon(book, &book->quests[i]));
            break;
        }
        bookCenter(side, 98, WB_ORANGE, "Heat");
    } else {
        bookIcon(side - 8, 79, 1, bookNetworkIcon(book, transfer ? Q_CABLE : Q_CONTROLLER));
        bookCenter(side, 98, WB_MIST, transfer ? "Cable" : "Ctrl");
    }
    WorkshopMarks centre = starter ? Q_CONTROLLER : in ? Q_IMPORTER : out ? Q_EXPORTER : Q_CABLE;
    bookIcon(51, 79, 1, bookNetworkIcon(book, centre));
    bookCenter(59, 98, WB_TEAL, starter ? "Ctrl" : in ? "Import" : out ? "Export" : "Cable");
    if (illustration == BOOK_GRID) {
        bookFill(58, 108, 2, 7, WB_TEAL);
        bookIcon(51, 115, 1, bookNetworkIcon(book, Q_GRID));
        bookText(71, 118, WB_LILAC, "Grid");
    } else {
        bookCenter(59, 118, WB_WHITE, starter ? "One controller" :
                   in ? "Up to 8 per trip" : out ? "Leave 1 in chest" : "Face to face");
    }
}

static void bookGridCraft(const WorkshopBook *book)
{
    bookCenter(59, 64, WB_ICE, "SIDE VIEW");
    bookIcon(14, 77, 1, bookNetworkIcon(book, Q_CABLE));
    bookIcon(32, 77, 1, bookNetworkIcon(book, Q_GRID));
    bookText(54, 80, WB_LILAC, "Grid");
    bookFill(32, 95, 16, 16, WB_BROWN);
    bookFrame(32, 95, 16, 16, WB_AMBER);
    for (int i = 0; i < 2; ++i) {
        bookFill(37 + 5 * i, 95, 1, 16, WB_AMBER);
        bookFill(32, 100 + 5 * i, 16, 1, WB_AMBER);
    }
    bookText(54, 98, WB_GOLD, "Table");
    bookFill(32, 113, 16, 16, WB_LIP);
    bookFrame(32, 113, 16, 16, WB_MIST);
    bookFill(36, 118, 8, 6, WB_INK);
    bookText(54, 113, WB_MIST, "Dropper");
    bookText(54, 124, WB_DIM, "optional");
}

static void bookNineSlots(const WorkshopBook *book, int filter)
{
    bookCenter(59, 65, WB_ICE, filter ? "FILTER SLOTS" : "9 DISK SLOTS");
    for (int i = 0; i < 9; ++i) {
        int x = 12 + (i % 3) * 15, y = 83 + (i / 3) * 15;
        int speed = filter && i == 8;
        bookFill(x, y, 14, 14, speed ? WB_BROWN : WB_LIP);
        bookFrame(x, y, 14, 14, speed ? WB_GOLD : WB_LINE);
        if (speed) bookSymbol(x + 3, y + 3, WB_GOLD, BG_BOLT);
        else if (filter) bookGlyph(x + 4, y + 2, WB_MIST, '1' + i);
    }
    if (filter) {
        bookText(61, 84, WB_WHITE, "Samples");
        bookText(61, 96, WB_MIST, "1 to 8");
        bookText(61, 110, WB_GOLD, "Speed");
        bookText(61, 121, WB_GOLD, "x1 to 3");
    } else {
        bookIcon(11, 82, 1, bookNetworkIcon(book, Q_DISK));
        bookText(62, 84, WB_GREEN, "Insert");
        bookText(62, 95, WB_GREEN, "disk");
        bookText(62, 110, WB_MIST, "Close");
        bookText(62, 121, WB_MIST, "drive");
    }
}

static void bookDisks(void)
{
    static const uint16_t centre[] = {265, 266, 264, 388};
    static const char *const sizes[] = {"1k", "4k", "16k", "64k"};
    for (int i = 0; i < 4; ++i) {
        int y = 67 + i * 17;
        stepPicture(14, y, (unsigned)centre[i] << 5, 1);
        bookLink(34, 52, y + 8, WB_TEAL);
        stepPicture(56, y, (unsigned)(1020 + i) << 5, 1);
        bookText(78, y + 4, WB_WHITE, sizes[i]);
    }
}

static void bookRemote(const WorkshopBook *book)
{
    bookCenter(59, 66, WB_ICE, "WIRELESS GRID");
    bookIcon(22, 84, 1, bookNetworkIcon(book, Q_CONTROLLER));
    bookFill(39, 92, 40, 1, WB_LINE);
    bookSymbol(55, 81, WB_TEAL, BG_WIRELESS);
    bookIcon(79, 84, 1, bookNetworkIcon(book, Q_REMOTE));
    bookCenter(30, 103, WB_MIST, "1 Link");
    bookCenter(87, 103, WB_MIST, "2 Open");
    bookCenter(59, 120, WB_GREEN, "Any dimension");
}

static void bookChannels(const WorkshopBook *book, WorkshopMarks selected)
{
    static const WorkshopMarks channel[] = {Q_PIPE, Q_RF_PIPE, Q_FLUID_PIPE, Q_GAS_PIPE};
    static const char *const names[] = {"Items", "RF power", "Water", "Gas"};
    for (int i = 0; i < 4; ++i) {
        int active = selected == Q_UNIVERSAL || selected == channel[i];
        int y = 65 + 18 * i;
        bookIcon(17, y, 1, bookNetworkIcon(book, channel[i]));
        bookText(40, y + 3, active ? WB_WHITE : WB_DIM, names[i]);
        if (active) bookSymbol(94, y + 4, WB_GREEN, BG_CHECK);
    }
}

static void bookUpgrades(WorkshopMarks selected)
{
    bookCenter(59, 68, WB_ICE, "UPGRADE SLOTS");
    for (int i = 0; i < 3; ++i) {
        int active = i == (selected == Q_SPEED ? 0 : 1), y = 80 + 18 * i;
        bookFill(30, y, 18, 18, WB_INK);
        bookFrame(30, y, 18, 18, active ? WB_GREEN : WB_STEEL);
        stepPicture(31, y + 1, (unsigned)(1115 + i) << 5, 1);
        bookText(56, y + 5, active ? WB_GREEN : WB_MIST, i == 2 ? "up to 4" : "up to 8");
    }
}
