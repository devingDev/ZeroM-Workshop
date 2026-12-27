#pragma once
// The craft follows the player. Leaving a card makes it the current job. The
// server keeps its supplies up to date (WorkshopBench.job and jobReply), and
// the block in view says what the job needs from it. Everything else stays
// silent. Pure rules: no game calls, used by the display hook and the tests.
#include "order_text.h"
enum { JOB_DEPTH = 4, JOB_NOTICE_US = 8000000 };

// The table card a page belongs to, also from its machine diagrams.
static int jobCard(const WorkshopRecipes *data, BookCursor cursor)
{
    int index = recipeIndex(cursor);
    return index >= 0 && index < data->recipeCount && !recipeBrowsing(cursor) ? index : -1;
}

static int jobReady(enum BenchStatus s) { return benchReady(s); }
static int jobMissing(enum BenchStatus s)
{
    return s == BENCH_MISSING || s == BENCH_MISSING_STORAGE || s == BENCH_PROTECTED;
}

// A factory does the work of its machine.
static int jobMachine(const char *block, const char *machine)
{
    static const char *const factory[][2] = {
        {"Enriching Factory","Enrichment Chamber"}, {"Crushing Factory","Crusher"}, {"Smelting Factory","Energized Smelter"},
        {"Coke Oven","Coke Oven Bricks"}       // the big one and the compact one
    };
    if (!strcmp(block,machine)) return 1;
    size_t n = strlen(block);
    for (int i = 0; i < 4; ++i) {
        size_t k = strlen(factory[i][0]);
        if (n >= k && !strcmp(block+n-k,factory[i][0])) return !strcmp(machine,factory[i][1]);
    }
    return 0;
}

// The step on the way to an item that this block can do. The item itself
// comes first, then what its machine or its recipe needs.
static const WorkshopProcess *jobStep(const WorkshopRecipes *data, int item, const char *block, int depth)
{
    const WorkshopProcess *p = recipeProcess(data,item);
    if (p) {
        if (jobMachine(block,data->items[p->machine].name)) return p;
        for (int i = 0; depth && i < processRows(data,p); ++i) {
            const WorkshopProcess *step = jobStep(data,p->inputs[i].item,block,depth-1);
            if (step) return step;
        }
        return NULL;
    }
    int source = depth ? recipeSource(data,0,item) : -1;
    if (source < 0) return NULL;
    RecipeList list = recipeList(&data->recipes[source]);
    for (int i = 0; i < list.size; ++i) {
        const WorkshopProcess *step = jobStep(data,list.item[i],block,depth-1);
        if (step) return step;
    }
    return NULL;
}

static int jobTable(const char *block)
{
    return !strncmp(block,"Crafting Table",14) || !strcmp(block,"Storage Controller") || !strcmp(block,"Storage Grid");
}

static void jobCount(char *out, int have, int need)
{
    char text[8] = {' '};
    int n = 1;
    text[n++] = (char)('0' + have);     // a card has nine cells at most
    text[n++] = '/';
    text[n++] = (char)('0' + need);
    text[n] = 0;
    jobAdd(out,text);
}

// Writes at most JOB_LINE bytes. Returns a BlockTone, 0 for nothing to say.
// brief is the length of a shorter version that still makes sense.
static int jobLine(const WorkshopRecipes *data, int job, BenchWord reply, const char *block, char *out, int *brief)
{
    out[0] = 0;
    *brief = 0;
    if (!block || !recipeReady(data) || job < 0 || job >= data->recipeCount) return STATUS_NONE;
    const WorkshopRecipe *card = &data->recipes[job];
    const char *name = data->items[card->output].name;
    enum BenchStatus status = benchStatus(reply,job);
    if (jobReady(status)) {
        if (!jobTable(block)) return STATUS_NONE;
        jobAdd(out,name);
        jobAdd(out," ready");
        *brief = (int)strlen(out);
        jobAdd(out,": press Square");
        return STATUS_GOOD;
    }
    if (!jobMissing(status)) return STATUS_NONE;
    RecipeList list = recipeList(card);
    for (int r = 0; r < list.size; ++r) {
        int have = benchFilled(reply,&list,r) , need = list.count[r];
        if (have >= need) continue;
        if (jobTable(block)) {
            jobAdd(out,name);
            jobAdd(out," needs ");
            jobAdd(out,data->items[list.item[r]].name);
            jobCount(out,have,need);
            *brief = (int)strlen(out);
            return STATUS_WAIT;
        }
        const WorkshopProcess *p = jobStep(data,list.item[r],block,JOB_DEPTH);
        if (!p) continue;
        jobAdd(out,"Make ");
        jobAdd(out,workshopItemTitle(&data->items[p->product]));
        if (p->product == list.item[r]) jobCount(out,have,need);
        *brief = (int)strlen(out);
        for (int i = 0; i < processRows(data,p); ++i) {
            jobAdd(out,i ? " + " : " from ");
            jobAdd(out,workshopItemTitle(&data->items[p->inputs[i].item]));
        }
        return STATUS_WAIT;
    }
    return STATUS_NONE;
}

// The same place in the line, when Square can do the step right here.
static int loadLine(const WorkshopRecipes *data, uint32_t offer, char *out, int *brief)
{
    int kind = loadKind(offer);
    out[0] = 0;
    *brief = 0;
    if (kind != LOAD_ADD && kind != LOAD_TAKE) return STATUS_NONE;
    jobAdd(out,kind == LOAD_ADD ? "Square: add " : "Square: take ");
    for (int side = 1; side >= 0; --side) {
        int n = loadCount(offer,side), item = loadItem(offer,side);
        if (!n) continue;
        if (item >= data->itemCount) return out[0] = 0, STATUS_NONE;
        if (*brief) jobAdd(out," + ");
        char text[5];
        int k = 0;
        if (n > 9) text[k++] = (char)('0' + n/10%10);
        text[k++] = (char)('0' + n%10);
        text[k++] = ' ';
        text[k] = 0;
        jobAdd(out,text);
        jobAdd(out,workshopItemTitle(&data->items[item]));
        if (!*brief) *brief = (int)strlen(out);
    }
    return *brief ? STATUS_GOOD : STATUS_NONE;
}

// The whole line. An offer replaces "Make ..." at a machine and nothing
// else. *offer becomes zero when the line does not show it.
static int jobSay(const WorkshopRecipes *data, int job, BenchWord reply, const char *block,
                  uint32_t *offer, uint32_t order, char *out, int *brief)
{
    int tone = jobLine(data,job,reply,block,out,brief);
    // Storage is on it. Say how that goes instead of what the player could do.
    if (tone != STATUS_GOOD && block && orderKind(order,job) && (tone || jobTable(block))) {
        *offer = 0;
        tone = orderSay(data,order,out);
        if (orderKind(order,job) == ORDER_READY) {
            out[0] = 0;
            jobAdd(out,data->items[data->recipes[job].output].name);
            jobAdd(out,": parts are ready");
        }
        *brief = (int)strlen(out);
        return tone;
    }
    if (tone == STATUS_WAIT && *offer && !jobTable(block)) {
        char todo[JOB_LINE];
        int size, good = loadLine(data,*offer,todo,&size);
        if (good) {
            memcpy(out,todo,sizeof todo);
            *brief = size;
            return good;
        }
    }
    *offer = 0;
    return tone;
}

// Tell the player once when the last part is there, wherever they look.
typedef struct JobNotice { int job, waiting; uint64_t until; } JobNotice;
static int jobNotice(JobNotice *n, int job, enum BenchStatus status, uint64_t now)
{
    if (n->job != job) { n->job = job; n->waiting = 0; n->until = 0; }
    if (job < 0) return 0;
    if (jobMissing(status)) n->waiting |= 1;
    else if (jobReady(status) && n->waiting == 1) { n->waiting = 2; n->until = now + JOB_NOTICE_US; }
    return jobReady(status) && now < n->until;
}
