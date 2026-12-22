// A controller may replace its models while the Scout is parked. Restore
// only objects still reached from the original live Scout or linked horse.
// Never follow saved model/record pointers after their owners have gone.
static volatile LONG g_hideModels = 1, g_visibilityPending = 0;
static SRWLOCK g_visibilityLock = SRWLOCK_INIT;
static Transfer::Actor g_hiddenWho = {};
struct HiddenModel { uint8_t* model; uint32_t flag, mask[3]; };
struct HiddenDisplay { uint8_t* rec; uint32_t flags; float fade[3]; };
static HiddenModel g_models[40];
static HiddenDisplay g_displays[4];
static int g_modelCount = 0, g_displayCount = 0;

// A streaming placeholder can have a body reference before the model exists.
static bool HasBody(uint8_t* ch) {
    __try {
        uint8_t* ctl = *(uint8_t**)(ch+0xb00);
        if (!ctl || *(uintptr_t*)ctl != g_base+kRvaControllerVt) return false;
        uint8_t* vis = *(uint8_t**)(ctl+0x308);
        if (!vis || *(uintptr_t*)vis != g_base+kRvaVisualVt || *(uint8_t**)(vis+8) != ctl) return false;
        uint8_t* inst = *(uint8_t**)(vis+0x40);
        uint8_t* ref = inst ? *(uint8_t**)(inst+0xe0) : nullptr;
        uint8_t* model = ref ? *(uint8_t**)(ref+0x28) : nullptr;
        return model && *(uintptr_t*)model == g_base+kRvaModelVt;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static void ModelVisibility(uint8_t* ref, bool hide) {
    if (!VisualPointer(ref)) return;
    __try {
        uint8_t* m = *(uint8_t**)(ref+0x28);
        if (!VisualPointer(m) || *(uintptr_t*)m != g_base+kRvaModelVt) return;
        int i = 0;
        while (i < g_modelCount && g_models[i].model != m) ++i;
        uint32_t* flags = (uint32_t*)(m+0x114);
        uint32_t* mask = (uint32_t*)(m+0x380);
        if (i == g_modelCount) {
            if (!hide || i == 40) return;
            g_models[i].model = m;
            g_models[i].flag = *flags & 0x80000000u;
            memcpy(g_models[i].mask,mask,sizeof(g_models[i].mask));
            ++g_modelCount;
        }
        if (hide) {
            mask[0] = mask[1] = mask[2] = 0;
            *flags |= 0x80000000u;
        } else {
            *flags = (*flags & 0x7fffffffu) | g_models[i].flag;
            memcpy(mask,g_models[i].mask,sizeof(g_models[i].mask));
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void VisualVisibility(uint8_t* ctl, bool hide) {
    __try {
        if (!ctl || *(uintptr_t*)ctl != g_base+kRvaControllerVt) return;
        uint8_t* vis = *(uint8_t**)(ctl+0x308);
        if (!vis || *(uintptr_t*)vis != g_base+kRvaVisualVt || *(uint8_t**)(vis+8) != ctl) return;
        uint8_t* inst = *(uint8_t**)(vis+0x40);
        if (!inst) return;
        uint8_t* rec = *(uint8_t**)(inst+0x190);
        if (VisualPointer(rec)) {
            int i = 0;
            while (i < g_displayCount && g_displays[i].rec != rec) ++i;
            uint32_t* flags = (uint32_t*)(rec+0x14);
            float* fade = (float*)(rec+0x28);
            if (hide && i == g_displayCount && i < 4) {
                g_displays[i].rec = rec;
                g_displays[i].flags = *flags & 0x30;
                memcpy(g_displays[i].fade,fade,sizeof(g_displays[i].fade));
                ++g_displayCount;
            }
            if (i < g_displayCount) {
                if (hide) {
                    *flags |= 0x30;
                    fade[0] = fade[1] = fade[2] = 0.f;
                } else {
                    *flags = (*flags & ~0x30u) | g_displays[i].flags;
                    memcpy(fade,g_displays[i].fade,sizeof(g_displays[i].fade));
                }
            }
        }
        ModelVisibility(*(uint8_t**)(inst+0xe0),hide);
        ModelVisibility(*(uint8_t**)(inst+0xe8),hide);
        for (int o = 0x278; o <= 0x3f8; o += 8) ModelVisibility(*(uint8_t**)(vis+o),hide);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void VisitScout(uint8_t* scout, bool hide) {
    __try {
        VisualVisibility(*(uint8_t**)(scout+0xb00),hide);
        uint8_t* horse = *(uint8_t**)(scout+0xb38);
        if (VisualPointer(horse) && *(uintptr_t*)(horse+0x8d0) == g_base+kRvaComponentVt &&
            *(uint8_t**)(horse+0xb38) == scout)
            VisualVisibility(*(uint8_t**)(horse+0xb00),hide);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void HideScout(uint8_t* scout) {
    if (!g_hideModels || !g_drive || scout != g_ownedScout.ch || !TryAcquireSRWLockExclusive(&g_visibilityLock)) return;
    if (g_drive && LiveScout(g_ownedScout)) {
        if (!g_hiddenWho.same(g_ownedScout)) {
            g_modelCount = g_displayCount = 0;
            g_hiddenWho = g_ownedScout;
        }
        VisitScout(scout,true);
        InterlockedExchange(&g_visibilityPending,1);
    }
    ReleaseSRWLockExclusive(&g_visibilityLock);
}
static void ShowScout(bool leaving = false) {
    if (!g_visibilityPending || !TryAcquireSRWLockExclusive(&g_visibilityLock)) return;
    if (leaving || !g_drive || !g_hideModels) {
        if (LiveScout(g_hiddenWho)) VisitScout(g_hiddenWho.ch,false);
        g_hiddenWho = {};
        g_modelCount = g_displayCount = 0;
        InterlockedExchange(&g_visibilityPending,0);
    }
    ReleaseSRWLockExclusive(&g_visibilityLock);
}
static void RestoreVisibilityTick() {
    if (g_visibilityPending && (!g_drive || !g_hideModels)) ShowScout();
}
