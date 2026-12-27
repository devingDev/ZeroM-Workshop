#pragma once

// Native slot lists handle taps inside the list. At a boundary the game
// passes the attempted column and row. Keep the same column when crossing
// a factory and make the horizontal order match the visible captions.
namespace machineNav {
enum Section { HOTBAR = 4, BAG, INPUT, SECOND, OUTPUT, METER, UPGRADES, FILTER, INPUTS, OUTPUTS, GAUGES };     // GAUGES: the tank bars, y counts them
enum Tap { UP = 1, DOWN, LEFT, RIGHT };
struct Cell { int section, x, y; };

struct Layout {
    bool second, input, output;
    int lanes, upgrades;
    bool filter;
    int drops;     // the Mob Farm: a row of outputs under the machine slots
    bool aim;      // and one sample slot beside them
    bool meter;    // the power bar at the left edge
    int gauges;    // and up to three tank bars under the slots

    bool bars() const { return meter || gauges; }
    Cell bar() const { return meter ? Cell{METER,0,0} : Cell{GAUGES,0,0}; }      // left of the slots
    // The bars only show something. They hang together at the left, so nobody passes them on the way from the bag to a slot.
    bool fromBar(int section, int tap, int y, Cell &out) const
    {
        const Cell slot = primary(1,false);
        const bool slots = slot.section != HOTBAR && slot.section != BAG && slot.section != METER && slot.section != GAUGES;
        const int g = section == METER ? -1 : y;
        if (tap == RIGHT || tap == LEFT) {
            if (!slots) out = section == METER && gauges ? Cell{GAUGES,0,0} : bar();
            else out = tap == RIGHT ? (lanes ? Cell{INPUTS,0,0} : first(false)) : (lanes && !upgrades ? Cell{INPUTS,lanes-1,0} : first(true));
        } else if (tap == DOWN) out = g + 1 < gauges ? Cell{GAUGES,0,g+1} : Cell{BAG,0,0};
        else if (g > 0) out = {GAUGES,0,g-1};
        else if (g == 0 && meter) out = {METER,0,0};
        else out = {HOTBAR,0,0};
        return true;
    }
    Cell first(bool last) const          // the slot at one end of the machine's row
    {
        if (last && upgrades) return {UPGRADES,0,0};
        if (last) return aim ? Cell{FILTER,0,0} : output ? Cell{OUTPUT,0,0} : input ? Cell{INPUT,0,0} : Cell{SECOND,0,0};
        return second ? Cell{SECOND,0,0} : input ? Cell{INPUT,0,0} : Cell{OUTPUT,0,0};
    }

    static int clamp(int col, int last) { return col < 0 ? 0 : col > last ? last : col; }
    // Align a machine slot with one of the nine inventory columns.
    int column(int section, int index) const
    {
        switch (section) {
        case SECOND: return 1;
        case INPUT: return second ? 3 : 2;
        case OUTPUT: return 7;
        case INPUTS: case OUTPUTS: return 1 + index;
        case FILTER: return aim ? 5 : 5 + index;
        case UPGRADES: return 8;
        default: return clamp(index,8);
        }
    }
    Cell primary(int col, bool bottom) const
    {
        if (drops && bottom) return {OUTPUTS,clamp(col-1,drops-1),0};
        if (aim && col >= 5 && col < 8) return {FILTER,0,0};
        if (upgrades && col == 8) return {UPGRADES,0,bottom ? upgrades-1 : 0};
        if (lanes) return {bottom ? OUTPUTS : INPUTS,clamp(col-1,lanes-1),0};
        if (output && (col >= 5 || (!input && !second))) return {OUTPUT,0,0};
        if (second && (col <= 2 || !input)) return {SECOND,0,0};
        if (input) return {INPUT,0,0};
        if (gauges && bottom) return {GAUGES,0,gauges-1};       // a screen without slots
        if (bars()) return bar();
        return {bottom ? HOTBAR : BAG,col,0};
    }
    Cell horizontal(int section, bool left, int y) const
    {
        if (drops && section == OUTPUTS) return bars() ? bar() : Cell{OUTPUTS,left ? drops-1 : 0,0};
        if (section == FILTER && !aim) return {FILTER,left ? 3 : 0,y};
        if (lanes) {
            if (section == UPGRADES)
                return !left && bars() ? bar() : Cell{y ? OUTPUTS : INPUTS,left ? lanes-1 : 0,0};
            if (bars() && (left || !upgrades)) return bar();
            if (upgrades) return {UPGRADES,0,section == INPUTS ? 0 : upgrades-1};
            return {section,left ? lanes-1 : 0,0};
        }
        int row[6], n = 0;
        if (bars()) row[n++] = bar().section;
        if (second) row[n++] = SECOND;
        if (input) row[n++] = INPUT;
        if (output) row[n++] = OUTPUT;
        if (aim) row[n++] = FILTER;
        if (upgrades) row[n++] = UPGRADES;
        for (int i = 0; i < n; ++i)
            if (row[i] == section) {
                int next = row[(i + (left ? n-1 : 1)) % n];
                return {next,0,next == UPGRADES ? upgrades-1 : 0};
            }
        return {HOTBAR,0,0};
    }
    // Return false for the game's normal inventory, stick or pointer logic.
    bool cross(int section, int tap, int x, int y, Cell &out) const
    {
        if (tap < UP || tap > RIGHT || section < HOTBAR || section > GAUGES)
            return false;
        if (section == METER || section == GAUGES) return fromBar(section,tap,y,out);
        int col = column(section,x);
        if (section == BAG || section == HOTBAR) {
            if (section == BAG && tap == UP)
                out = filter && col >= 5 ? Cell{FILTER,col-5,1} : primary(col,true);
            else if (section == HOTBAR && tap == DOWN)
                out = primary(col,false);
            else return false;
        } else if (tap == LEFT || tap == RIGHT)
            out = horizontal(section,tap == LEFT,y);
        else if (drops && section == OUTPUTS)
            out = tap == UP ? primary(col,false) : Cell{BAG,col,0};
        else if (drops && tap == DOWN)
            out = primary(col,true);
        else if (section == OUTPUTS && tap == UP)
            out = {INPUTS,x,0};
        else if (section == INPUTS && tap == DOWN)
            out = {OUTPUTS,x,0};
        else if (section == FILTER && !aim && tap == UP)
            out = primary(col,true);
        else if (tap == UP)
            out = {HOTBAR,col,0};
        else if (section != FILTER && filter && col >= 5)
            out = {FILTER,col-5,0};
        else
            out = {BAG,col,0};
        return true;
    }
};
}
