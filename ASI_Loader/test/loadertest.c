/* loadertest: loads out/msimg32.dll (or winmm.dll) the way Windows does into a made-up program and checks which program
   names make it hook the entry point and load plugins. Linux x86-64, gcc. Usage: loadertest <loader.dll> */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <strings.h>
#include <sys/mman.h>
#define MSABI __attribute__((ms_abi))
typedef uint16_t WCHAR; typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int64_t s64;

static int g_fail;
#define CHECK(c, ...) do { printf((c) ? "  ok   " : "  FAIL "); if (!(c)) g_fail++; printf(__VA_ARGS__); printf("\n"); } while (0)

/* the made-up program: a PE32+ header and an entry point that returns 0 */
static u8 *g_prog;
#define PROG_ENTRY 0x1000
static void make_program(void)
{
    g_prog = mmap(0, 0x2000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    g_prog[0] = 'M'; g_prog[1] = 'Z';
    *(u32 *)(g_prog + 0x3c) = 0x80;
    *(u32 *)(g_prog + 0x80) = 0x4550;
    *(u16 *)(g_prog + 0x80 + 24) = 0x20b;
    *(u32 *)(g_prog + 0x80 + 24 + 16) = PROG_ENTRY;
    static const u8 ret0[] = { 0x31, 0xc0, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc };
    memcpy(g_prog + PROG_ENTRY, ret0, sizeof ret0);
}

/* kernel32 stand-ins */
static WCHAR g_path[300];
static int g_finds, g_logWrites, g_creates;
static char g_envWindow[8];
MSABI static void *k_GetModuleHandleW(const WCHAR *n) { return n ? (void *)0x7777 : g_prog; }
MSABI static u32 k_GetModuleFileNameW(void *m, WCHAR *out, u32 cap)
{ (void)m; u32 i = 0; for (; g_path[i] && i + 1 < cap; i++) out[i] = g_path[i]; out[i] = 0; return i; }
MSABI static void *k_LoadLibraryW(const WCHAR *n) { (void)n; return 0; }
MSABI static void *k_GetProcAddress(void *m, const char *n) { (void)m; (void)n; return 0; }
MSABI static int k_DisableThreadLibraryCalls(void *m) { (void)m; return 1; }
MSABI static int k_VirtualProtect(void *a, size_t n, u32 p, u32 *old) { (void)a; (void)n; (void)p; *old = 0x20; return 1; }
MSABI static int k_FlushInstructionCache(void *p, void *a, size_t n) { (void)p; (void)a; (void)n; return 1; }
MSABI static void *k_GetCurrentProcess(void) { return (void *)-1; }
MSABI static void *k_CreateFileW(const WCHAR *n, u32 a, u32 s, void *sa, u32 d, u32 f, void *t)
{ (void)n; (void)a; (void)s; (void)sa; (void)d; (void)f; (void)t; g_creates++; return (void *)0x55; }
MSABI static int k_WriteFile(void *h, const void *b, u32 n, u32 *w, void *o) { (void)h; (void)o; printf("    log> %.*s", (int)n, (const char *)b); g_logWrites++; *w = n; return 1; }
MSABI static int k_CloseHandle(void *h) { (void)h; return 1; }
MSABI static void *k_FindFirstFileW(const WCHAR *p, void *fd) { (void)p; (void)fd; g_finds++; return (void *)-1; }
MSABI static int k_FindNextFileW(void *h, void *fd) { (void)h; (void)fd; return 0; }
MSABI static int k_FindClose(void *h) { (void)h; return 1; }
MSABI static u32 k_GetEnvironmentVariableW(const WCHAR *n, WCHAR *b, u32 c) { (void)n; (void)b; (void)c; return 0; }
MSABI static int k_SetEnvironmentVariableW(const WCHAR *n, const WCHAR *v) { (void)n; g_envWindow[0] = v ? '1' : 0; return 1; }
MSABI static void k_OutputDebugStringW(const WCHAR *s) { (void)s; }
MSABI static u32 k_GetLastError(void) { return 0; }
MSABI static void k_GetLocalTime(u16 *st) { memset(st, 0, 16); st[0] = 2026; st[1] = 12; st[3] = 10; }
MSABI static void *k_trap(void) { printf("  unexpected kernel32 call\n"); exit(3); }

static void *import(const char *fn)
{
    static const struct { const char *n; void *f; } k[] = {
        { "GetModuleHandleW", k_GetModuleHandleW }, { "GetModuleFileNameW", k_GetModuleFileNameW },
        { "LoadLibraryW", k_LoadLibraryW }, { "GetProcAddress", k_GetProcAddress },
        { "DisableThreadLibraryCalls", k_DisableThreadLibraryCalls }, { "VirtualProtect", k_VirtualProtect },
        { "FlushInstructionCache", k_FlushInstructionCache }, { "GetCurrentProcess", k_GetCurrentProcess },
        { "CreateFileW", k_CreateFileW }, { "WriteFile", k_WriteFile }, { "CloseHandle", k_CloseHandle },
        { "FindFirstFileW", k_FindFirstFileW }, { "FindNextFileW", k_FindNextFileW }, { "FindClose", k_FindClose },
        { "GetEnvironmentVariableW", k_GetEnvironmentVariableW }, { "SetEnvironmentVariableW", k_SetEnvironmentVariableW },
        { "OutputDebugStringW", k_OutputDebugStringW }, { "GetLastError", k_GetLastError }, { "GetLocalTime", k_GetLocalTime },
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (!strcmp(fn, k[i].n)) return k[i].f;
    return (void *)k_trap;
}

typedef int (MSABI *DllMainFn)(void *, u32, void *);
/* maps the DLL (sections, relocations, imports) and returns its DllMain */
static DllMainFn load_dll(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8 *file = malloc(n);
    if (fread(file, 1, n, f) != (size_t)n) exit(2);
    fclose(f);
    u32 nt = *(u32 *)(file + 0x3c);
    u16 nsec = *(u16 *)(file + nt + 6), opt = *(u16 *)(file + nt + 20);
    u32 size = *(u32 *)(file + nt + 24 + 56), hdrs = *(u32 *)(file + nt + 24 + 60);
    u64 pref = *(u64 *)(file + nt + 24 + 24);
    u8 *base = mmap(0, size, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    memcpy(base, file, hdrs);
    u8 *sh = file + nt + 24 + opt;
    for (int i = 0; i < nsec; i++, sh += 40) {
        u32 vs = *(u32 *)(sh + 8), va = *(u32 *)(sh + 12), rs = *(u32 *)(sh + 16), rp = *(u32 *)(sh + 20);
        memcpy(base + va, file + rp, rs < vs ? rs : vs);
    }
    u8 *dd = file + nt + 24 + 112;
    u32 rel = *(u32 *)(dd + 5 * 8), relsz = *(u32 *)(dd + 5 * 8 + 4);
    for (u32 o = 0; o < relsz;) {
        u32 page = *(u32 *)(base + rel + o), bs = *(u32 *)(base + rel + o + 4);
        for (u32 j = 8; j < bs; j += 2) {
            u16 e = *(u16 *)(base + rel + o + j);
            if ((e >> 12) == 10) *(u64 *)(base + page + (e & 0xfff)) += (u64)base - pref;
        }
        o += bs;
    }
    u32 imp = *(u32 *)(dd + 1 * 8);
    for (u8 *d = base + imp; *(u32 *)(d + 12); d += 20) {
        u64 *thunk = (u64 *)(base + *(u32 *)(d + 16));
        for (; *thunk; thunk++) *thunk = (u64)import((const char *)(base + (u32)*thunk + 2));
    }
    return (DllMainFn)(base + *(u32 *)(file + nt + 24 + 16));
}

static void ascii_to_w(WCHAR *w, const char *s) { while ((*w++ = (u8)*s++)); }

/* one run: a fresh copy of the DLL, the program file named so */
static void run(const char *dll, const char *exe, int startup, int expectPlugins)
{
    char full[300];
    snprintf(full, sizeof full, "C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\%s", exe);
    ascii_to_w(g_path, full);
    make_program();
    g_finds = g_logWrites = g_creates = 0;
    DllMainFn dm = load_dll(dll);
    printf("%s, %s:\n", exe, startup ? "loaded with the program" : "loaded later");
    dm((void *)0x180000000ULL, 1, startup ? (void *)1 : 0);
    int hooked = memcmp(g_prog + PROG_ENTRY, "\x48\xb8", 2) == 0;
    if (startup) {
        CHECK(hooked == expectPlugins, "entry point %s", hooked ? "hooked" : "untouched");
        if (hooked) {
            int r = ((int (MSABI *)(void *))(g_prog + PROG_ENTRY))((void *)0x1234);
            CHECK(r == 0 && g_prog[PROG_ENTRY] == 0x31, "the program starts: entry point restored, runs (returned %d)", r);
        }
    }
    CHECK((g_finds == 3) == expectPlugins && (expectPlugins || g_finds == 0), "plugin folders searched: %d (of 3)", g_finds);
    CHECK((g_logWrites > 0) == expectPlugins, "log lines written: %d", g_logWrites);
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    setvbuf(stdout, 0, _IONBF, 0);
    static const char *const yes[] = { "Sam2017_SeriousEditor.exe", "Sam2017_Unrestricted.exe", "SAM2017_UNRESTRICTED.EXE",
                                       "sam2017_serioseditor.exe" };
    static const char *const no[] = { "Sam2017.exe", "Sam2017_SeriousEditor_Internal.exe", "Sam2017_Unrestricted.exe.bak",
                                      "Sam2017_DedicatedServer.exe", "Sam2017_SeriousEditor.ex", "xSam2017_Unrestricted.exe" };
    for (int s = 1; s >= 0; s--) {
        for (size_t i = 0; i < 2; i++) run(argv[1], yes[i], s, 1);
        run(argv[1], yes[2], s, 1);
        for (size_t i = 0; i < sizeof no / sizeof no[0]; i++) run(argv[1], no[i], s, 0);
    }
    run(argv[1], yes[3], 1, 0);   /* misspelled: not the editor */
    printf("%s\n", g_fail ? "FAILED" : "all checks passed");
    return g_fail != 0;
}
