// What a blow of the form shows on a Titan: the damage in the game's own numbers. Blood is the game's own affair; the mod adds none.
// - Numbers: FUN_1433f8880(record) puts an entry into the queue of the battle HUD (*(exe+0x3f9afa8)+0x68, 16 number widgets of layout 31h); the game draws them at that place in the world for 1.25 s. Record of 0x30 bytes:
//   +00 damage (it shows at most 99999), +10 place in cm, +20 colour 0..2, +23 the great number with the burst around it (what a nape hit gets), +24 the middle size.
static const uintptr_t kRvaDmgAdd = 0x33f8880;
struct DmgRec { uint32_t n, a; uint64_t b; float p[4]; uint8_t col, hud, still, big, mid, f5, f6, f7; uint64_t z; }; static_assert(sizeof(DmgRec) == 0x30, "DmgRec");
static volatile LONG g_dmgOn = 1; static int g_dmgN = 0;
static void DmgShow(const float* p, uint32_t n, bool big) {
    static const uint8_t sig[12] = { 0x48, 0x83, 0xEC, 0x08, 0x4C, 0x8B, 0x05, 0x1D, 0x27, 0xBA, 0x00, 0x4C }; static int ok = -1; if (!g_dmgOn) return;
    __try { if (ok < 0) { ok = !memcmp((const void*)(g_base + kRvaDmgAdd), sig, 12); if (!ok) Log("damage numbers: not in this version of the game"); } if (!ok) return;
        alignas(16) DmgRec r = {}; r.n = n; r.p[0] = p[0]; r.p[1] = p[1]; r.p[2] = p[2]; r.p[3] = 1.f; r.big = big; r.mid = !big; ((void (*)(DmgRec*))(g_base + kRvaDmgAdd))(&r); g_dmgN++; } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; Log("damage numbers: fault, switched off"); }
}
static float StR(float a, float b) { static uint32_t s = 0x9E3779B9u ^ GetTickCount(); s ^= s << 13; s ^= s >> 17; s ^= s << 5; return a + (b - a) * ((s & 0xFFFFFF) / 16777216.f); }
