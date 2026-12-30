#define WIN32_LEAN_AND_MEAN
#include <windows.h>

void InitLures(BYTE* base, DWORD imgSize, BOOL fixGrid, int unlockMode);
void ShutdownLures();
void InitController(BYTE* base, DWORD imgSize, const char* iniPath, BOOL fixAnalog, BOOL enableRumble);
void ShutdownController();

static DWORD StrLen(const char* s) {
    DWORD n = 0;
    while (s[n]) ++n;
    return n;
}

static BOOL StrICmp(const char* a, const char* b) {
    for (DWORD i = 0; ; ++i) {
        char ca = a[i];
        char cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return FALSE;
        if (ca == '\0') return TRUE;
    }
}

static BOOL BuildSiblingPath(HMODULE mod, const char* ext, char* out, DWORD cap) {
    DWORD len = GetModuleFileNameA(mod, out, cap);
    if (len == 0 || len >= cap) return FALSE;

    int dot = -1;
    int slash = -1;
    for (DWORD i = 0; i < len; ++i) {
        if (out[i] == '\\' || out[i] == '/') slash = (int)i;
        else if (out[i] == '.') dot = (int)i;
    }

    DWORD pos = (dot > slash) ? (DWORD)dot : len;
    DWORD extLen = StrLen(ext);
    if (pos + extLen + 1 > cap) return FALSE;

    for (DWORD i = 0; i <= extLen; ++i) {
        out[pos + i] = ext[i];
    }
    return TRUE;
}

#ifdef ENABLE_LOG
static char g_logPath[MAX_PATH];
static BOOL g_logReady = FALSE;

static void InitLog(HMODULE mod) {
    if (!BuildSiblingPath(mod, ".log", g_logPath, MAX_PATH)) return;
    HANDLE f = CreateFileA(g_logPath, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        CloseHandle(f);
        g_logReady = TRUE;
    }
}

void LogMsg(const char* msg) {
    if (!g_logReady || !msg) return;
    HANDLE f = CreateFileA(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(f, msg, StrLen(msg), &written, NULL);
    WriteFile(f, "\r\n", 2, &written, NULL);
    CloseHandle(f);
}

void LogHex(const char* prefix, DWORD val) {
    char buf[128];
    DWORD p = 0;
    while (prefix && prefix[p] && p < 110) {
        buf[p] = prefix[p];
        ++p;
    }
    buf[p++] = '0';
    buf[p++] = 'x';
    for (int i = 28; i >= 0; i -= 4) {
        BYTE nib = (BYTE)((val >> i) & 0xF);
        buf[p++] = (nib < 10) ? (char)('0' + nib) : (char)('A' + nib - 10);
    }
    buf[p] = '\0';
    LogMsg(buf);
}
#endif

static BOOL IsTargetGameExe() {
    char path[MAX_PATH];
    DWORD len = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return FALSE;

    const char* name = path;
    for (DWORD i = 0; i < len; ++i) {
        if (path[i] == '\\' || path[i] == '/') name = path + i + 1;
    }
    return StrICmp(name, "SEGA Bass Fishing.exe");
}

static DWORD GetModuleImageSize(BYTE* base) {
    if (!base) return 0;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    return nt->OptionalHeader.SizeOfImage;
}

BOOL PatchBytes(BYTE* base, DWORD imgSize, DWORD rva, const BYTE* expected, const BYTE* patch, DWORD len) {
    if (!base || !patch || len == 0) return FALSE;
    if (rva > imgSize || len > imgSize - rva) {
#ifdef ENABLE_LOG
        LogHex("Patch out of bounds RVA: ", rva);
#endif
        return FALSE;
    }

    BYTE* dst = base + rva;
    if (expected) {
        for (DWORD i = 0; i < len; ++i) {
            if (dst[i] != expected[i]) {
#ifdef ENABLE_LOG
                LogHex("Patch mismatch RVA: ", rva);
#endif
                return FALSE;
            }
        }
    }

    DWORD oldProt = 0;
    if (!VirtualProtect(dst, len, PAGE_EXECUTE_READWRITE, &oldProt)) {
#ifdef ENABLE_LOG
        LogHex("VirtualProtect failed RVA: ", rva);
#endif
        return FALSE;
    }

    for (DWORD i = 0; i < len; ++i) {
        dst[i] = patch[i];
    }
    FlushInstructionCache(GetCurrentProcess(), dst, len);
    VirtualProtect(dst, len, oldProt, &oldProt);

#ifdef ENABLE_LOG
    LogHex("Patched RVA: ", rva);
#endif
    return TRUE;
}

static void EnsureDefaultIni(const char* iniPath) {
    if (GetFileAttributesA(iniPath) != INVALID_FILE_ATTRIBUTES) return;

    static const char kDefaultIni[] =
        "[Settings]\r\n"
        "; 0 = Original 14-slot Tackle Box grid and disabled secret lure unlocks\r\n"
        "; 1 = Expanded 16-slot Tackle Box grid and restored Yukawa & Segata unlocks\r\n"
        "lure_grid=1\r\n"
        "\r\n"
        "; 0 = Unlock all lures normally through progression\r\n"
        "; 1 = All 16 lures unlocked from the start (Original and Practice)\r\n"
        "; 2 = All lures unlocked from the start (Original, Practice, and Arcade)\r\n"
        "unlock_lures=0\r\n"
        "\r\n"
        "; 0 = Original capped triggers and dual-trigger digital snap\r\n"
        "; 1 = Full analog trigger range without dual-trigger snap\r\n"
        "analog=1\r\n"
        "\r\n"
        "; 0 = Original disabled vibration\r\n"
        "; 1 = Restored Dreamcast vibration (syncs with the in-game Vibration setting)\r\n"
        "rumble=1\r\n";

    HANDLE f = CreateFileA(iniPath, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(f, kDefaultIni, sizeof(kDefaultIni) - 1, &written, NULL);
        CloseHandle(f);
    }
}

extern "C" BOOL WINAPI DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        if (!IsTargetGameExe()) return FALSE;
        DisableThreadLibraryCalls(hModule);

#ifdef ENABLE_LOG
        InitLog(hModule);
        LogMsg("Bass attached");
#endif

        char iniPath[MAX_PATH];
        iniPath[0] = '\0';
        BOOL fixGrid = TRUE;
        int unlockMode = 0;
        BOOL fixAnalog = TRUE;
        BOOL enableRumble = TRUE;
        if (BuildSiblingPath(hModule, ".ini", iniPath, MAX_PATH)) {
            EnsureDefaultIni(iniPath);
            fixGrid = GetPrivateProfileIntA("Settings", "lure_grid", 1, iniPath) != 0;
            unlockMode = (int)GetPrivateProfileIntA("Settings", "unlock_lures", 0, iniPath);
            fixAnalog = GetPrivateProfileIntA("Settings", "analog", 1, iniPath) != 0;
            enableRumble = GetPrivateProfileIntA("Settings", "rumble", 1, iniPath) != 0;
        }

        BYTE* base = (BYTE*)GetModuleHandleA(NULL);
        DWORD imgSize = GetModuleImageSize(base);
        if (!base || imgSize == 0) {
#ifdef ENABLE_LOG
            LogMsg("Invalid module image");
#endif
            return TRUE;
        }

        InitLures(base, imgSize, fixGrid, unlockMode);
        InitController(base, imgSize, iniPath, fixAnalog, enableRumble);
    } else if (reason == DLL_PROCESS_DETACH) {
        ShutdownController();
        ShutdownLures();
    }
    return TRUE;
}
