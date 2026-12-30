#define WIN32_LEAN_AND_MEAN
#include <windows.h>

BOOL PatchBytes(BYTE* base, DWORD imgSize, DWORD rva, const BYTE* expected, const BYTE* patch, DWORD len);
#ifdef ENABLE_LOG
void LogMsg(const char* msg);
#endif

struct XInputVibration {
    WORD wLeftMotorSpeed;
    WORD wRightMotorSpeed;
};

typedef DWORD (WINAPI *XInputSetStateFn)(DWORD dwUserIndex, XInputVibration* pVibration);
typedef void (__cdecl *UpdateVibFn)(int port);

static const DWORD kLtScaleRva          = 0x1B9B88;
static const DWORD kRtScaleInstrRva     = 0x1069B4;
static const DWORD kTrigSnapRva         = 0x1069C6;

static const DWORD kXInputSetStateIatRva = 0x1A928C;
static const DWORD kVibOptFlagRva        = 0x148A6B0;
static const DWORD kSetupVibTestTimerRva = 0x2735514;
static const DWORD kVibTestTimerRva      = 0x274BB50;
static const DWORD kMotor0TableRva       = 0x274BB84;
static const DWORD kMotor1TableRva       = 0x274BBA2;
static const DWORD kUpdateVibCallRva     = 0x0F9BF1;
static const DWORD kUpdateVibFnRva       = 0x0F9F10;
static const DWORD kGameStateRva         = 0x148FF5C;
static const DWORD kLureWaterRva         = 0x1490890;
static const DWORD kFishPhaseRva         = 0x1490894;

static BYTE* g_base = NULL;
static UpdateVibFn g_origUpdateVib = NULL;
static WORD g_lastLeft = 0;
static WORD g_lastRight = 0;
static BOOL g_castArmed = FALSE;
static DWORD g_splashFrames = 0;
static BOOL g_rumbleActive = FALSE;
static BYTE g_initRumble = 1;
static BOOL g_initedFlag = FALSE;
static BYTE g_lastVibFlag = 0;
static char g_iniPath[MAX_PATH];

static void CopyStr(char* dst, const char* src, DWORD cap) {
    if (!dst || cap == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    DWORD i = 0;
    for (; i + 1 < cap && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

static BOOL InBounds(DWORD imgSize, DWORD rva, DWORD size) {
    return rva <= imgSize && size <= imgSize - rva;
}

static void ResetRumbleState() {
    g_splashFrames = 0;
}

static void ApplyRumble(WORD left, WORD right) {
    if (!g_base) return;
    if (left == g_lastLeft && right == g_lastRight) return;

    XInputSetStateFn fn = *(XInputSetStateFn*)(g_base + kXInputSetStateIatRva);
    if (!fn) return;

    g_lastLeft = left;
    g_lastRight = right;

    XInputVibration vib;
    vib.wLeftMotorSpeed = left;
    vib.wRightMotorSpeed = right;
    for (DWORD i = 0; i < 4; ++i) {
        fn(i, &vib);
    }
}

static DWORD ScanMaxMotorPower(const BYTE* table) {
    DWORD maxPow = 0;
    for (int i = 0; i < 10; ++i) {
        const BYTE* slot = table + i * 3;
        if ((signed char)slot[1] > 0) {
            DWORD p = slot[0];
            if (p > 15) p = 15;
            if (p > maxPow) maxPow = p;
        }
    }
    return maxPow;
}

static void __cdecl HookUpdateVibration(int port) {
    static const WORD kM1Left[16] = {
        0, 0, 0, 8000, 18000, 26000, 44000, 48000,
        52000, 55000, 58000, 60000, 62000, 63500, 64500, 65535
    };
    static const WORD kM1Right[16] = {
        0, 9000, 13000, 18000, 28000, 36000, 52000, 55000,
        58000, 60000, 62000, 63000, 64000, 64500, 65000, 65535
    };

    if (!g_initedFlag) {
        *(BYTE*)(g_base + kVibOptFlagRva) = g_initRumble;
        g_lastVibFlag = g_initRumble;
        g_initedFlag = TRUE;
    }

    DWORD state = *(DWORD*)(g_base + kGameStateRva);
    DWORD phase = *(DWORD*)(g_base + kFishPhaseRva);
    DWORD water = *(DWORD*)(g_base + kLureWaterRva);
    if (state != 6) {
        g_castArmed = FALSE;
    } else if (water == 0 && (phase == 0 || phase == 1 || phase == 3)) {
        g_castArmed = TRUE;
    } else if (g_castArmed && water != 0 && (phase == 1 || phase == 2 || phase == 3)) {
        g_splashFrames = 14;
        g_castArmed = FALSE;
    }

    BYTE enabled = *(BYTE*)(g_base + kVibOptFlagRva);
    if (enabled != g_lastVibFlag) {
        g_lastVibFlag = enabled;
        if (g_iniPath[0]) {
            WritePrivateProfileStringA("Settings", "rumble", enabled ? "1" : "0", g_iniPath);
        }
    }

    if (!enabled) {
        ResetRumbleState();
        ApplyRumble(0, 0);
        g_origUpdateVib(port);
        return;
    }

    DWORD max0 = ScanMaxMotorPower(g_base + kMotor0TableRva);
    DWORD max1 = ScanMaxMotorPower(g_base + kMotor1TableRva);

    DWORD left = kM1Left[max1];
    DWORD right = kM1Right[max1];

    if (max0 > 0) {
        DWORD left0 = 16000 + (max0 - 1) * 3538;
        if (left0 > 65535) left0 = 65535;
        DWORD right0 = left0 / 2;
        if (left0 > left) left = left0;
        if (right0 > right) right = right0;
    }

    if (g_splashFrames > 0) {
        DWORD splashL = 12000;
        DWORD splashR = 8000;
        if (g_splashFrames >= 11) {
            splashL = 34000;
            splashR = 24000;
        } else if (g_splashFrames >= 6) {
            splashL = 22000;
            splashR = 14000;
        }
        --g_splashFrames;
        if (left < splashL) left = splashL;
        if (right < splashR) right = splashR;
    }

    DWORD* testTimer = (DWORD*)(g_base + kVibTestTimerRva);
    if (*testTimer > 0) {
        --(*testTimer);
        if (left < 36000) left = 36000;
        if (right < 36000) right = 36000;
    }

    DWORD* setupTestTimer = (DWORD*)(g_base + kSetupVibTestTimerRva);
    if (*setupTestTimer > 0) {
        --(*setupTestTimer);
        if (left < 36000) left = 36000;
        if (right < 36000) right = 36000;
    }

    ApplyRumble((WORD)left, (WORD)right);
    g_origUpdateVib(port);
}

struct BytePatch {
    DWORD rva;
    DWORD len;
    BYTE exp[6];
    BYTE pat[6];
};

static void ApplyAnalogStickPatches(BYTE* base, DWORD imgSize) {
    static const BytePatch patches[] = {
        { 0x1067A8, 6, { 0x81, 0xC9, 0x80, 0x00, 0x00, 0x00 }, { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 } },
        { 0x1067F9, 3, { 0x83, 0xC9, 0x40 },                   { 0x90, 0x90, 0x90 } },
        { 0x106841, 3, { 0x83, 0xC9, 0x20 },                   { 0x90, 0x90, 0x90 } },
        { 0x10688F, 3, { 0x83, 0xC9, 0x10 },                   { 0x90, 0x90, 0x90 } },
        { 0x199F2C, 5, { 0x83, 0xF8, 0xFF, 0x75, 0x0A },       { 0xEB, 0x1C, 0x90, 0x90, 0x90 } },
        { 0x199F70, 5, { 0x83, 0xF8, 0x01, 0x75, 0x0A },       { 0xEB, 0x1C, 0x90, 0x90, 0x90 } },
        { 0x199C98, 5, { 0xBE, 0xA9, 0x1E, 0x00, 0x00 },       { 0xBE, 0x3D, 0x0A, 0x00, 0x00 } },
        { 0x199CB7, 5, { 0xBE, 0x57, 0xE1, 0xFF, 0xFF },       { 0xBE, 0xC3, 0xF5, 0xFF, 0xFF } },
        { 0x199CFD, 5, { 0xBE, 0xA9, 0x1E, 0x00, 0x00 },       { 0xBE, 0x3D, 0x0A, 0x00, 0x00 } },
        { 0x199D19, 5, { 0xBE, 0x57, 0xE1, 0xFF, 0xFF },       { 0xBE, 0xC3, 0xF5, 0xFF, 0xFF } },
        { 0xFB798C, 4, { 0x8F, 0xC2, 0x75, 0x3E },             { 0x0A, 0xD7, 0xA3, 0x3D } },
    };
    for (DWORD i = 0; i < sizeof(patches) / sizeof(patches[0]); ++i) {
        PatchBytes(base, imgSize, patches[i].rva, patches[i].exp, patches[i].pat, patches[i].len);
    }
}

void InitController(BYTE* base, DWORD imgSize, const char* iniPath, BOOL fixAnalog, BOOL enableRumble) {
    CopyStr(g_iniPath, iniPath, MAX_PATH);
    g_initRumble = enableRumble ? 1 : 0;

    if (fixAnalog) {
        const BYTE exp170[8] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x65, 0x40 };
        const BYTE pat255[8] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0xE0, 0x6F, 0x40 };
        if (PatchBytes(base, imgSize, kLtScaleRva, exp170, pat255, 8)) {
            DWORD scaleAddr = (DWORD)(base + kLtScaleRva);
            const BYTE expRt[6] = { 0xDC, 0x0D, 0x80, 0x9B, 0x5B, 0x00 };
            BYTE patRt[6];
            patRt[0] = 0xDC;
            patRt[1] = 0x0D;
            patRt[2] = (BYTE)(scaleAddr & 0xFF);
            patRt[3] = (BYTE)((scaleAddr >> 8) & 0xFF);
            patRt[4] = (BYTE)((scaleAddr >> 16) & 0xFF);
            patRt[5] = (BYTE)((scaleAddr >> 24) & 0xFF);
            PatchBytes(base, imgSize, kRtScaleInstrRva, expRt, patRt, 6);
        }

        const BYTE expSnap[6] = { 0x8B, 0x45, 0x08, 0x0F, 0xB7, 0x48 };
        const BYTE patSnap[6] = { 0xEB, 0x2C, 0x90, 0x90, 0x90, 0x90 };
        PatchBytes(base, imgSize, kTrigSnapRva, expSnap, patSnap, 6);

        ApplyAnalogStickPatches(base, imgSize);
    }

    if (!InBounds(imgSize, kXInputSetStateIatRva, 4) ||
        !InBounds(imgSize, kVibOptFlagRva, 1) ||
        !InBounds(imgSize, kSetupVibTestTimerRva, 4) ||
        !InBounds(imgSize, kVibTestTimerRva, 4) ||
        !InBounds(imgSize, kMotor0TableRva, 30) ||
        !InBounds(imgSize, kMotor1TableRva, 30) ||
        !InBounds(imgSize, kUpdateVibFnRva, 4) ||
        !InBounds(imgSize, kGameStateRva, 4) ||
        !InBounds(imgSize, kLureWaterRva, 4) ||
        !InBounds(imgSize, kFishPhaseRva, 4)) {
#ifdef ENABLE_LOG
        LogMsg("Rumble addresses out of image bounds");
#endif
        return;
    }

    g_base = base;
    g_origUpdateVib = (UpdateVibFn)(base + kUpdateVibFnRva);
    g_lastLeft = 0;
    g_lastRight = 0;
    g_castArmed = FALSE;
    ResetRumbleState();

    INT32 rel = (INT32)((BYTE*)&HookUpdateVibration - (base + kUpdateVibCallRva + 5));
    const BYTE expCall[5] = { 0xE8, 0x1A, 0x03, 0x00, 0x00 };
    BYTE patCall[5];
    patCall[0] = 0xE8;
    patCall[1] = (BYTE)(rel & 0xFF);
    patCall[2] = (BYTE)((rel >> 8) & 0xFF);
    patCall[3] = (BYTE)((rel >> 16) & 0xFF);
    patCall[4] = (BYTE)((rel >> 24) & 0xFF);

    if (PatchBytes(base, imgSize, kUpdateVibCallRva, expCall, patCall, 5)) {
        g_rumbleActive = TRUE;
#ifdef ENABLE_LOG
        LogMsg("Rumble hook installed");
#endif
    }
}

void ShutdownController() {
    if (g_rumbleActive && g_base) {
        ResetRumbleState();
        ApplyRumble(0, 0);
        g_rumbleActive = FALSE;
    }
}
