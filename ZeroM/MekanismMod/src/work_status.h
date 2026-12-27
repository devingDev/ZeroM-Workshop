#pragma once

// Transient server status and matching short labels for the machine screens.
enum WorkStatus {
    IDLE, RUNNING, NO_SHELL, NO_WATER, NO_FUEL, FULL_POWER, NO_POWER,
    NO_CARD, SCANNING, FINISHED, BLOCKED, NO_WASTE, NO_RF, BAD_INPUT, NO_GAS,
    CHARGING, DISCHARGING, CUBE_FULL, CUBE_EMPTY, NEED_SOURCE, NEED_INPUT, NO_ITEMS, NEED_H2, NEED_O2, GAS_FULL, NEED_FLUID, NO_BIO, BUFFERING,
    WAIT_GAS_JOB, H2_FULL, NEED_WATER, LOCAL_TANK, WATER_LOW, DIRECT_TANK,
    NEED_SEED, CROP_STOCKED, BIO_STOCKED,
    NEED_CARD, CARD_BLANK, CARD_NEW, AIM_WRONG, AIM_RANK, NO_COKE, STATUS_COUNT
};
static const char *workText(int status)
{
    static const char *const labels[] = {
        "Idle", "Running", "Incomplete 3x4x3 shell", "Cooling shutdown", "Needs Fissile Fuel",
        "Power reserve high", "Low power", "Insert Quarry Card", "Scanning", "Quarry complete",
        "Output blocked", "Waiting for waste", "Connect RF", "Check input", "Connect gas pipe",
        "Charging", "Discharging", "Full", "Empty", "Needs water source", "Waiting for input",
        "Connect item pipe", "Needs hydrogen", "Needs oxygen",
        "Ethylene full", "Connect fluid pipe", "Needs Bio Fuel", "Buffering",
        "Waiting for jobs", "Hydrogen full", "Needs water", "Local tank", "Need 1,000 mB", "Direct link",
        "Plant a seed or crop", "Crop stocked", "Bio Fuel stocked",
        "Insert a Mob Card", "Blank Mob Card", "Card needs 5 kills", "Not this mob's drop", "Card rank too low", "Needs Coal Coke"
    };
    static_assert(sizeof labels / sizeof *labels == STATUS_COUNT, "missing work status");
    return (unsigned)status < STATUS_COUNT ? labels[status] : "Idle";
}
