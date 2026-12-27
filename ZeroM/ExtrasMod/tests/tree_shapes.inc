// Synthetic variations of four common tree shapes. Build wood before
// placing leaves so a crown cannot overwrite a log on another branch.
static void canopy(int type, int x, int y, int z)
{
    int leaves = ((type >> 4) == 17 ? 18 : 161) * 16 + (type & 3);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dz = -1; dz <= 1; ++dz) {
            int &cell = block(x+dx,y+1,z+dz);
            if (!cell) cell = leaves | (dx == dz ? 8 : 0);
        }
}

static void expectAllWood(int wood)
{
    int logs = 0;
    for (const auto &cell : blocks)
        if ((cell.second & ~12) == wood) ++logs;
    expectTree(logs);
    for (const auto &cell : blocks)
        assert((cell.second & ~12) != wood);
}

static int testForks()
{
    // Split the trunk into two branches of different lengths. Rotate
    // around a corner shared by four chunks, including negative Z.
    const int dx[] = {1,0,-1,0}, dz[] = {0,1,0,-1};
    int cases = 0;
    for (int dir=0; dir<4; ++dir) for (int turn=1; turn<4; ++turn)
        for (int a=1; a<=3; ++a) for (int b=1; b<=3; ++b)
            for (int h=2; h<=7; ++h) {
                start(258,15,67,-16);
                trunk(ACACIA,h);
                int branch = (dir + turn) % 4;
                for (int j=1; j<=a; ++j)
                    block(j*dx[dir],h-1+j,j*dz[dir]) = ACACIA;
                for (int j=1; j<=b; ++j)
                    block(j*dx[branch],h-2+j,j*dz[branch]) = ACACIA;
                canopy(ACACIA,a*dx[dir],h-1+a,a*dz[dir]);
                canopy(ACACIA,b*dx[branch],h-2+b,b*dz[branch]);
                expectAllWood(ACACIA);
                ++cases;
            }
    return cases;
}

static int testBroadTrunks()
{
    // For a 2x2 trunk, (0,0) in local coordinates is always the corner
    // harvested first. Change the other three corners on each iteration.
    const int dx[] = {1,0,-1,0}, dz[] = {0,1,0,-1};
    int cases = 0;
    for (int i : {-1,1}) for (int j : {-1,1}) for (int dir=0; dir<4; ++dir)
        for (int h=6; h<=9; ++h) for (int bend=0; bend<3; ++bend)
            for (int length=1; length<=4; ++length) {
                start(279,-17,65,16);
                for (int x : {0,i}) for (int z : {0,j}) {
                    trunk(DARK,h-bend,x,z);
                    for (int k=1; k<=bend; ++k)
                        block(x+dx[dir]*k,h-bend-1+k,z+dz[dir]*k) = DARK;
                }
                for (int k=0; k<length; ++k) block(-i,h-2-k,-j) = DARK;
                for (int x : {0,i}) for (int z : {0,j})
                    canopy(DARK,x+dx[dir]*bend,h-1,z+dz[dir]*bend);
                expectAllWood(DARK);
                ++cases;
            }
    return cases;
}

static int testJungleBranches()
{
    // Vary the approach angle and spiral the short limbs up the trunk.
    int cases = 0;
    for (int i : {-1,1}) for (int j : {-1,1})
        for (int h : {10,12,16,21,31}) for (int angle=0; angle<360; angle+=10) {
            start(279,-17,65,16);
            for (int x : {0,i}) for (int z : {0,j})
                trunk(JUNGLE,h-(x || z),x,z);
            double radians = angle * 3.14159265 / 180;
            for (int y=h-2; y>h/2; y-=3) {
                for (int k=0; k<=4; ++k) {
                    int x = i*int(1.5 + std::cos(radians)*k);
                    int z = j*int(1.5 + std::sin(radians)*k);
                    block(x,y-3+k/2,z) = JUNGLE;
                }
                radians += 2.39996323;
            }
            canopy(JUNGLE,0,h-1,0);
            expectAllWood(JUNGLE);
            ++cases;
        }
    return cases;
}

static int testOakBranches()
{
    int cases = 0;
    for (int dx=-4; dx<=4; ++dx) for (int dz=-4; dz<=4; ++dz) {
        int n = std::max(std::abs(dx),std::abs(dz));
        if (!n) continue;
        for (int h=5; h<=12; ++h) {
            start(258,-15,75,15);
            trunk(OAK,h);
            for (int j=1; j<=n; ++j) {
                int x = int(std::round(double(j*dx)/n));
                int z = int(std::round(double(j*dz)/n));
                block(x,h-3+j/2,z) = OAK | (std::abs(x) >= std::abs(z) ? 4 : 8);
            }
            canopy(OAK,0,h-1,0);
            canopy(OAK,dx,h-3+n/2,dz);
            if (n<=3) canopy(OAK,dx,h-4+n/2,dz);
            expectAllWood(OAK);
            ++cases;
        }
    }
    return cases;
}
