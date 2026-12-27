#pragma once

// Vita 1.84 (50974E2C), through a Container* including Player Inventory.
// Slots 8, 9 and 10 return an owned ItemInstance shared pointer by sret.
enum ContainerSlot {
    C_GET_SIZE = 6, C_GET_ITEM = 8, C_REMOVE_ITEM = 9, C_REMOVE_NO_UPDATE = 10,
    C_SET_ITEM = 11, C_SET_CHANGED = 13, C_STILL_VALID = 14, C_STOP_OPEN = 16
};
