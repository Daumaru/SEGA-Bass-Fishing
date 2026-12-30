#define WIN32_LEAN_AND_MEAN
#include <windows.h>

BOOL PatchBytes(BYTE* base, DWORD imgSize, DWORD rva, const BYTE* expected, const BYTE* patch, DWORD len);
#ifdef ENABLE_LOG
void LogMsg(const char* msg);
void LogHex(const char* prefix, DWORD val);
#endif

static const DWORD kPracticeLuresRva = 0x1488B38;
static const DWORD kOriginalLuresRva = 0x1488C98;
static const DWORD kGameModeRva     = 0x148FF34;
static const DWORD kActiveLuresRva  = 0x1493AF0;

static BYTE* g_base = NULL;
static volatile LONG g_stop = 0;
static int g_unlockMode = 0;

static void EnsureLureInList(INT32* list, INT32 lureId) {
    if (!list || *list == -1) return;
    int i = 0;
    for (; i < 16; ++i) {
        if (list[i] == lureId) return;
        if (list[i] == -1) break;
    }
    if (i < 16) {
        list[i] = lureId;
        list[i + 1] = -1;
    }
}

static void UnlockAllInList(INT32* list) {
    for (INT32 id = 0; id < 16; ++id) {
        EnsureLureInList(list, id);
    }
}

static DWORD WINAPI UnlockAllThread(LPVOID) {
    INT32* practice = (INT32*)(g_base + kPracticeLuresRva);
    INT32* original = (INT32*)(g_base + kOriginalLuresRva);
    INT32* active   = (INT32*)(g_base + kActiveLuresRva);
    INT32* gameMode = (INT32*)(g_base + kGameModeRva);

    while (!g_stop) {
        UnlockAllInList(practice);
        UnlockAllInList(original);

        INT32 mode = *gameMode;
        if (g_unlockMode >= 2 && mode == 0 && *active != -1) {
            EnsureLureInList(active, 3);
            EnsureLureInList(active, 7);
            EnsureLureInList(active, 8);
        } else if ((mode == 1 || mode == 2) && *active != -1) {
            UnlockAllInList(active);
        }

        Sleep(50);
    }
    return 0;
}

static BOOL InBounds(DWORD imgSize, DWORD rva, DWORD size) {
    return rva <= imgSize && size <= imgSize - rva;
}

void InitLures(BYTE* base, DWORD imgSize, BOOL fixGrid, int unlockMode) {
    if (fixGrid) {
        static const DWORD gridRvas[] = {
            0x086A2B, 0x086A40, 0x086BDF,
            0x08778D, 0x0877D5, 0x087834, 0x087878
        };
        const BYTE exp14 = 0x0E;
        const BYTE pat16 = 0x10;
        for (DWORD i = 0; i < sizeof(gridRvas) / sizeof(gridRvas[0]); ++i) {
            PatchBytes(base, imgSize, gridRvas[i], &exp14, &pat16, 1);
        }

        const BYTE expX[4] = { 0x00, 0x80, 0x80, 0x43 }; // 257.0f
        const BYTE patX[4] = { 0x00, 0x00, 0x75, 0x43 }; // 245.0f
        PatchBytes(base, imgSize, 0x1B2F04, expX, patX, 4);

        const BYTE expY[4] = { 0x00, 0x80, 0xCE, 0x43 }; // 413.0f
        const BYTE patY[4] = { 0x00, 0x00, 0xDE, 0x43 }; // 444.0f
        PatchBytes(base, imgSize, 0x1B2F10, expY, patY, 4);

        if (unlockMode == 0) {
            const BYTE expCap = 0x07;
            const BYTE patCap = 0x09;
            PatchBytes(base, imgSize, 0x0EA1B5, &expCap, &patCap, 1);
        }
    }

    if (unlockMode >= 1) {
        if (!InBounds(imgSize, kPracticeLuresRva, 17 * 4) ||
            !InBounds(imgSize, kOriginalLuresRva, 17 * 4) ||
            !InBounds(imgSize, kActiveLuresRva, 17 * 4) ||
            !InBounds(imgSize, kGameModeRva, 4)) {
#ifdef ENABLE_LOG
            LogMsg("UnlockAll globals out of image bounds");
#endif
            return;
        }

        const BYTE expOrigCap = 0x07;
        const BYTE patOrigCap = 0x00;
        PatchBytes(base, imgSize, 0x0EA1B5, &expOrigCap, &patOrigCap, 1);

        if (unlockMode >= 2) {
            const BYTE expArcadeCap = 0x04;
            const BYTE patArcadeCap = 0x01;
            PatchBytes(base, imgSize, 0x0EA167, &expArcadeCap, &patArcadeCap, 1);
        }

        g_base = base;
        g_unlockMode = unlockMode;
        HANDLE th = CreateThread(NULL, 0, UnlockAllThread, NULL, 0, NULL);
        if (th) {
            CloseHandle(th);
#ifdef ENABLE_LOG
            LogMsg("UnlockAll thread started");
#endif
        }
    }
}

void ShutdownLures() {
    InterlockedExchange(&g_stop, 1);
}
