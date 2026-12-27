// breadth-first from the extracting pipe: pipes nearest first, then the containers touching them
static void walk(void *level, int sx, int sy, int sz, int sources)
{
    PullLayout &cached = layoutSlot(pullLayouts,level,sx,sy,sz);
    LayoutQuery q(cached.layout,pullStats,level);
    if (q.matches((uint32_t)sources,48 + (layoutHash(sx,sy,sz) & 15)) && isItemPipe(q.variant(sx,sy,sz))) {
        ++pullStats.hits;
        net.nPipes = cached.pipes;
        net.nDests = cached.count;
        sceClibMemcpy(net.dests,cached.dest,cached.count * sizeof(Dest));
        return;
    }
    q.start(sx,sy,sz,(uint32_t)sources);
    net.nPipes = net.nDests = 0;
    if (!isItemPipe(q.variant(sx,sy,sz)))
        return;
    net.pipes[net.nPipes++] = {sx, sy, sz};
    for (int i = 0; i < net.nPipes; i++) {
        BlockPos p = net.pipes[i];
        int mask = i ? pullMask(level,p,q.variant(p.x,p.y,p.z)) : sources;
        for (int d = 0; d < 6; d++) {
            int x = p.x + DX[d], y = p.y + DY[d], z = p.z + DZ[d];
            int code = q.read(x,y,z);
            if (code < 0)
                continue;
            if ((code >> 4) == PIPE_ID && isItemPipe(code & 15)) {
                if (net.nPipes < MAX_PIPES && !visited(net.nPipes, x, y, z))
                    net.pipes[net.nPipes++] = {x, y, z};
                continue;
            }
            if ((code >> 4) == PIPE_ID || (mask & (1<<d)) || net.nDests >= MAX_DESTS) continue;
            bool dup = false;
            for (int k = 0; k < net.nDests; k++)
                dup |= net.dests[k].x == x && net.dests[k].y == y && net.dests[k].z == z;
            if (dup) continue;
            bool source = false;
            for (int k=0;k<6;++k)
                if ((sources & (1<<k)) && x==sx+DX[k] && y==sy+DY[k] && z==sz+DZ[k]) source=true;
            if (source) continue;
            // q.read already excluded our own blocks, including drives.
            SharedPtr c = containerAtAny(level, x, y, z);
            if (c.ptr)
                net.dests[net.nDests++] = {x, z, uint8_t(y), uint8_t(opposite(d))};
            release(c);
        }
    }
    cached.pipes = net.nPipes;
    cached.count = net.nDests;
    sceClibMemcpy(cached.dest,net.dests,net.nDests * sizeof(Dest));
    q.publish();
}
