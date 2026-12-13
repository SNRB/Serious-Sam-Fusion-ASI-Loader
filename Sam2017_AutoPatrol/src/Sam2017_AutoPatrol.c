/*
 * Sam2017_AutoPatrol.asi
 * ---------------------------------------------------------------------------
 * Adds an "Auto patrol" check box to every character entity (all properties
 * derived from CPuppetProperties: Legged character, Aircraft, Turret,
 * Hovercraft, Rolling ball, Spaceship, ...) of Serious Sam Fusion 2017:
 *     Sam2017_SeriousEditor.exe  and  Sam2017_Unrestricted.exe
 * (any build whose code and type descriptions are the same where it works as
 * in the builds of 7 June 2019, 19 November 2026 and 27 November 2026: it finds
 * what it uses in the running program - see "Finding its places" below).
 *
 * Off by default. When checked, and the character has a Tactic (its own, or
 * the "Tactics holder" of the spawner that spawned it), then every time it
 * starts that tactic - normally right after it is spawned or the level
 * starts - the nearest path marker (Path marker, Enemy marker (SS1), Cover
 * marker, MultiPath marker, ...) becomes its Tactic marker, replacing any
 * marker set on the character, on the spawner or on the tactic. The tactic
 * then works exactly as before (ordered moving, random marker, ...), only the
 * first target marker is the nearest one.
 *
 * How it works (all in memory, the .exe files are not modified):
 *   1. The type description (meta data stream) that contains CPuppetProperties
 *      is copied and registered instead of the original (only the call of its
 *      registration goes to the plugin: the original stays where it is, so the
 *      other plugins of the set still read it), with a new member
 *      BOOL ep_bAutoPatrol ("Auto patrol", member ID 152) at offset 0x184
 *      (4 bytes of padding at the end of the 0x188-byte object, also padding
 *      in all 34 derived classes), added after the last member ("Active range
 *      override"), so the members stay in offset order like in every engine
 *      class. The type's format number goes from 151 to 152, so levels saved
 *      before still load (the engine converts older formats).
 *   2. The CPuppetProperties constructor (used by all derived classes) also
 *      clears offset 0x184 (new characters and old levels start unchecked).
 *   3. CPuppetEntity::InitializeFromProperties: the call of its CEntity part
 *      is redirected; afterwards the plugin notes whether the character has
 *      "Auto patrol" checked (spawned characters lose their properties right
 *      after being created, so the setting is kept per entity).
 *   4. Where CCharacterMoverManager starts a tactic, the call that resolves
 *      the tactic's own marker is redirected: for an Auto patrol character
 *      starting its own (default) tactic, the nearest marker is written to
 *      the character's en_henTacticMarker and "no marker on the tactic" is
 *      returned, so the engine continues with that marker.
 *
 * Finding its places (no build is known by number, nothing is at a fixed
 * address): the functions it calls and the three places it changes are found
 * by patterns of the code around them (sigs.h, made by tools/gen_sigs.py from
 * the six known builds), and the functions that hold them must be the same
 * code as there (their hashes, with the addresses that differ between builds
 * left out). The CPuppetProperties class, its stream and the static
 * initializer that registers it, its members and the classes derived from it,
 * the members it reads and the marker classes are read from the program's own
 * type descriptions, and checked to be as it expects. If anything is missing
 * or different, it changes nothing and says so in one message box.
 *
 * Needs an ASI loader that loads plugins when the program starts, before the
 * engine registers its types (the msimg32.dll loader of the Sam2017 mods).
 * ---------------------------------------------------------------------------
 */

#include "ap_common.h"

/* ------------------------------------------------------------------------- */
/* kernel32                                                                  */
/* ------------------------------------------------------------------------- */
#define IMPORT __declspec(dllimport)
IMPORT void *__stdcall GetModuleHandleW(const wchar_t *name);
IMPORT u32   __stdcall GetModuleFileNameW(void *mod, wchar_t *buf, u32 n);
IMPORT void *__stdcall VirtualAlloc(void *addr, u64 size, u32 type, u32 prot);
IMPORT int   __stdcall VirtualProtect(void *addr, u64 size, u32 prot, u32 *old);
IMPORT int   __stdcall FlushInstructionCache(void *proc, const void *addr, u64 size);
IMPORT void *__stdcall GetCurrentProcess(void);
IMPORT void *__stdcall CreateFileW(const wchar_t *name, u32 access, u32 share, void *sa,
                                   u32 disp, u32 flags, void *tmpl);
IMPORT int   __stdcall WriteFile(void *h, const void *buf, u32 n, u32 *written, void *ov);
IMPORT int   __stdcall CloseHandle(void *h);
IMPORT void *__stdcall LoadLibraryW(const wchar_t *name);
IMPORT void *__stdcall GetProcAddress(void *mod, const char *name);
IMPORT u32   __stdcall GetCurrentProcessId(void);
IMPORT int   __stdcall DisableThreadLibraryCalls(void *mod);
IMPORT u32   __stdcall GetLastError(void);
IMPORT u32   __stdcall GetEnvironmentVariableW(const wchar_t *name, wchar_t *buf, u32 n);
IMPORT int   __stdcall SetEnvironmentVariableW(const wchar_t *name, const wchar_t *value);
IMPORT void  __stdcall OutputDebugStringW(const wchar_t *s);

#define MEM_COMMIT              0x1000
#define MEM_RESERVE             0x2000
#define PAGE_EXECUTE_READ       0x20
#define PAGE_EXECUTE_READWRITE  0x40
#define GENERIC_WRITE           0x40000000
#define FILE_SHARE_READ         1
#define CREATE_ALWAYS           2
#define FILE_ATTRIBUTE_NORMAL   0x80
#define INVALID_HANDLE          ((void *)(i64)-1)
#define DLL_PROCESS_ATTACH      1

/* no CRT: the compiler may still emit calls to these */
void *memset(void *d, int c, u64 n)
{
    u8 *p = (u8 *)d;
    while (n--) *p++ = (u8)c;
    return d;
}
void *memcpy(void *d, const void *s, u64 n)
{
    u8 *p = (u8 *)d;
    const u8 *q = (const u8 *)s;
    while (n--) *p++ = *q++;
    return d;
}
int memcmp(const void *a, const void *b, u64 n)
{
    const u8 *p = (const u8 *)a, *q = (const u8 *)b;
    for (; n; n--, p++, q++)
        if (*p != *q) return *p < *q ? -1 : 1;
    return 0;
}
int _fltused = 0;

#define SIG_MAX_PATTERNS 16
#define SIG_MAX_BYTES 512
#include "sam2017_sig.h"
#include "sam2017_meta.h"
#include "sigs.h"

/* ------------------------------------------------------------------------- */
/* small helpers                                                             */
/* ------------------------------------------------------------------------- */
static u32 wlen(const wchar_t *s) { u32 n = 0; while (s[n]) n++; return n; }

static void wcat(wchar_t *d, u32 cap, const wchar_t *s)
{
    u32 n = wlen(d);
    while (*s && n + 1 < cap) d[n++] = *s++;
    d[n] = 0;
}

static void wcathex(wchar_t *d, u32 cap, u64 v)
{
    wchar_t b[20];
    int i = 0;
    b[i++] = L'0'; b[i++] = L'x';
    int started = 0;
    for (int sh = 60; sh >= 0; sh -= 4) {
        u32 nib = (u32)(v >> sh) & 15;
        if (nib || started || sh == 0) {
            b[i++] = (wchar_t)(nib < 10 ? L'0' + nib : L'A' + nib - 10);
            started = 1;
        }
    }
    b[i] = 0;
    wcat(d, cap, b);
}

static void wcatdec(wchar_t *d, u32 cap, u64 v)
{
    wchar_t b[24];
    int i = 23;
    b[i] = 0;
    do { b[--i] = (wchar_t)(L'0' + v % 10); v /= 10; } while (v);
    wcat(d, cap, b + i);
}

/* ------------------------------------------------------------------------- */
/* log file next to the plugin                                               */
/* ------------------------------------------------------------------------- */
static wchar_t g_plugPath[520];     /* full path of this .asi */
static wchar_t g_plugName[128];     /* file name only         */
static wchar_t g_log[8192];

static void Log(const wchar_t *s) { wcat(g_log, 8192, s); }
static void LogHex(const wchar_t *s, u64 v) { Log(s); wcathex(g_log, 8192, v); }

static void LogFlush(void)
{
    wchar_t path[540];
    path[0] = 0;
    wcat(path, 540, g_plugPath);
    u32 n = wlen(path);
    while (n && path[n - 1] != L'.' && path[n - 1] != L'\\' && path[n - 1] != L'/') n--;
    if (n && path[n - 1] == L'.') path[n - 1] = 0;   /* strip extension */
    wcat(path, 540, L".log");
    void *h = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS,
                          FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE) return;
    /* write as UTF-8 (all text is ASCII here) */
    static char buf[8192];
    u32 len = 0;
    for (u32 i = 0; g_log[i] && len < sizeof(buf); i++) {
        wchar_t c = g_log[i];
        if (c == L'\n') { if (len + 2 > sizeof(buf)) break; buf[len++] = '\r'; buf[len++] = '\n'; }
        else buf[len++] = (char)(c < 128 ? c : '?');
    }
    u32 wr;
    WriteFile(h, buf, len, &wr, 0);
    CloseHandle(h);
    OutputDebugStringW(g_log);
}

static void Message(const wchar_t *text)
{
    /* one message box per process, even if several copies are installed
       (the variable name holds the process ID: child processes inherit the
       environment, but must still be able to warn on their own) */
    wchar_t var[64], tmp[4];
    var[0] = 0;
    wcat(var, 64, L"SAM2017_AP_WARNED_");
    wcatdec(var, 64, GetCurrentProcessId());
    if (GetEnvironmentVariableW(var, tmp, 4)) return;
    SetEnvironmentVariableW(var, L"1");
    void *u32dll = LoadLibraryW(L"user32.dll");
    if (!u32dll) return;
    typedef int (__stdcall *MessageBoxW_t)(void *, const wchar_t *, const wchar_t *, u32);
    MessageBoxW_t mb = (MessageBoxW_t)GetProcAddress(u32dll, "MessageBoxW");
    if (mb) mb(0, text, L"Sam2017 mods - Auto patrol", 0x30 /* MB_ICONWARNING */);
}

#include "ap_logic.h"

/* ------------------------------------------------------------------------- */
/* patching                                                                  */
/* ------------------------------------------------------------------------- */
static int Patch(u64 addr, const void *bytes, u32 n)
{
    u32 old;
    if (!VirtualProtect((void *)addr, n, PAGE_EXECUTE_READWRITE, &old)) {
        LogHex(L"VirtualProtect failed at ", addr);
        LogHex(L", error ", GetLastError());
        Log(L"\n");
        return 0;
    }
    memcpy((void *)addr, bytes, n);
    VirtualProtect((void *)addr, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)addr, n);
    return 1;
}

static int Rel32(u64 from_next, u64 to, i32 *rel)
{
    i64 d = (i64)(to - from_next);
    if (d > 0x7fffffffLL || d < -0x80000000LL) return 0;
    *rel = (i32)d;
    return 1;
}

/* target of the rel32 call/jmp at 'site' */
static u64 CallTarget(u64 site) { return site + 5 + (i64)*(const i32 *)(site + 1); }

static u8 *AllocNear(u64 base, u64 size)
{
    /* within +-2 GB of all patched code. The other Sam2017 mod plugins prefer
       the address right after the image, so start 128 MB further. */
    u64 start = (base + size + 0xFFFF) & ~0xFFFFULL;
    for (u64 a = start + 0x08000000ULL; a < start + 0x40000000ULL; a += 0x10000) {
        void *p = VirtualAlloc((void *)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p) return (u8 *)p;
    }
    for (u64 a = start; a < start + 0x08000000ULL; a += 0x10000) {
        void *p = VirtualAlloc((void *)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p) return (u8 *)p;
    }
    for (u64 a = (base - 0x10000) & ~0xFFFFULL; a > base - 0x40000000ULL; a -= 0x10000) {
        void *p = VirtualAlloc((void *)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        if (p) return (u8 *)p;
    }
    return 0;
}

static void FailMsg(const wchar_t *why, u64 addr)
{
    static wchar_t m[1024];
    m[0] = 0;
    wcat(m, 1024, g_plugName);
    wcat(m, 1024, L" was not applied to this program: ");
    wcat(m, 1024, why);
    if (addr) { wcat(m, 1024, L" (at "); wcathex(m, 1024, addr); wcat(m, 1024, L")"); }
    wcat(m, 1024, L".\n\nThe program continues without this mod.");
    Log(L"NOT APPLIED: ");
    Log(why);
    if (addr) LogHex(L" at ", addr);
    Log(L"\n");
    Message(m);
}

/* original code */
static const u8 kCtorTail[27] = {
    0x48, 0x89, 0xBB, 0x78, 0x01, 0x00, 0x00,                       /* mov [rbx+0x178],rdi            */
    0xC7, 0x83, 0x40, 0x01, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,     /* mov dword [rbx+0x140],-1       */
    0xC7, 0x83, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF };   /* mov dword [rbx+0x180],-1.0f    */
/* the same, plus  [rbx+0x184] = 0  (rdi is 0 here, rcx is free) */
static const u8 kNewCtorTail[27] = {
    0x48, 0x89, 0xBB, 0x78, 0x01, 0x00, 0x00,                       /* mov [rbx+0x178],rdi            */
    0x83, 0x8B, 0x40, 0x01, 0x00, 0x00, 0xFF,                       /* or  dword [rbx+0x140],-1       */
    0xB9, 0x00, 0x00, 0x80, 0xBF,                                   /* mov ecx,0xBF800000             */
    0x48, 0x89, 0x8B, 0x80, 0x01, 0x00, 0x00,                       /* mov [rbx+0x180],rcx  (+0x184=0) */
    0x90 };
static const u8 kInitBefore[3] = {0x48, 0x8B, 0xFA};                      /* mov rdi,rdx              */
static const u8 kInitAfter[5]  = {0x48, 0x85, 0xFF, 0x0F, 0x84};          /* test rdi,rdi ; je        */
static const u8 kTacBefore[10] = {0x48, 0x8B, 0x07, 0x8B, 0x88, 0xB4, 0x03, 0x00, 0x00, 0xE8}; /* mov rax,[rdi]; mov ecx,[rax+0x3b4]; call */
static const u8 kTacMid[3]     = {0x8B, 0x48, 0x74};                      /* mov ecx,[rax+0x74]       */
static const u8 kTacAfter[7]   = {0x48, 0x85, 0xC0, 0x48, 0x8B, 0x07, 0x74}; /* test rax,rax; mov rax,[rdi]; je */

static void Incompatible(const wchar_t *what, const char *detail)
{
    static wchar_t m[512];
    m[0] = 0;
    wcat(m, 512, L"this version of the program is not compatible with it: ");
    wcat(m, 512, what);
    if (detail) {
        u32 n = wlen(m);
        wcat(m, 512, L" (");
        n = wlen(m);
        while (*detail && n + 2 < 512) m[n++] = (wchar_t)*detail++;
        m[n] = 0;
        wcat(m, 512, L")");
    }
    wcat(m, 512, L". The program may have been updated; the plugin needs an update for it");
    FailMsg(m, 0);
}

/* the members it reads, by name: they must be where its code expects them */
typedef struct { const char *cls, *mem; u32 off; } MemberAt;
static const MemberAt kMembers[] = {
    { "CPuppetEntity", "en_henDefaultTacticEntity", OFS_DEF_TACTIC },
    { "CPuppetEntity", "en_henCurrentTacticEntity", OFS_CUR_TACTIC },
    { "CPuppetEntity", "en_henTacticMarker", OFS_TACTIC_MARKER },
    { "CPuppetEntity", "en_henIntroMarker", OFS_INTRO_MARKER },
    { "CPuppetEntity", "en_henOutroMarker", OFS_OUTRO_MARKER },
    { "CPathMarkerEntity", "en_henNextMarker", OFS_NEXT_MARKER },
    { "CPathMarkerEntity", "en_henPrevMarker", OFS_PREV_MARKER },
    { "CWorld", "wo_cenEntities", OFS_WORLD_ENTITIES },
};

/* a class derived from CPuppetProperties must leave MEMBER_OFFSET (4 bytes) free: no member there */
static int g_overlap;
static void CheckDerived(const MetaQ *c, void *ctx)
{
    (void)ctx;
    u32 n = meta_class_members(c);
    const MetaQ *m = meta_member_first(c);
    if (meta_class_size(c) < MEMBER_OFFSET + 4) g_overlap = 1;
    for (u32 i = 0; i < n; i++, m = meta_member_next(m)) {
        u32 o = meta_member_offset(m);
        if (o >= MEMBER_OFFSET - 7 && o < MEMBER_OFFSET + 4) g_overlap = 1;   /* (an 8-byte member at 0x180 ends there) */
    }
}

static void Apply(void)
{
    u8 *exe = (u8 *)GetModuleHandleW(0);
    u8 *nt = exe + *(u32 *)(exe + 0x3c);
    u32 ts = *(u32 *)(nt + 8);
    u32 soi = *(u32 *)(nt + 24 + 56);

    wchar_t exePath[520];
    exePath[0] = 0;
    GetModuleFileNameW(0, exePath, 520);

    Log(L"Sam2017 mods - Auto patrol for characters\n");
    Log(L"program: "); Log(exePath);
    LogHex(L"\nTimeDateStamp ", ts); LogHex(L", SizeOfImage ", soi);
    LogHex(L", base ", (u64)exe); Log(L"\n");

    /* only the editor and the game */
    if (sig_program() == SIG_PROGRAM_OTHER) {
        Log(L"nothing to do: not Sam2017_SeriousEditor.exe or Sam2017_Unrestricted.exe\n");
        return;
    }
    /* another copy of this plugin did it already in this process */
    wchar_t var[64], tmp[4];
    var[0] = 0;
    wcat(var, 64, L"SAM2017_AP_APPLIED_");
    wcatdec(var, 64, GetCurrentProcessId());
    if (GetEnvironmentVariableW(var, tmp, 4)) {
        Log(L"already applied by another copy of this plugin, skipped\n");
        return;
    }

    /* --- its places ------------------------------------------------------- */
    static Target T;
    u64 v[SYM_COUNT];
    if (!sig_image_init(exe) || !sig_scan(g_sigPatterns, SIG_NUM_PATTERNS, g_sigSymbols, SYM_COUNT)) {
        FailMsg(L"its code could not be read", (u64)exe);
        return;
    }
    for (u32 i = 0; i < SYM_COUNT; i++) {
        unsigned long long x = 0;
        unsigned int n = 0;
        if (!sig_value(g_sigPatterns, &g_sigSymbols[i], &x, &n)) {
            Incompatible(n ? L"a place it uses was found more than once" : L"a place it uses was not found",
                         g_sigSymbols[i].name);
            return;
        }
        v[i] = (u64)x;
    }
    T.RegisterMetaData = v[SYM_RegisterMetaData];
    T.HandleToPtr = v[SYM_HandleToPtr];
    T.PtrToHandle = v[SYM_PtrToHandle];
    T.IsDerivedFrom = v[SYM_IsDerivedFrom];
    T.baseInit = v[SYM_BaseInit];
    T.propsCtorTail = v[SYM_PropsCtorTail];
    T.initCall = v[SYM_InitCall];
    T.tacticCall = v[SYM_TacticCall];

    /* the type descriptions: CPuppetProperties, its stream and the static initializer that registers it */
    if (!meta_init((const unsigned char *)T.RegisterMetaData)) {
        Incompatible(L"its type descriptions were not found", 0);
        return;
    }
    const MetaQ *cls = meta_class("CPuppetProperties"), *st, *en;
    const unsigned char *site;
    if (!cls || !meta_stream_of(cls, &st, &en, &site)) { Incompatible(L"a type description it uses was not found", "CPuppetProperties"); return; }
    T.stream = (u64)st;
    T.staticInit = (u64)site - 11;
    T.streamQwords = (u32)(en - st) + 1;
    T.idxFormat = (u32)(cls - st) + 4;
    T.idxNMembers = (u32)(cls - st) + 12;
    T.idxInsert = (u32)(meta_class_tail(cls) - st);
    const MetaQ *boolRec = meta_member(cls, "ep_bIsMultiSpawnerTemplate");
    T.idxBoolRec = boolRec ? (u32)(boolRec - st) : 0;
    static const char *const kMarkers[7] = { "CPuppetProperties", "CPathMarkerEntity", "CSS1EnemyMarkerEntity", "CCoverMarkerEntity",
                                             "CSS1PyramidSpaceShipMarkerEntity", "CSS1SummonerMarkerEntity", "CSS1UghZanMarkerEntity" };
    u64 *const dts[7] = { &T.dtPuppetProps, &T.dtMarker, &T.dtEnemyMarker, &T.dtCoverMarker, &T.dtBoss1, &T.dtBoss2, &T.dtBoss3 };
    for (u32 i = 0; i < 7; i++) {
        const MetaQ *c = meta_class(kMarkers[i]);
        *dts[i] = c ? meta_class_global(c) : 0;
        if (!*dts[i] || !sig_in_image((const void *)*dts[i])) { Incompatible(L"a type description it uses was not found", kMarkers[i]); return; }
    }
    LogHex(L"  stream ", T.stream); Log(L" ("); wcatdec(g_log, 8192, T.streamQwords); Log(L" qwords, format at ");
    wcatdec(g_log, 8192, T.idxFormat); Log(L", BOOL record at "); wcatdec(g_log, 8192, T.idxBoolRec);
    Log(L", insert at "); wcatdec(g_log, 8192, T.idxInsert); LogHex(L"), static initializer ", T.staticInit); Log(L"\n");

    /* --- checks: nothing is changed unless all of them hold --------------- */
    /* the static initializer: lea rcx,[stream] ; call RegisterMetaData, as a function of its own */
    const u8 *si = (const u8 *)T.staticInit;
    if (si[0] != 0x48 || si[1] != 0x83 || si[2] != 0xec || si[3] != 0x28 || si[4] != 0x48 || si[5] != 0x8d || si[6] != 0x0d ||
        si[11] != 0xe8 || si[16] != 0x48 || si[17] != 0x83 || si[18] != 0xc4 || si[19] != 0x28 || si[20] != 0xc3 ||
        CallTarget(T.staticInit + 11) != T.RegisterMetaData) {
        FailMsg(L"the program code it changes (the registration of the character types) is different from what it "
                L"expects. Another mod may have changed it", T.staticInit);
        return;
    }
    if (*(u64 *)T.dtPuppetProps != 0) {
        static wchar_t m[1024];
        m[0] = 0;
        wcat(m, 1024, g_plugName);
        wcat(m, 1024, L" was loaded after the program had started, too late for its changes. "
                      L"Install the msimg32.dll loader that comes with the Sam2017 mods (copy msimg32.dll "
                      L"next to the exe, with this plugin in the plugins folder), or use an ASI loader that "
                      L"loads plugins before the program starts.\n\nThe program continues without this mod.");
        Log(L"NOT APPLIED: loaded too late (character types already registered)\n");
        Message(m);
        return;
    }
    /* the CPuppetProperties type: format, members, the BOOL record it copies, the free 4 bytes at MEMBER_OFFSET */
    const u64 *src = (const u64 *)T.stream;
    const MetaQ *lastMem = 0;
    {
        u32 n = meta_class_members(cls);
        const MetaQ *m = meta_member_first(cls);
        for (u32 i = 0; i < n; i++, m = meta_member_next(m)) {
            u32 o = meta_member_offset(m);
            if (meta_member_id(m) == NEW_MEMBER_ID || meta_name_is(m[4], "ep_bAutoPatrol") ||
                (o >= MEMBER_OFFSET - 7 && o < MEMBER_OFFSET + 4 && !meta_name_is(m[4], "ep_fActiveRangeOverride"))) {
                Incompatible(L"the character properties are laid out differently", "a member at its place");
                return;
            }
            lastMem = m;
        }
    }
    if (T.streamQwords > STREAM_QWORDS_MAX || !boolRec || !lastMem ||
        src[T.idxFormat] != OLD_FORMAT || src[T.idxNMembers] != OLD_NMEMBERS || meta_class_size(cls) != MEMBER_OFFSET + 4 ||
        src[T.idxBoolRec] != 1 || !meta_name_is(src[T.idxBoolRec + 1], "BOOL") || src[T.idxBoolRec + 2] != 20 ||
        src[T.idxBoolRec + 7] != 0xa8 || !meta_name_is(src[T.idxBoolRec + 6], "") ||
        !meta_name_is(lastMem[4], "ep_fActiveRangeOverride") || meta_member_offset(lastMem) != 0x180 ||
        src[T.streamQwords - 1] != ~0ULL) {
        Incompatible(L"the character properties are described differently", "CPuppetProperties");
        return;
    }
    g_overlap = 0;
    if (meta_derived("CPuppetProperties", CheckDerived, 0, 400) < 0 || g_overlap) {
        Incompatible(L"a kind of character has other data where it keeps its setting", "a class derived from CPuppetProperties");
        return;
    }
    for (u32 i = 0; i < sizeof(kMembers) / sizeof(kMembers[0]); i++) {
        const MetaQ *c = meta_class(kMembers[i].cls), *m = c ? meta_member(c, kMembers[i].mem) : 0;
        if (!m || meta_member_offset(m) != kMembers[i].off) { Incompatible(L"a member it reads is elsewhere", kMembers[i].mem); return; }
    }

    const wchar_t *changed = L"the program code it changes was already changed by something else";
    if (memcmp((void *)T.propsCtorTail, kCtorTail, 27)) { FailMsg(changed, T.propsCtorTail); return; }
    {
        const u8 *c = (const u8 *)T.initCall;
        if (memcmp(c - 3, kInitBefore, 3) || c[0] != 0xE8 || CallTarget(T.initCall) != T.baseInit ||
            memcmp(c + 5, kInitAfter, 5)) {
            FailMsg(changed, T.initCall);
            return;
        }
    }
    {
        const u8 *c = (const u8 *)T.tacticCall;
        if (memcmp(c - 17, kTacBefore, 10) || CallTarget(T.tacticCall - 8) != T.HandleToPtr ||
            memcmp(c - 3, kTacMid, 3) || c[0] != 0xE8 || CallTarget(T.tacticCall) != T.HandleToPtr ||
            memcmp(c + 5, kTacAfter, 7)) {
            FailMsg(changed, T.tacticCall);
            return;
        }
    }
    /* the functions it calls or changes: the same code as in the builds it was made from */
    for (u32 i = 0; i < sizeof(g_sigChecks) / sizeof(g_sigChecks[0]); i++) {
        unsigned long long h = 0;
        if (!sig_check(&g_sigChecks[i], (const unsigned char *)v[g_sigChecks[i].sym], &h)) {
            Incompatible(L"the program code it relies on is different", g_sigChecks[i].what);
            LogHex(L"  function at ", v[g_sigChecks[i].sym] + (i64)g_sigChecks[i].alt[0].off); LogHex(L", hash ", h); Log(L"\n");
            return;
        }
    }

    /* --- runtime state --------------------------------------------------- */
    g_T = &T;
    g_HandleToPtr = (HandleToPtr_t)T.HandleToPtr;
    g_PtrToHandle = (PtrToHandle_t)T.PtrToHandle;
    g_IsDerivedFrom = (IsDerivedFrom_t)T.IsDerivedFrom;
    g_baseInit = (BaseInit_t)T.baseInit;

    /* --- three jump stubs near the program ------------------------------- */
    u8 *cave = AllocNear((u64)exe, soi);
    if (!cave) { FailMsg(L"could not reserve memory near the program code", 0); return; }
    u8 *c = cave;
    u64 stubInit = (u64)c;                 /* mov rax, AP_InitHook ; jmp rax */
    { u64 fn = (u64)&AP_InitHook; *c++ = 0x48; *c++ = 0xB8; memcpy(c, &fn, 8); c += 8; *c++ = 0xFF; *c++ = 0xE0; }
    c = (u8 *)(((u64)c + 15) & ~15ULL);
    u64 stubTactic = (u64)c;               /* mov rdx, rdi ; mov rax, AP_TacticMarkerHook ; jmp rax */
    { u64 fn = (u64)&AP_TacticMarkerHook; *c++ = 0x48; *c++ = 0x89; *c++ = 0xFA;
      *c++ = 0x48; *c++ = 0xB8; memcpy(c, &fn, 8); c += 8; *c++ = 0xFF; *c++ = 0xE0; }
    c = (u8 *)(((u64)c + 15) & ~15ULL);
    u64 stubReg = (u64)c;                  /* mov rcx, the changed stream ; mov rax, RegisterMetaData ; jmp rax */
    { u64 a = (u64)g_stream; *c++ = 0x48; *c++ = 0xB9; memcpy(c, &a, 8); c += 8;
      *c++ = 0x48; *c++ = 0xB8; memcpy(c, &T.RegisterMetaData, 8); c += 8; *c++ = 0xFF; *c++ = 0xE0; }
    {
        u32 old;
        VirtualProtect(cave, 0x1000, PAGE_EXECUTE_READ, &old);
        FlushInstructionCache(GetCurrentProcess(), cave, 0x1000);
    }
    u8 callInit[5], callTactic[5], callReg[5];
    i32 rel;
    if (!Rel32(T.initCall + 5, stubInit, &rel)) goto far;
    callInit[0] = 0xE8; memcpy(callInit + 1, &rel, 4);
    if (!Rel32(T.tacticCall + 5, stubTactic, &rel)) goto far;
    callTactic[0] = 0xE8; memcpy(callTactic + 1, &rel, 4);
    if (!Rel32(T.staticInit + 16, stubReg, &rel)) goto far;
    callReg[0] = 0xE8; memcpy(callReg + 1, &rel, 4);

    /* --- apply: code first, the meta data last ---------------------------- */
    if (!Patch(T.propsCtorTail, kNewCtorTail, 27) ||
        !Patch(T.initCall, callInit, 5) ||
        !Patch(T.tacticCall, callTactic, 5)) {
        FailMsg(L"VirtualProtect on the program failed", 0);
        return;
    }

    u32 nq = BuildStream(src);
    /* the registration: lea rcx,[stream] stays, the call goes to the stub that registers the changed copy */
    if (!Patch(T.staticInit + 11, callReg, 5)) {
        FailMsg(L"VirtualProtect on the program failed", T.staticInit + 11);
        return;
    }
    SetEnvironmentVariableW(var, L"1");

    Log(L"applied: ");
    Log(exePath);
    LogHex(L"\n  meta data stream ", (u64)g_stream);
    Log(L" ("); wcatdec(g_log, 8192, nq); Log(L" qwords)");
    LogHex(L"\n  its registration ", T.staticInit + 11); LogHex(L" -> ", stubReg);
    LogHex(L"\n  constructor end ", T.propsCtorTail);
    LogHex(L"\n  character init ", T.initCall); LogHex(L" -> ", stubInit);
    LogHex(L"\n  tactic start ", T.tacticCall); LogHex(L" -> ", stubTactic);
    Log(L"\n");
    return;

far:
    FailMsg(L"internal error: code out of range", (u64)cave);
}

int __stdcall DllMain(void *inst, u32 reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        GetModuleFileNameW(inst, g_plugPath, 520);
        const wchar_t *nm = g_plugPath;
        for (const wchar_t *p = g_plugPath; *p; p++)
            if (*p == L'\\' || *p == L'/') nm = p + 1;
        g_plugName[0] = 0;
        wcat(g_plugName, 128, nm);
        Apply();
        LogFlush();
    }
    return 1;
}
