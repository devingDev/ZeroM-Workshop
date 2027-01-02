#pragma once
#include "native_slots.h"

/* A valid mirror survives a short write, power loss or a corrupt peer.
 * A longer map wins only if it extends the exact earlier list. Two valid
 * but different histories require a backup, never a guess by timestamp. */
typedef struct NativeFiles {
    NativeBook copies[2];
    int valid[2], current;
} NativeFiles;
typedef int (*NativeRead)(int which, NativeBook *out); /* bytes, -1 absent, -2 I/O error */
typedef int (*NativeWrite)(int which, const NativeBook *book, size_t n);

static inline const char *nativeRestore(NativeFiles *f, NativePlan *p, NativeRead read)
{
    f->current = -1;
    for (int i = 0; i < 2; ++i) {
        int n = read(i,f->copies+i);
        if (n < -1) return "Cannot read native keys";
        f->valid[i] = n == -1 ? 0 :
            (nativeRead(p,f->copies+i,(size_t)n) ? 1 : -1);
        if (f->valid[i] != 1) continue;
        if (f->current == -1 || nativeExtends(f->copies+i,f->copies))
            f->current = i;
        else if (!nativeExtends(f->copies,f->copies+i)) return "Native key maps disagree";
    }
    if (f->current < 0) {
        memset(p,0,sizeof *p);
        return f->valid[0] || f->valid[1] ? "Restore native key backups" : NULL;
    }
    NativeBook *b = &f->copies[f->current];
    return nativeRead(p,b,nativeBytes(b->count)) ? NULL : "Native keys corrupt";
}
static inline int nativeCommit(NativeFiles *f, const NativeBook *book, NativeRead read, NativeWrite write)
{
    if (!book->count && f->current == -1) return 1;
    if (book->count > NATIVE_CAPACITY || book->magic != NATIVE_MAGIC ||
        book->checksum != nativeChecksum(book) ||
        (f->current >= 0 && !nativeExtends(book,&f->copies[f->current]))) return 0;
    size_t bytes = nativeBytes(book->count);
    for (int i = 0; i < 2; ++i) {
        int target = f->current == 0 ? 1-i : i;
        NativeBook *stored = &f->copies[target];
        if (f->valid[target] == 1 && stored->count == book->count && !memcmp(book,stored,bytes))
            continue;
        if (!write(target,book,bytes) || read(target,stored) != (int)bytes ||
            memcmp(book,stored,bytes)) return 0;
    }
    return 1;
}

/* Read existing Studio key names before committing new native claims.
 * ZBK1..4 assign the part after ':' to one exact project. Check both
 * mirrored files without bringing a second copy of a large pack into RAM. */
typedef struct NativeStudioCheck {
    uint32_t checksum;
    char line[48];
    unsigned used, lines, done, broken;
    const char *conflict;
} NativeStudioCheck;
static inline void nativeScanStudio(NativePlan *p, NativeStudioCheck *s, const char *data, size_t count)
{
    while (count && !s->broken) {
        unsigned char ch = (unsigned char)*data++;
        --count;
        if (s->done || !ch || s->used >= sizeof(s->line)-1) {s->broken=1; break;}
        s->line[s->used++] = (char)ch;
        if (ch != '\n') continue;
        s->line[s->used] = 0;
        if (!s->lines) {
            if (strcmp(s->line,"ZBK1\n") && strcmp(s->line,"ZBK2\n") && strcmp(s->line,"ZBK3\n") &&
                strcmp(s->line,"ZBK4\n"))
                s->broken = 1;
            s->checksum = 2166136261u;
        } else if (s->line[0] == '#') {
            if (s->used != 10) {s->broken=1; break;}
            uint32_t expected = 0;
            for (int i=1; i<=8; ++i) {
                unsigned q = (unsigned char)s->line[i];
                if (q >= '0' && q <= '9') q -= '0';
                else if ((q|32) >= 'a' && (q|32) <= 'f') q = (q|32)-'a'+10;
                else s->broken=1;
                expected = (expected<<4) | q;
            }
            s->done = s->checksum == expected;
            if (!s->done) s->broken=1;
            continue;
        } else if (s->line[0] != 'P') {
            char *key = strchr(s->line,':');
            if (!key) {s->broken=1; break;}
            s->line[s->used-1] = 0;
            if (!packKeyValid(++key)) {s->broken=1; break;}
            unsigned slot = *nativeSlot(p,key);
            if (slot) s->conflict = p->book.rows[slot-1].key;
            s->line[s->used-1] = '\n';
        }
        for (unsigned i=0;i<s->used;++i)
            s->checksum = (s->checksum ^ (uint8_t)s->line[i]) * 16777619u;
        ++s->lines;
        s->used=0;
    }
}
