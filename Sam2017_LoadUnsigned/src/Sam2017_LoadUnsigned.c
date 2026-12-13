/*
 * Sam2017_LoadUnsigned.asi  -  version 2.2
 * ---------------------------------------------------------------------------
 * Serious Sam Fusion 2017 editor/game mod. Three changes, all located at launch
 * by byte signature (build-agnostic) and all in memory - the .exe files on disk
 * are never modified:
 *
 *   - stream credential check (editor + game): the test that turns "no
 *     sufficient signature found" into the "insufficient credentials" error is
 *     replaced by an unconditional jump to the normal success continuation (its
 *     target is recomputed from the original branch). The signature check still
 *     runs; only the final reject is turned into the load-anyway path.
 *   - signature-context gate (editor + game): a second gate that raises the same
 *     error has its conditional "proceed" branch made unconditional.
 *   - licensed-resource gate (editor only): the "Cannot unshare licensed
 *     resource." branch is forced so that path is skipped (unshare).
 *
 * Editor vs game is told apart by the exe file name (stable across releases),
 * not by checksum, so a new game release normally needs no update. If any
 * in-scope site cannot be located (zero matches, or - to stay safe - more than
 * one) or written, NOTHING is changed: one message box says it is not
 * compatible and names the site(s), and the program runs unchanged.
 *
 * (2.2 removed the asi_ns_bNoSignatures console variable and the two vtable-call
 * / branch changes it controlled - they caused compatibility problems - so this
 * build touches none of those bytes and installs no engine hooks.)
 * ---------------------------------------------------------------------------
 */

#include "sig_common.h"

#define IMPORT __declspec(dllimport)
IMPORT void *__stdcall GetModuleHandleW(const wchar_t *name);
IMPORT u32   __stdcall GetModuleFileNameW(void *mod, wchar_t *buf, u32 n);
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

#define PAGE_EXECUTE_READWRITE  0x40
#define GENERIC_WRITE           0x40000000
#define FILE_SHARE_READ         1
#define CREATE_ALWAYS           2
#define FILE_ATTRIBUTE_NORMAL   0x80
#define INVALID_HANDLE          ((void *)(i64)-1)
#define DLL_PROCESS_ATTACH      1

void *memcpy(void *d, const void *s, u64 n)
{
    u8 *p = (u8 *)d; const u8 *q = (const u8 *)s;
    while (n--) *p++ = *q++;
    return d;
}

#include "patches.inc"
#define NPATCH (u32)(sizeof(g_patches) / sizeof(g_patches[0]))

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
    wchar_t b[20]; int i = 0; b[i++] = L'0'; b[i++] = L'x'; int started = 0;
    for (int sh = 60; sh >= 0; sh -= 4) {
        u32 nib = (u32)(v >> sh) & 15;
        if (nib || started || sh == 0) { b[i++] = (wchar_t)(nib < 10 ? L'0' + nib : L'A' + nib - 10); started = 1; }
    }
    b[i] = 0; wcat(d, cap, b);
}
static void wcatdec(wchar_t *d, u32 cap, u64 v)
{
    wchar_t b[24]; int i = 23; b[i] = 0;
    do { b[--i] = (wchar_t)(L'0' + v % 10); v /= 10; } while (v);
    wcat(d, cap, b + i);
}
static wchar_t lc(wchar_t x) { return (x >= L'A' && x <= L'Z') ? (wchar_t)(x + 32) : x; }
static int wcontains(const wchar_t *hay, const wchar_t *needle)
{
    for (; *hay; hay++) {
        const wchar_t *h = hay, *n = needle;
        while (*n && lc(*h) == lc(*n)) { h++; n++; }
        if (!*n) return 1;
    }
    return 0;
}

static wchar_t g_plugPath[520];
static wchar_t g_plugName[128];
static wchar_t g_log[8192];

static void Log(const wchar_t *s) { wcat(g_log, 8192, s); }
static void LogHex(const wchar_t *s, u64 v) { Log(s); wcathex(g_log, 8192, v); }

static void LogFlush(void)
{
    wchar_t path[540]; path[0] = 0; wcat(path, 540, g_plugPath);
    u32 n = wlen(path);
    while (n && path[n - 1] != L'.' && path[n - 1] != L'\\' && path[n - 1] != L'/') n--;
    if (n && path[n - 1] == L'.') path[n - 1] = 0;
    wcat(path, 540, L".log");
    void *h = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE) return;
    static char buf[8192]; u32 len = 0;
    for (u32 i = 0; g_log[i] && len < sizeof(buf); i++) {
        wchar_t c = g_log[i];
        if (c == L'\n') { if (len + 2 > sizeof(buf)) break; buf[len++] = '\r'; buf[len++] = '\n'; }
        else buf[len++] = (char)(c < 128 ? c : '?');
    }
    u32 wr; WriteFile(h, buf, len, &wr, 0); CloseHandle(h);
    OutputDebugStringW(g_log);
}

static void Message(const wchar_t *text)
{
    void *u = LoadLibraryW(L"user32.dll"); if (!u) return;
    typedef int (__stdcall *MB_t)(void *, const wchar_t *, const wchar_t *, u32);
    MB_t mb = (MB_t)GetProcAddress(u, "MessageBoxW");
    if (mb) mb(0, text, L"Sam2017 mods - Load unsigned assets", 0x30 /* MB_ICONWARNING */);
}

/* VirtualProtect + write + restore + flush. 0 if the page can't be made writable. */
static int PatchBytes(u8 *addr, const void *bytes, u32 n)
{
    u32 old;
    if (!VirtualProtect(addr, n, PAGE_EXECUTE_READWRITE, &old)) {
        LogHex(L"VirtualProtect failed at ", (u64)addr); LogHex(L", error ", GetLastError()); Log(L"\n");
        return 0;
    }
    memcpy(addr, bytes, n);
    VirtualProtect(addr, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), addr, n);
    return 1;
}

/* ------------------------------------------------------------------------- */
/* Signature scanning over the module's .text section.                       */

static void TextRange(u8 *base, u8 **start, u8 **end)
{
    u8 *nt = base + *(u32 *)(base + 0x3c);
    u16 nsec  = *(u16 *)(nt + 6);
    u16 optsz = *(u16 *)(nt + 20);
    u8 *sec = nt + 24 + optsz;
    for (u16 i = 0; i < nsec; i++, sec += 40) {
        if (sec[0] == '.' && sec[1] == 't' && sec[2] == 'e' && sec[3] == 'x' && sec[4] == 't') {
            u32 vsize = *(u32 *)(sec + 8);
            u32 va    = *(u32 *)(sec + 12);
            *start = base + va; *end = base + va + vsize; return;
        }
    }
    *start = base; *end = base + *(u32 *)(nt + 24 + 56);
}

static int SigMatch(const u8 *p, const u16 *sig, u32 n)
{
    for (u32 i = 0; i < n; i++)
        if (sig[i] < 0x100 && p[i] != (u8)sig[i]) return 0;
    return 1;
}

/* Single match of sig in [start,end), else 0. *count capped at 2. */
static u8 *ScanUnique(u8 *start, u8 *end, const u16 *sig, u32 n, u32 *count)
{
    u32 f0 = 0; while (f0 < n && sig[f0] >= 0x100) f0++;
    u8 fb = (u8)sig[f0];
    u8 *found = 0; u32 c = 0;
    for (u8 *p = start; p + n <= end; p++) {
        if (p[f0] != fb) continue;
        if (SigMatch(p, sig, n)) { if (++c == 1) found = p; else { *count = 2; return 0; } }
    }
    *count = c;
    return c == 1 ? found : 0;
}

/* Build the replacement bytes for one patch into buf; returns their length. */
static u32 MakePatch(const Patch *P, u8 *at, u8 *buf)
{
    if (P->kind == PK_MAIN_JMP32) {
        i32 rel2 = *(i32 *)(at + 5) + 4;      /* jne rel32 -> jmp rel32 (same target) */
        buf[0] = 0xE9;
        buf[1] = (u8)rel2; buf[2] = (u8)(rel2 >> 8); buf[3] = (u8)(rel2 >> 16); buf[4] = (u8)(rel2 >> 24);
        buf[5] = buf[6] = buf[7] = buf[8] = 0x90;
        return 9;
    }
    buf[0] = 0xEB; buf[1] = at[1];            /* PK_FLIP_JMP: opcode -> jmp, keep rel8 */
    return 2;
}

/* ------------------------------------------------------------------------- */
static void Apply(void)
{
    u8 *base = (u8 *)GetModuleHandleW(0);

    wchar_t exePath[520]; exePath[0] = 0; GetModuleFileNameW(0, exePath, 520);
    const wchar_t *exeName = exePath;
    for (const wchar_t *p = exePath; *p; p++) if (*p == L'\\' || *p == L'/') exeName = p + 1;

    u8 scope = 0;
    if      (wcontains(exeName, L"SeriousEditor")) scope = SCOPE_EDITOR;
    else if (wcontains(exeName, L"Unrestricted"))  scope = SCOPE_GAME;

    Log(L"Sam2017 mods - load assets missing the editor signature (2.2)\n");
    Log(L"program: "); Log(exePath);
    LogHex(L"\nbase ", (u64)base); Log(scope == SCOPE_EDITOR ? L"  (editor)\n"
                                       : scope == SCOPE_GAME ? L"  (game)\n" : L"\n");
    if (!scope) { Log(L"nothing to do: not a program this plugin knows\n"); return; }

    u8 *ts, *te; TextRange(base, &ts, &te);
    LogHex(L".text ", (u64)ts); LogHex(L" .. ", (u64)te); Log(L"\n");

    /* PASS 1: locate and verify every in-scope site - no writes yet. */
    u8 *site[NPATCH]; const Patch *pick[NPATCH]; u32 npick = 0;
    static wchar_t missing[640]; missing[0] = 0; int nmiss = 0;

    for (u32 i = 0; i < NPATCH; i++) {
        const Patch *P = &g_patches[i];
        if (!(P->scope & scope)) continue;
        u32 cnt; u8 *m = ScanUnique(ts, te, P->sig, P->sigLen, &cnt);
        if (!m) {
            if (nmiss++) wcat(missing, 640, L", ");
            wcat(missing, 640, P->name);
            wcat(missing, 640, cnt > 1 ? L" (several matches)" : L" (not found)");
            Log(L"  MISS "); Log(P->name); Log(cnt > 1 ? L" - several matches\n" : L" - not found\n");
            continue;
        }
        site[npick] = m + P->patchOff; pick[npick] = P; npick++;
        LogHex(L"  found ", (u64)(m + P->patchOff)); Log(L"  "); Log(P->name); Log(L"\n");
    }

    if (nmiss) {
        static wchar_t msg[1024]; msg[0] = 0;
        wcat(msg, 1024, g_plugName);
        wcat(msg, 1024, L" is not compatible with this build.\n\nIt could not safely locate: ");
        wcat(msg, 1024, missing);
        wcat(msg, 1024, L".\n\nNothing was changed. If the game was updated the signatures may need "
                        L"refreshing; if another mod changed this code, disable it.\n\n"
                        L"The program continues unchanged.");
        Log(L"NOT APPLIED: incompatible build\n");
        Message(msg);
        return;
    }

    /* PASS 2: apply them all. */
    for (u32 i = 0; i < npick; i++) {
        u8 buf[16]; u32 n = MakePatch(pick[i], site[i], buf);
        if (!PatchBytes(site[i], buf, n)) {
            static wchar_t msg[512]; msg[0] = 0;
            wcat(msg, 512, g_plugName);
            wcat(msg, 512, L" could not write to the program (VirtualProtect failed) while applying ");
            wcat(msg, 512, pick[i]->name);
            wcat(msg, 512, L".\n\nThe program continues unchanged.");
            Log(L"NOT APPLIED: VirtualProtect failed\n");
            Message(msg);
            return;
        }
        LogHex(L"  applied ", (u64)site[i]); Log(L"  "); Log(pick[i]->name); Log(L"\n");
    }

    Log(L"applied: "); Log(exeName);
    Log(L"\nAssets missing the editor signature now load. A present signature is still verified.\n");
}

int __stdcall DllMain(void *inst, u32 reason, void *reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        GetModuleFileNameW(inst, g_plugPath, 520);
        const wchar_t *nm = g_plugPath;
        for (const wchar_t *p = g_plugPath; *p; p++) if (*p == L'\\' || *p == L'/') nm = p + 1;
        g_plugName[0] = 0; wcat(g_plugName, 128, nm);

        /* run once per process (two copies of the plugin must not both patch) */
        wchar_t var[64], tmp[4]; var[0] = 0;
        wcat(var, 64, L"SAM2017_LOADUNSIGNED_DONE_"); wcatdec(var, 64, GetCurrentProcessId());
        if (GetEnvironmentVariableW(var, tmp, 4)) return 1;
        SetEnvironmentVariableW(var, L"1");

        Apply();
        LogFlush();
    }
    return 1;
}
