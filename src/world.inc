// An enemy may use the very same motion bank as the chosen form. Observe
// campaign actors in their existing update, including before a shift, so the
// mod can leave the bank's AI transitions and story events alone.
static volatile LONG64 g_seenBank[64] = {};
static bool SharedBank(int group) {
    if (group <= 0 || group >= 64) return false;
    const uint64_t tick = (uint64_t)g_seenBank[group];
    return (tick >> 32) == WorldId() && GetTickCount()-(DWORD)tick <= 3000u;
}
static bool IsCorpse(const uint8_t* c);
static uint16_t TypeGroup(uint16_t type);
static void MarkBank(int group, LONG64 now) {
    if (group > 0 && group < 64) InterlockedExchange64(&g_seenBank[group],now);
}
static volatile LONG g_worldTrace = 0;
static volatile LONG g_countFrame = 0, g_worldEnemies = 0, g_worldNear = 0;
static volatile LONG g_worldSpecial = 0, g_worldScoutTeam = -1;
static float g_sampleCentre[3] = {};
static void ObserveWorld(uint8_t* ch, uint16_t type, bool scout) {
    if (scout) {
        if (g_countFrame) g_worldScoutTeam = ch[0x20b];
        return;
    }
    if (type < 400 || !*(uint32_t*)(ch+0xc8) || (ch == g_ownedForm.ch && g_ownedForm.same(Identity(ch))) || IsCorpse(ch)) return;
    if (type >= 700 || type == 696) {
        const int group = type == 740 ? 24 : type == 696 || type == 892 ? 20 : NativeGroup(type);
        const LONG64 now = ((LONG64)WorldId()<<32) | GetTickCount();
        MarkBank(group,now);
        const int observed = TypeGroup(type);
        if (observed != group) MarkBank(observed,now);
    }
    if (!g_countFrame || ch[0x20b] != 1) return;
    InterlockedIncrement(&g_worldEnemies);
    if (type >= 700 || type == 696) InterlockedIncrement(&g_worldSpecial);
    const float* pos = (float*)(ch+0x60);
    const float dx = pos[0]-g_sampleCentre[0], dz = pos[2]-g_sampleCentre[2];
    if (dx*dx+dz*dz <= 10000.f*10000.f) InterlockedIncrement(&g_worldNear);
}
// Count only updates during one pool interval every two seconds. This does
// not inspect mission tables or infer cluster completion from a zero count.
static void WorldFrame(DWORD now, int mode, bool active) {
    if (!g_worldTrace) return;
    static DWORD last = 0;
    if (InterlockedExchange(&g_countFrame,0) && active)
        CombatLog("world: area=%u mode=%d form=%u team=%ld enemies=%ld within100m=%ld special=%ld",
            WorldId(),mode,(unsigned)(g_drive ? g_ownedForm.type : 0),
            g_worldScoutTeam,g_worldEnemies,g_worldNear,g_worldSpecial);
    if (!active || now-last < 2000) return;
    Transfer::Sample scout;
    if (!g_scoutView.read(scout,false)) return;
    last = now;
    memcpy(g_sampleCentre,scout.pos,sizeof(g_sampleCentre));
    g_worldScoutTeam = -1;
    g_worldEnemies = g_worldNear = g_worldSpecial = 0;
    InterlockedExchange(&g_countFrame,1);
}
