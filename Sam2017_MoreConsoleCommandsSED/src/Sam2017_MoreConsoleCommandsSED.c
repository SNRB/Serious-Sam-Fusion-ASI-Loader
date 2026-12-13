/*
 * Sam2017_MoreConsoleCommandsSED.asi
 * -----------------------------------
 * ASI plugin for Serious Sam Fusion 2017: Serious Editor (Sam2017_SeriousEditor.exe) and the game
 * (Sam2017_Unrestricted.exe). Addresses in this comment are those of the editor of 19 November 2026.
 *
 * It does not know builds: what it uses is found in the running program when it starts (Resolve): by
 * patterns of the code (the places it changes with the bytes it changes left out), through the program's
 * type descriptions, or from places found before - places.h, made by tools/gen_sigs.py from the editor and
 * the game of 7 June 2019, 19 November 2026 and 27 November 2026 (tools/gen_expect.py holds their analysis).
 * Each place must be found exactly once (a console variable that is not found is only not declared), and
 * every function it calls, changes or relies on must be the same code as in one of those builds (the hash of
 * the whole function with the addresses that differ between builds left out), or nothing is changed and a
 * message box says the program is not compatible.
 *
 * It adds no text of its own to the program: the only names it supplies are those of the console
 * variables, of daDumpAtlases and of sdbDebugBreak. Everything else its declarations and its command use - the type
 * names, "min"/"max" and their values, the empty description, the command name, the names of the
 * testing functions - is a string of the program itself (where the program has one: the plugin's copy otherwise), and the descriptions shown by the console
 * are the program's own (Help/Cvars/ *.xml), or none. It writes nothing to the console.
 *
 *  1. Console variables whose code exists in the program but which it does not declare to its console:
 *     the 97 of CVARS in tools/gen_expect.py (the list is in README), each where that program and build has
 *     code that uses it (the game has no res_bSaveInTextFormat or prj_bAllowLevelChangeInEditor, the
 *     lobby test variables are not in the 2019 builds, prf_bShowProfiler is declared by the 2026 builds
 *     themselves). Those with the "saved" flag (0x4) are written to the .ini by the program.
 *  2. The console function daDumpAtlases(): every dynamic texture atlas is dumped to Temp/ - the list
 *     of its textures (.txt) and its content (.tga) - with the program's own DumpAtlas(atlas, 3)
 *     (0x140684B10), under the program's atlas lock, like the program does it itself.
 *  3. Editor: res_bSaveInTextFormat also changes the world saving. While it is not 0, a world (.wld)
 *     is saved by the general saver, as if 0x140BDCEAA were "jmp" (EB 28) instead of "je" (74 28):
 *     the world-specific saver writes worlds to text incompletely. The 9 bytes at 0x140BDCEA8 jump to
 *     the plugin's code, which makes that choice each time a file is saved.
 *  4. Editor: the command "Code name" (the program's string; Ctrl+Shift+Alt+C) switches metadata names
 *     between display names and code names:
 *       - property names: the program's display-name getter of metadata members (0x140B732E0, "mov
 *         rcx,[rcx+18h] ; jmp IdToString", which the property sheets, the property search and the child
 *         lists use) jumps to the plugin's getter, which gives the code name instead while code names
 *         are on, also for the members without a display name, which the editor hides and which so
 *         become visible. The metadata itself is never changed: the engine identifies some members by
 *         their display names (a shader modifier names the shader parameter it changes by it, e.g. a
 *         Texture animator's "base offset U"; the loop at 0x1405368E5 compares the members' display
 *         names), and the previous version, which wrote the code names into the metadata, made those
 *         modifiers do nothing while code names were on;
 *       - enum and flags values: the 7 places that choose between the display and the code names of
 *         values by a developer flag (0x14330AA74) read the plugin's flag instead: the program's, or 1
 *         while code names are on. The Rendering menu of the views chooses the same way between the
 *         names and the labels of its console variables (0x1416483CA): it reads the plugin's flag too;
 *       - walks of whole object trees: the search box of the preferences dialog (its
 *         Message.TextChanged handler, 0x141763B70: the property search of each section's object and
 *         the tree under each result), the property tree filter (for each row, everything under it
 *         until something matches), the file browser's list of the resources a file holds, and the
 *         search for the row of a value (Message.PleaseShowNode). They go through the child lists of
 *         the objects with no depth limit and no check for objects already visited. A class member is
 *         a child when its display name is not empty (0x1416C0FF8 in the child enumeration), so the
 *         members the editor hides - pointers to other objects, some back to their owners - would
 *         lead them round and round: the editor froze. During such a walk (its calls at 0x141764124,
 *         0x141764223, 0x1416F6CA1, 0x1416AFDC2, 0x1416F7830) those members have no name again, for
 *         that test and for the name the property search matches (0x141764D81): the walks go through,
 *         find and list what they do with code names off.
 *  5. The program's testing functions tstReportSuccess() and tstReportFailure(strDescription, strFile)
 *     are declared by the program with the flags 0, so that neither the console nor a script can call
 *     them. Right after the program registers their table, the plugin finds each symbol by its name
 *     (FindSymbol) and gives it the flags of the program's console functions, 0x10002. (The other two of
 *     that table, tstStartTesting() and tstStopTesting(), it leaves as they are: they did not work as one
 *     would expect from the console.)
 *  6. The script function sdbDebugBreak(): the program's script debugger break (0x1405AF530), which it
 *     calls from its debug hooks but does not declare. Declared like the program's own script
 *     functions (function type flags 0x4000, which world scripts may call; INDEX: the action the
 *     debugger continued with, 1 continue, 2 step over, 3 step out, 4 step into, or 0 when not called
 *     on the script debugging thread, where it only logs that it failed).
 *
 * How it works
 *  - Cvars are declared by static record tables passed to RegisterDeclarations() (0x140B2E0F0) while
 *    each engine module initializes. The call in a "Core" module initializer (0x140B6A8DB) is
 *    redirected so that the plugin's tables (variables; daDumpAtlases, sdbDebugBreak) are registered right after
 *    that one, exactly like built-in ones. prj_dgmDecapitatorGripMode is of a type the game declares
 *    later (DecapitatorGripMode, with the game declarations registered at 0x1411CC453), and the
 *    program looks up every cvar's type when it saves its cvars: it is declared right after that
 *    type, through that call. Cvars with the "saved" flag (0x4) are written by the program itself to
 *    its .ini when it closes and read back when it starts.
 *  - Editor only: the command is registered in "CommandHandler.Global", where the editor registers its
 *    own tool commands at startup: the call that fetches that handler there (0x140160FE8) is
 *    redirected, and the command is added right before them.
 *  - Editor only: the 8 developer-flag calls and the 5 calls that start a walk (point 4) are
 *    redirected to the plugin's functions, and the display-name getter jumps to the plugin's getter
 *    (its 9 bytes: a jmp and 4 int3); they all do what the program did while code names are off.
 *  - The call that registers the testing functions' table (point 5) is redirected too.
 *  - res_bSaveInTextFormat lives in a read-only section of the exe, so the page that holds it is made
 *    writable.
 *
 * Like the other Sam2017 plugins it must be loaded before the program starts (msimg32.dll loader), it
 * checks the exact exe build and the code it relies on, never changes anything when a check fails, and
 * writes what it did to <exe name>.asi.log next to the program.
 *
 * Built freestanding (no C runtime), see build.sh.
 */

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef long long          s64;
typedef __WCHAR_TYPE__     wchar_t;
typedef u64                size_t;
typedef int                BOOL;
typedef unsigned long      DWORD;
typedef void              *HANDLE;
typedef void              *HMODULE;

#define WINAPI
#define DLLIMPORT __declspec(dllimport)

typedef struct {
    void  *BaseAddress;
    void  *AllocationBase;
    DWORD  AllocationProtect;
    u16    PartitionId;
    u16    pad0;
    size_t RegionSize;
    DWORD  State;
    DWORD  Protect;
    DWORD  Type;
    DWORD  pad1;
} MEMORY_BASIC_INFORMATION;

DLLIMPORT BOOL    WINAPI DisableThreadLibraryCalls(HMODULE);
DLLIMPORT HMODULE WINAPI GetModuleHandleW(const wchar_t *);
DLLIMPORT BOOL    WINAPI GetModuleHandleExW(DWORD, const wchar_t *, HMODULE *);
DLLIMPORT DWORD   WINAPI GetModuleFileNameW(HMODULE, wchar_t *, DWORD);
DLLIMPORT DWORD   WINAPI GetEnvironmentVariableW(const wchar_t *, wchar_t *, DWORD);
DLLIMPORT BOOL    WINAPI SetEnvironmentVariableW(const wchar_t *, const wchar_t *);
DLLIMPORT void   *WINAPI VirtualAlloc(void *, size_t, DWORD, DWORD);
DLLIMPORT BOOL    WINAPI VirtualFree(void *, size_t, DWORD);
DLLIMPORT BOOL    WINAPI VirtualProtect(void *, size_t, DWORD, DWORD *);
DLLIMPORT size_t  WINAPI VirtualQuery(const void *, MEMORY_BASIC_INFORMATION *, size_t);
DLLIMPORT BOOL    WINAPI FlushInstructionCache(HANDLE, const void *, size_t);
DLLIMPORT HANDLE  WINAPI GetCurrentProcess(void);
DLLIMPORT DWORD   WINAPI GetLastError(void);
DLLIMPORT HANDLE  WINAPI CreateFileW(const wchar_t *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
DLLIMPORT BOOL    WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
DLLIMPORT BOOL    WINAPI CloseHandle(HANDLE);
DLLIMPORT void    WINAPI OutputDebugStringW(const wchar_t *);
DLLIMPORT HMODULE WINAPI LoadLibraryW(const wchar_t *);
DLLIMPORT void   *WINAPI GetProcAddress(HMODULE, const char *);
DLLIMPORT HANDLE  WINAPI CreateThread(void *, size_t, DWORD (WINAPI *)(void *), void *, DWORD, DWORD *);
DLLIMPORT void    WINAPI Sleep(DWORD);

#define DLL_PROCESS_ATTACH        1
#define MEM_COMMIT                0x1000
#define MEM_RESERVE               0x2000
#define MEM_RELEASE               0x8000
#define MEM_FREE                  0x10000
#define PAGE_READONLY             0x02
#define PAGE_READWRITE            0x04
#define PAGE_WRITECOPY            0x08
#define PAGE_EXECUTE_READ         0x20
#define PAGE_EXECUTE_READWRITE    0x40
#define PAGE_EXECUTE_WRITECOPY    0x80
#define PAGE_GUARD                0x100
#define FILE_APPEND_DATA          0x0004
#define FILE_SHARE_READ_WRITE     0x0003
#define OPEN_ALWAYS               4
#define FILE_ATTRIBUTE_NORMAL     0x80
#define INVALID_HANDLE            ((HANDLE)(s64)-1)
#define MB_ICONWARNING            0x00000030
#define MB_SETFOREGROUND          0x00010000
#define MB_TOPMOST                0x00040000
#define GET_MODULE_HANDLE_EX_FLAG_PIN          0x1
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 0x4

/* ------------------------------------------------------------------------- */
/* What the plugin knows about the exe                                        */
/* ------------------------------------------------------------------------- */

#include "places.h"       /* what it looks for in the program (a set for the editor, one for the game), the cvar list */

/* What it uses in the running program, found there when it starts (Resolve; no build is known by number): an RVA of
   0 is something that program does not have - the game has no command handler of the editor, no codename mode, no
   res_bSaveInTextFormat. */
typedef struct CallSite { unsigned int rva; unsigned char orig[5]; } CallSite;       /* orig: call <its target> */
typedef struct SigSite { unsigned int rva; unsigned char len, orig[5]; } SigSite;
typedef struct ExeBuild {
    unsigned int sizeOfImage;
    CallSite sites[NUM_SITES];
    const SigSite *sig;                          /* 0: no asi_ns_bSignatures (the game) */
    SigSite sigSites[NUM_SIG_SITES];
    unsigned int rvaSECURITY_COOKIE, rvaTextSaveSkip;
    unsigned int rvaRegisterDeclarations, rvaGetGlobalCmdHandler, rvaRegisterCommand, rvaRegisterShortcut, rvaDevFlag;
    unsigned int rvaIdToString, rvaChildEnum, rvaDumpAtlas, rvaAtlasArray, rvaAtlasMutex, rvaMutexLock, rvaMutexUnlock;
    unsigned int rvaThreadId, rvaTEXT_SAVE, rvaMemberNameGetter, rvaSearchSection, rvaSearchResults, rvaFilterMatch;
    unsigned int rvaLocalChildren, rvaFindNode, rvaFindSymbol, rvaTstTable, rvaSdbDebugBreak, rvaSigWrite;
    unsigned short tstName[NUM_TST_FUNCTIONS];   /* qword index of the name in each testing symbol's record */
    const char *str[NUM_STRINGS];                /* the program's strings (or the plugin's copy) */
    unsigned int rvaCvar[NUM_CVARS_EXE];         /* 0: not in this program, or it declares that one itself */
} ExeBuild;
static ExeBuild g_rt;
static const ProgramPlaces *g_places;
static unsigned long long g_place[MAX_PLACES];

/* the running program (the editor or the game) */
static const struct ExeBuild *g_build = &g_rt;
#define SITE_PRESENT(i)             (g_build->sites[i].rva != 0)
#define HAS_COMMAND                 (g_build->rvaGetGlobalCmdHandler != 0)   /* the editor */
#define HAS_TEXT_SAVE               (g_build->rvaTEXT_SAVE != 0)            /* the editor */
#define HAS_NAME_GETTER             (g_build->rvaMemberNameGetter != 0)     /* the editor */
#define EXE_STR(i)                  (g_build->str[i])

#define SECURITY_COOKIE_DEFAULT     0x00002B992DDFA232ULL   /* __security_cookie before the CRT starts */

/* Engine declaration records: kind 1 = function type, kind 2 = variable or function; a variable's type
   is given by name (type kind 1), a function's by the index (type kind 2) of a kind-1 record of the same
   table. Flags as the program's own declarations use them: 0x10002 a console variable, 0x4 saved: the
   program writes it to its .ini (the editor: SeriousEditor.ini) when it closes and reads it back when
   it starts. */
#define DECL_FUNCTION_TYPE          1
#define DECL_SYMBOL                 2
#define DECL_END                    (~0ULL)
#define FUNCTION_FLAGS              0x10002ULL

/* The console variables (CVARS of tools/gen_expect.py; their address in the program is found by the code that
   reads it: g_build->rvaCvar[i], 0 where the program has no such variable, or declares it itself). The type,
   "min"/"max" and their values are strings of the program. A variable in a read-only section is made writable. */
static const CVarDef g_cvars[NUM_CVARS_EXE] = { CVAR_DEFS };
#define NUM_CVARS       NUM_CVARS_EXE
#define CVAR_RVA(i)     (g_build->rvaCvar[i])
#define CVAR_PRESENT(i) (CVAR_RVA(i) != 0)
#define CVAR_TEXT_SAVE  1                                   /* res_bSaveInTextFormat */
/* declared with the game declarations of its type (DecapitatorGripMode), not in the Core module */
#define CVAR_LATE(cv)   ((cv)->type == STR_DGM)

/* the console function */
#define FN_DUMP_ATLASES       "daDumpAtlases"
#define ATLAS_DUMP_LIST       1        /* DumpAtlas flags: the list of textures (.txt) */
#define ATLAS_DUMP_CONTENT    2        /*                  the content (.tga); 4 would add every mip */
/* the script function: the program's script debugger break, which it calls but does not declare */
#define FN_SDB_DEBUG_BREAK    "sdbDebugBreak"
#define SCRIPT_FN_TYPE_FLAGS  0x4000   /* function type flag of the program's script functions (mthRndF...): world
                                          scripts may call them; console functions (symbol flags 0x10002) they may not */

/* The editor command: id and tooltip are the program's "Code name" */
#define KEY_CTRL_SHIFT_ALT_C  0xE0000042u   /* Ctrl 0x80000000 | Alt 0x40000000 | Shift 0x20000000 | KID_C 0x42 */
#define CAE_KEYPRESS          2             /* command activation event */

/* Engine metadata (checked by gen_expect.py in each build: the program's name getters read them) */
#define MEMBER_DISPLAY(m)     (*(const volatile u64 *)((const u8 *)(m) + 0x18))   /* name ids: the name strings */
#define MEMBER_CODE(m)        (*(const volatile u64 *)((const u8 *)(m) + 0x20))
/* a symbol of the program (what RegisterDeclarations makes of a kind-2 record): its address, its flags */
#define SYMBOL_ADDRESS(s)     (*(u64 *volatile)((u8 *)(s) + 0x10))
#define SYMBOL_FLAGS(s)       (*(volatile u32 *)((u8 *)(s) + 0x38))
#define CONSOLE_FN_FLAGS      0x10002u      /* the flags of the program's console functions */

#define MOD_NAME          L"MoreConsoleCommandsSED"
#define MOD_NAME_A        "MoreConsoleCommandsSED"
#define APPLIED_ENV_VAR   L"SAM2017_MoreConsoleCommandsSED"
#define STUB_MAGIC        0x43373153u   /* "S17C" */
#define STUB_VERSION      5
#define STUB_SITES        0x40          /* jmp [rip] stubs of the redirected calls, 0x10 bytes each */
#define STUB_TEXT_SAVE    0x180         /* the world saving choice (54 bytes) */
#define STUB_NAME_GETTER  0x1C0         /* jmp [rip] to the plugin's display-name getter */
_Static_assert(STUB_SITES + 0x10 * NUM_SITES <= STUB_TEXT_SAVE, "stub layout");
_Static_assert(STUB_TEXT_SAVE + 54 <= STUB_NAME_GETTER, "stub layout");

/* {owner thread, lock count, CRITICAL_SECTION *}: the program's lock of the atlases */
typedef struct EngineLock { volatile int owner; volatile int count; void *cs; } EngineLock;
/* the program's static stack arrays of pointers (atlases) */
typedef struct PtrArray { u8 **data; volatile int count; int allocated; int step; } PtrArray;

typedef void (*PFN_RegisterDeclarations)(const u64 *table);
typedef u64  (*PFN_Pass4)(u64, u64, u64, u64);
typedef u64  (*PFN_Pass2)(u64, u64);
typedef u64  (*PFN_Pass6)(u64, u64, u64, u64, u64, u64);
typedef const char *(*PFN_IdToString)(u64 id);
typedef void *(*PFN_FindSymbol)(const char *name);
typedef int  (*PFN_CommandFn)(void *);
typedef void (*PFN_RegisterCommand)(void *handler, const char *id, const char *tooltip,
                                    PFN_CommandFn execute, PFN_CommandFn update, u64 extra);
typedef void (*PFN_RegisterShortcut)(void *handler, const char *commandId, const char *shortcutId,
                                     u32 key, u32 activationEvent, u64 extra);
typedef int  (*PFN_MutexLock)(void **cs);
typedef void (*PFN_MutexUnlock)(void **cs);
typedef int  (*PFN_ThreadId)(void);
typedef void (*PFN_DumpAtlas)(void *atlas, int flags);

_Static_assert(sizeof(MEMORY_BASIC_INFORMATION) == 48, "MEMORY_BASIC_INFORMATION layout");
_Static_assert(sizeof(EngineLock) == 16, "EngineLock layout");

/* ------------------------------------------------------------------------- */
/* Freestanding helpers                                                       */
/* ------------------------------------------------------------------------- */

void *memset(void *dst, int c, size_t n)
{
    volatile u8 *d = (volatile u8 *)dst;
    while (n--) *d++ = (u8)c;
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n)
{
    volatile u8 *d = (volatile u8 *)dst;
    const volatile u8 *s = (const volatile u8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}

static int StrEqA(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static const wchar_t *FileNamePart(const wchar_t *path)
{
    const wchar_t *p = path;
    for (; *path; path++) if (*path == L'\\' || *path == L'/') p = path + 1;
    return p;
}

/* Text builder (UTF-16), converted to UTF-8 for the log file. */
#define TEXT_MAX 8192
typedef struct Text { wchar_t buf[TEXT_MAX]; unsigned len; } Text;

static void TReset(Text *t) { t->len = 0; t->buf[0] = 0; }
static void TW(Text *t, const wchar_t *s)
{
    while (s && *s && t->len + 1 < TEXT_MAX) t->buf[t->len++] = *s++;
    t->buf[t->len] = 0;
}
static void TA(Text *t, const char *s)   /* ASCII only */
{
    while (s && *s && t->len + 1 < TEXT_MAX) t->buf[t->len++] = (wchar_t)(u8)*s++;
    t->buf[t->len] = 0;
}
static void THex(Text *t, u64 v)
{
    char tmp[24]; int n = 0;
    const char *digits = "0123456789abcdef";
    do { tmp[n++] = digits[v & 15]; v >>= 4; } while (v);
    TA(t, "0x");
    while (n--) { char c[2] = { tmp[n], 0 }; TA(t, c); }
}
static void TDec(Text *t, u64 v)
{
    char tmp[24]; int n = 0;
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n--) { char c[2] = { tmp[n], 0 }; TA(t, c); }
}

/* ------------------------------------------------------------------------- */
/* Globals                                                                    */
/* ------------------------------------------------------------------------- */

static HMODULE  g_self;
static u8      *g_exe;                    /* image base of the program */
static wchar_t  g_exePath[1100];
static wchar_t  g_selfPath[1100];
static wchar_t  g_logPath[1100];
static const wchar_t *g_exeFile;          /* file name parts */
static const wchar_t *g_selfFile;

static Text     g_line;                   /* one log line / message */
static Text     g_box;                    /* message box text */
static char     g_utf8[TEXT_MAX * 3 + 8];

static u8      *g_stub;                   /* 64 KB block near the program code */
static u64      g_table[12 * NUM_CVARS + 8 + 1];   /* the variables: 8 + 2 * 2 attribute qwords each, asi_ns_bSignatures, end */
static u64      g_lateTable[12 * NUM_CVARS + 1];   /* those of a type the game declares later */
static u64      g_fnTable[2 * (14 + 8) + 1];   /* daDumpAtlases, sdbDebugBreak: their type records, their records, end */
static u64      g_fnTypeSlot[2];               /* the program keeps the function types it made here */
static volatile int g_cvarsRegistered;

/* asi_ns_bSignatures (editor): 1 (the default) the editor signs the files it saves, as always; 0 the three places
   where it writes the signature (g_build->sig) are 90 90 90 90 90, 90 90 and 90 90 90 90 90. Its own variable, not
   saved. A thread started with the declarations puts the code in step with it. */
#define VAR_SIGNATURES        "asi_ns_bSignatures"
#define SIG_POLL_MS           20
#define HAS_SIGNATURES        (g_build->sig != 0)
static volatile int g_nsSignatures = 1;
static volatile int g_sigActive;          /* the places were original at the start: the variable is declared */
static int          g_sigCodeSigns = 1;   /* what the code does now */
static volatile int g_sigThread;
static volatile int g_lateRegistered;
static volatile int g_commandAdded;

static volatile int g_testingDone;
/* codename mode: on or off */
static volatile int g_codeNames;
/* a walk of a whole object tree is running (nested calls counted); stack address of the outermost
   call: a call at or above it is not nested in it (the count was left by an exception) */
static volatile int g_walkDepth;
static u64          g_walkOuterFrame;

/* ------------------------------------------------------------------------- */
/* Log file and message box (same conventions as the other Sam2017 plugins)   */
/* ------------------------------------------------------------------------- */

static void BuildLogPath(void)
{
    /* <exe dir>\<exe name without extension>.asi.log, shared with the loader */
    unsigned i = 0, dot = 0, nameStart = 0;
    for (; g_exePath[i] && i < 1000; i++) {
        g_logPath[i] = g_exePath[i];
        if (g_exePath[i] == L'\\' || g_exePath[i] == L'/') { nameStart = i + 1; dot = 0; }
        else if (g_exePath[i] == L'.') dot = i;
    }
    if (dot <= nameStart) dot = i;
    g_logPath[dot] = 0;
    {
        const wchar_t *ext = L".asi.log";
        unsigned j = 0;
        while (ext[j]) { g_logPath[dot + j] = ext[j]; j++; }
        g_logPath[dot + j] = 0;
    }
}

static unsigned ToUtf8(const wchar_t *s, char *out, unsigned cap)
{
    unsigned n = 0;
    while (*s && n + 4 < cap) {
        u32 c = (u16)*s++;
        if (c >= 0xD800 && c <= 0xDBFF && *s >= 0xDC00 && *s <= 0xDFFF)
            c = 0x10000 + ((c - 0xD800) << 10) + ((u16)*s++ - 0xDC00);
        if (c < 0x80) out[n++] = (char)c;
        else if (c < 0x800) { out[n++] = (char)(0xC0 | (c >> 6)); out[n++] = (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) {
            out[n++] = (char)(0xE0 | (c >> 12)); out[n++] = (char)(0x80 | ((c >> 6) & 63));
            out[n++] = (char)(0x80 | (c & 63));
        } else {
            out[n++] = (char)(0xF0 | (c >> 18)); out[n++] = (char)(0x80 | ((c >> 12) & 63));
            out[n++] = (char)(0x80 | ((c >> 6) & 63)); out[n++] = (char)(0x80 | (c & 63));
        }
    }
    out[n] = 0;
    return n;
}

/* Writes "[<plugin file>] <text>\r\n" to the log and to the debugger. */
static void LogText(const wchar_t *text)
{
    static Text line;
    HANDLE h;
    DWORD written;
    unsigned n;

    TReset(&line);
    TW(&line, L"[");
    TW(&line, g_selfFile);
    TW(&line, L"] ");
    TW(&line, text);
    TW(&line, L"\r\n");
    OutputDebugStringW(line.buf);

    if (!g_logPath[0]) return;
    n = ToUtf8(line.buf, g_utf8, sizeof(g_utf8));
    h = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ_WRITE, 0, OPEN_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE) return;
    WriteFile(h, g_utf8, n, &written, 0);
    CloseHandle(h);
}

static void ShowBox(const wchar_t *text)
{
    typedef int (WINAPI *PFN_MessageBoxW)(HANDLE, const wchar_t *, const wchar_t *, u32);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    PFN_MessageBoxW mb;
    if (!user32) user32 = LoadLibraryW(L"user32.dll");
    if (!user32) return;
    mb = (PFN_MessageBoxW)GetProcAddress(user32, "MessageBoxW");
    if (mb) mb(0, text, L"Sam2017 mods", MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST);
}

/* Logs "NOT APPLIED: <reason>" and tells the user. */
static void NotApplied(const wchar_t *reason)
{
    TReset(&g_line);
    TW(&g_line, L"NOT APPLIED: ");
    TW(&g_line, reason);
    LogText(g_line.buf);

    TReset(&g_box);
    TW(&g_box, g_selfFile);
    TW(&g_box, L" was not applied to ");
    TW(&g_box, g_exeFile);
    TW(&g_box, L".\n\n");
    TW(&g_box, reason);
    TW(&g_box, L"\n\nThe program continues without this mod. Details are in the file ");
    TW(&g_box, FileNamePart(g_logPath));
    TW(&g_box, L" next to the program.");
    ShowBox(g_box.buf);
}

/* ------------------------------------------------------------------------- */
/* Memory helpers                                                             */
/* ------------------------------------------------------------------------- */

#define PROT_READABLE (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | \
                       PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)
#define PROT_WRITABLE (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)

/* every byte of [p, p + n) committed with one of the protections */
static int HasProtection(const void *p, size_t n, DWORD protections)
{
    MEMORY_BASIC_INFORMATION mbi;
    const u8 *a = (const u8 *)p, *end = a + n;
    while (a < end) {
        if (!VirtualQuery(a, &mbi, sizeof(mbi))) return 0;
        if (mbi.State != MEM_COMMIT) return 0;
        if (!(mbi.Protect & protections) || (mbi.Protect & PAGE_GUARD)) return 0;
        a = (const u8 *)mbi.BaseAddress + mbi.RegionSize;
    }
    return 1;
}
static int IsReadable(const void *p, size_t n) { return HasProtection(p, n, PROT_READABLE); }

/* Target of the "call rel32" / "jmp rel32" at site. */
static u8 *Rel32Target(const u8 *site)
{
    s64 rel = (s64)(int)((u32)site[1] | ((u32)site[2] << 8) | ((u32)site[3] << 16) | ((u32)site[4] << 24));
    return (u8 *)site + 5 + rel;
}

/* Reserves a 64 KB block within +-2 GB of every patched call (and of the world saving), below the exe
   image first (the other Sam2017 mods use fixed blocks right after the image). */
static u8 *AllocNearProgram(void)
{
    const u64 gran = 0x10000, room = 0x7FFF0000ULL;
    u64 lo = 0, hi = ~0ULL, a;
    unsigned i;
    MEMORY_BASIC_INFORMATION mbi;

    for (i = 0; i <= NUM_SITES + 1; i++) {
        u64 next, l, h;
        if (i < NUM_SITES) {
            if (!SITE_PRESENT(i)) continue;
            next = (u64)(g_exe + g_build->sites[i].rva + 5);
        } else if (i == NUM_SITES) {
            if (!HAS_TEXT_SAVE) continue;
            next = (u64)(g_exe + g_build->rvaTEXT_SAVE + 5);
        } else {
            if (!HAS_NAME_GETTER) continue;
            next = (u64)(g_exe + g_build->rvaMemberNameGetter + 5);
        }
        l = next > room ? next - room : 0;
        h = next + room;
        if (l > lo) lo = l;
        if (h < hi) hi = h;
    }
    lo = (lo + gran - 1) & ~(gran - 1);

    /* 1) downwards from just below the image */
    a = (((u64)g_exe) & ~(gran - 1)) - gran;
    while (a >= lo && a + gran <= hi) {
        if (!VirtualQuery((void *)a, &mbi, sizeof(mbi))) break;
        if (mbi.State == MEM_FREE) {
            if ((u64)mbi.BaseAddress + mbi.RegionSize >= a + gran) {
                void *p = VirtualAlloc((void *)a, gran, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
                if (p) return (u8 *)p;
            }
            if (a < lo + gran) break;
            a -= gran;
        } else {
            /* skip the whole allocation (allocations start on 64 KB boundaries) */
            u64 below = (u64)mbi.AllocationBase & ~(gran - 1);
            if (below < lo + gran) break;
            a = below - gran;
        }
    }
    /* 2) upwards, leaving 64 MB after the image for the other mods' blocks */
    a = ((u64)g_exe + g_rt.sizeOfImage + 0x4000000ULL + gran - 1) & ~(gran - 1);
    while (a + gran <= hi) {
        if (!VirtualQuery((void *)a, &mbi, sizeof(mbi))) break;
        if (mbi.State == MEM_FREE) {
            if ((u64)mbi.BaseAddress + mbi.RegionSize >= a + gran) {
                void *p = VirtualAlloc((void *)a, gran, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
                if (p) return (u8 *)p;
            }
            a += gran;
        } else {
            a = ((u64)mbi.BaseAddress + mbi.RegionSize + gran - 1) & ~(gran - 1);
        }
    }
    return 0;
}

/* The program's lock pattern: lock, then count + owner; unlock: count - 1, owner -1 when free.
   Returns 0 (nothing locked) while the lock has no critical section yet. */
static int LockEngine(EngineLock *l)
{
    if (!*(void *const volatile *)&l->cs) return 0;
    if (((PFN_MutexLock)(g_exe + g_build->rvaMutexLock))(&l->cs) == 0) {
        int tid = ((PFN_ThreadId)(g_exe + g_build->rvaThreadId))();
        l->count++;
        l->owner = tid;
    }
    return 1;
}

static void UnlockEngine(EngineLock *l)
{
    if (--l->count == 0) l->owner = -1;
    ((PFN_MutexUnlock)(g_exe + g_build->rvaMutexUnlock))(&l->cs);
}

/* ------------------------------------------------------------------------- */
/* 1+2: declaring the cvars and daDumpAtlases inside the Core module          */
/* ------------------------------------------------------------------------- */

/* The console function daDumpAtlases(): every dynamic texture atlas, like the program dumps one. */
static void DumpAtlases(void)
{
    EngineLock *lock = (EngineLock *)(g_exe + g_build->rvaAtlasMutex - 8);
    PtrArray *atlases = (PtrArray *)(g_exe + g_build->rvaAtlasArray);
    PFN_DumpAtlas dump = (PFN_DumpAtlas)(g_exe + g_build->rvaDumpAtlas);
    int locked = LockEngine(lock), i, n = 0;

    for (i = 0; i < atlases->count; i++) {
        u8 *atlas = atlases->data[i];
        if (!atlas) continue;
        dump(atlas, ATLAS_DUMP_LIST | ATLAS_DUMP_CONTENT);
        n++;
    }
    if (locked) UnlockEngine(lock);

    TReset(&g_line);
    TW(&g_line, L"daDumpAtlases(): ");
    TDec(&g_line, (u64)n);
    TW(&g_line, L" dynamic texture atlas(es) dumped to Temp/");
    LogText(g_line.buf);
}

/* the variables of one table: those of the Core module (late 0) or those declared with their type (late 1) */
static void BuildVariableTable(u64 *t, int late)
{
    /* Same layout as the program's own static declaration tables:
       variable: 2, name, user name, address, type kind (1 = by name), type name, flags,
                 attribute count, attribute (name, value) pairs; ... ; -1 */
    int i, k = 0;
    for (i = 0; i < NUM_CVARS; i++) {
        const CVarDef *cv = &g_cvars[i];
        if (!CVAR_PRESENT(i) || CVAR_LATE(cv) != late) continue;
        t[k++] = DECL_SYMBOL;
        t[k++] = (u64)cv->name;
        t[k++] = (u64)EXE_STR(STR_EMPTY);
        t[k++] = (u64)(g_exe + CVAR_RVA(i));
        t[k++] = 1;
        t[k++] = (u64)EXE_STR(cv->type);
        t[k++] = cv->flags;
        t[k++] = (cv->minValue != STR_NONE ? 1 : 0) + (cv->maxValue != STR_NONE ? 1 : 0);
        if (cv->minValue != STR_NONE) { t[k++] = (u64)EXE_STR(STR_MIN); t[k++] = (u64)EXE_STR(cv->minValue); }
        if (cv->maxValue != STR_NONE) { t[k++] = (u64)EXE_STR(STR_MAX); t[k++] = (u64)EXE_STR(cv->maxValue); }
    }
    if (!late && g_sigActive) {
        t[k++] = DECL_SYMBOL;
        t[k++] = (u64)VAR_SIGNATURES;
        t[k++] = (u64)EXE_STR(STR_EMPTY);
        t[k++] = (u64)&g_nsSignatures;
        t[k++] = 1;
        t[k++] = (u64)EXE_STR(STR_BOOL);
        t[k++] = 0x10002;                         /* like the program's BOOLs that are not saved */
        t[k++] = 0;
    }
    t[k] = DECL_END;
}

static void BuildDeclarationTables(void)
{
    int k = 0;
    BuildVariableTable(g_table, 0);
    BuildVariableTable(g_lateTable, 1);

    /* function types: 1, 9, index, name, 0, 0, type flags, 0, 1, class "" (global), 1, return type
       by name, parameter count 0, where the program keeps the type; then the functions: 2, name, user
       name, address, type kind 2 (this table's type record of that index), that index, flags, 0
       attributes; -1. daDumpAtlases: a console function (void, symbol flags 0x10002); sdbDebugBreak: a
       script function like the program's (INDEX, type flags 0x4000, symbol flags 0). */
    static const struct { const char *name; int ret; u64 typeFlags, flags; } fns[2] = {
        { FN_DUMP_ATLASES, STR_VOID, 0, FUNCTION_FLAGS },
        { FN_SDB_DEBUG_BREAK, STR_INDEX, SCRIPT_FN_TYPE_FLAGS, 0 },
    };
    u64 addr[2];
    int f;
    addr[0] = (u64)(void *)DumpAtlases;
    addr[1] = (u64)(g_exe + g_build->rvaSdbDebugBreak);
    for (f = 0; f < 2; f++) {
        g_fnTable[k++] = DECL_FUNCTION_TYPE;
        g_fnTable[k++] = 9;
        g_fnTable[k++] = (u64)f;
        g_fnTable[k++] = (u64)fns[f].name;
        g_fnTable[k++] = 0; g_fnTable[k++] = 0; g_fnTable[k++] = fns[f].typeFlags; g_fnTable[k++] = 0;
        g_fnTable[k++] = 1;
        g_fnTable[k++] = (u64)EXE_STR(STR_EMPTY);
        g_fnTable[k++] = 1;
        g_fnTable[k++] = (u64)EXE_STR(fns[f].ret);
        g_fnTable[k++] = 0;
        g_fnTable[k++] = (u64)&g_fnTypeSlot[f];
    }
    for (f = 0; f < 2; f++) {
        g_fnTable[k++] = DECL_SYMBOL;
        g_fnTable[k++] = (u64)fns[f].name;
        g_fnTable[k++] = (u64)EXE_STR(STR_EMPTY);
        g_fnTable[k++] = addr[f];
        g_fnTable[k++] = 2;
        g_fnTable[k++] = (u64)f;
        g_fnTable[k++] = fns[f].flags;
        g_fnTable[k++] = 0;
    }
    g_fnTable[k] = DECL_END;
}

/* "declared: <type> <name> at <address>, ..." for the variables of one table */
static void LogDeclared(int late)
{
    int i, n = 0;
    TReset(&g_line);
    TW(&g_line, L"declared:");
    for (i = 0; i < NUM_CVARS; i++) {
        const CVarDef *cv = &g_cvars[i];
        if (!CVAR_PRESENT(i) || CVAR_LATE(cv) != late) continue;
        TW(&g_line, n++ ? L", " : L" ");
        if (cv->flags & 0x4) TW(&g_line, L"saved ");
        TA(&g_line, EXE_STR(cv->type));
        TW(&g_line, L" ");
        TA(&g_line, cv->name);
        if (cv->minValue != STR_NONE || cv->maxValue != STR_NONE) {
            TW(&g_line, L" (");
            if (cv->minValue != STR_NONE) TA(&g_line, EXE_STR(cv->minValue));
            TW(&g_line, L"..");
            if (cv->maxValue != STR_NONE) TA(&g_line, EXE_STR(cv->maxValue));
            TW(&g_line, L")");
        }
        TW(&g_line, L" at ");
        THex(&g_line, (u64)(g_exe + CVAR_RVA(i)));
    }
    if (!late && g_sigActive) {
        TW(&g_line, n++ ? L", " : L" ");
        TW(&g_line, L"BOOL " VAR_SIGNATURES L" (this plugin's, 1) at ");
        THex(&g_line, (u64)&g_nsSignatures);
    }
    if (!late) {
        TW(&g_line, L"; the console function " FN_DUMP_ATLASES L"() at ");
        THex(&g_line, (u64)(void *)DumpAtlases);
        TW(&g_line, L"; the script function INDEX " FN_SDB_DEBUG_BREAK L"(): the program's script debugger break at ");
        THex(&g_line, (u64)(g_exe + g_build->rvaSdbDebugBreak));
    } else {
        TW(&g_line, L" (after the game declared its type)");
    }
    LogText(g_line.buf);
}

/* asi_ns_bSignatures: puts the three signature places in step with the variable. Each place is changed with one
   16-byte compare-exchange of the aligned block that holds it, so code running there sees either the old instruction
   or the new one. */
static int WriteCode(u8 *at, const u8 *bytes, size_t n, DWORD *err);
static int Write16Atomic(u8 *at, const u8 *bytes, unsigned n)
{
    u8 *block = (u8 *)((u64)at & ~15ULL);
    DWORD old, tmp;
    if (at + n > block + 16) return 0;
    if (!VirtualProtect(block, 16, PAGE_EXECUTE_READWRITE, &old)) return 0;
    for (;;) {
        u64 lo = ((volatile u64 *)block)[0], hi = ((volatile u64 *)block)[1], nlo, nhi;
        u8 b[16];
        unsigned char ok;
        memcpy(b, &lo, 8);
        memcpy(b + 8, &hi, 8);
        memcpy(b + (at - block), bytes, n);
        memcpy(&nlo, b, 8);
        memcpy(&nhi, b + 8, 8);
        __asm__ __volatile__("lock cmpxchg16b %1\n\tsete %0"
                             : "=q"(ok), "+m"(*(volatile u64 (*)[2])block), "+a"(lo), "+d"(hi)
                             : "b"(nlo), "c"(nhi) : "memory", "cc");
        if (ok) break;
    }
    VirtualProtect(block, 16, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), block, 16);
    return 1;
}

static void LogSignaturePlaces(void)
{
    unsigned j;
    for (j = 0; j < NUM_SIG_SITES; j++) {
        TW(&g_line, j == 0 ? L"" : j + 1 == NUM_SIG_SITES ? L" and " : L", ");
        THex(&g_line, (u64)(g_exe + g_build->sig[j].rva));
    }
}

static void SyncSignatures(void)
{
    static const u8 nops[5] = { 0x90, 0x90, 0x90, 0x90, 0x90 };
    int want = g_nsSignatures != 0;
    unsigned j;
    if (!g_sigActive || want == g_sigCodeSigns) return;
    for (j = 0; j < NUM_SIG_SITES; j++) {
        const SigSite *ss = &g_build->sig[j];
        DWORD err = 0;
        u8 *at = g_exe + ss->rva;
        if (!Write16Atomic(at, want ? ss->orig : nops, ss->len) &&
            !WriteCode(at, want ? ss->orig : nops, ss->len, &err)) {
            unsigned k;
            for (k = 0; k < j; k++)       /* back to what it was */
                if (!Write16Atomic(g_exe + g_build->sig[k].rva, want ? nops : g_build->sig[k].orig, g_build->sig[k].len))
                    WriteCode(g_exe + g_build->sig[k].rva, want ? nops : g_build->sig[k].orig, g_build->sig[k].len, &err);
            g_sigActive = 0;
            TReset(&g_line);
            TW(&g_line, VAR_SIGNATURES L": VirtualProtect failed at ");
            THex(&g_line, (u64)at);
            TW(&g_line, L"; it does nothing from now on");
            LogText(g_line.buf);
            return;
        }
    }
    g_sigCodeSigns = want;
    TReset(&g_line);
    if (want) {
        TW(&g_line, VAR_SIGNATURES L" = 1: the files saved from now on are signed again (");
        LogSignaturePlaces();
        TW(&g_line, L" are the program's own code again)");
    } else {
        TW(&g_line, VAR_SIGNATURES L" = 0: the files saved from now on get no signature (");
        LogSignaturePlaces();
        TW(&g_line, L" are 90 90 90 90 90, 90 90 and 90 90 90 90 90)");
    }
    LogText(g_line.buf);
}

static DWORD WINAPI SignatureWatch(void *unused)
{
    (void)unused;
    for (;;) {
        Sleep(SIG_POLL_MS);
        SyncSignatures();
    }
}

static void StartSignatureWatch(void)
{
    HANDLE h;
    if (!g_sigActive || g_sigThread) return;
    g_sigThread = 1;
    h = CreateThread(0, 0x10000, SignatureWatch, 0, 0, 0);
    if (h) {
        CloseHandle(h);
        return;
    }
    g_sigActive = 0;
    LogText(VAR_SIGNATURES L": its thread could not be started; it does nothing");
}

/* Replaces "call RegisterDeclarations" in the Core module initializer. */
static void Hook_CoreDeclarations(const u64 *table)
{
    PFN_RegisterDeclarations registerDeclarations =
        (PFN_RegisterDeclarations)(g_exe + g_build->rvaRegisterDeclarations);

    registerDeclarations(table);              /* what the program did */

    if (!g_cvarsRegistered) {
        g_cvarsRegistered = 1;
        registerDeclarations(g_table);
        registerDeclarations(g_fnTable);
        LogDeclared(0);
        StartSignatureWatch();
    }
}

/* Replaces "call RegisterDeclarations" of the game declarations that declare the type
   DecapitatorGripMode: the variables of that type are declared right after it. */
static void Hook_DgmDeclarations(const u64 *table)
{
    PFN_RegisterDeclarations registerDeclarations =
        (PFN_RegisterDeclarations)(g_exe + g_build->rvaRegisterDeclarations);

    registerDeclarations(table);              /* what the program did */

    if (!g_lateRegistered) {
        g_lateRegistered = 1;
        if (g_lateTable[0] != DECL_END) {
            registerDeclarations(g_lateTable);
            LogDeclared(1);
        }
    }
}

/* Replaces "call RegisterDeclarations" of the program's testing functions (tstStartTesting...), which
   it declares with the flags 0: neither the console nor a script can call them. Once the program has
   registered them, tstReportSuccess and tstReportFailure (k_tstNames; found by the name in its record) get
   the flags of the program's console functions. tstStartTesting and tstStopTesting are left as they are:
   they did not work as one would expect from the console. */
static void Hook_TestDeclarations(const u64 *table)
{
    PFN_RegisterDeclarations registerDeclarations =
        (PFN_RegisterDeclarations)(g_exe + g_build->rvaRegisterDeclarations);
    PFN_FindSymbol findSymbol = (PFN_FindSymbol)(g_exe + g_build->rvaFindSymbol);
    int k, n = 0;

    registerDeclarations(table);              /* what the program did */

    if (g_testingDone || table != (const u64 *)(g_exe + g_build->rvaTstTable)) return;
    g_testingDone = 1;
    TReset(&g_line);
    for (k = 0; k < NUM_TST_FUNCTIONS; k++) {
        const char *name = (const char *)table[g_build->tstName[k]];
        u64 fn = table[g_build->tstName[k] + 2];
        void *sym = findSymbol(name);
        TW(&g_line, k ? L", " : L"console functions: ");
        TA(&g_line, name);
        TW(&g_line, L"()");
        if (!sym || SYMBOL_ADDRESS(sym) != fn) {
            TW(&g_line, L" (not found, left as it is)");
            continue;
        }
        if ((SYMBOL_FLAGS(sym) & CONSOLE_FN_FLAGS) == 0) {
            SYMBOL_FLAGS(sym) |= CONSOLE_FN_FLAGS;
            n++;
        }
        TW(&g_line, L" at ");
        THex(&g_line, fn);
    }
    TW(&g_line, L" (the program's own, declared with the flags 0: ");
    TDec(&g_line, (u64)n);
    TW(&g_line, L" given the console flags 0x10002)");
    LogText(g_line.buf);
}

/* ------------------------------------------------------------------------- */
/* 4: codename mode (editor)                                                  */
/* ------------------------------------------------------------------------- */

/* Replaces the calls of the developer-flag getter where enum and flags values get their names. */
static int DevFlagForNames(void)
{
    int v = *(const volatile int *)(g_exe + g_build->rvaDevFlag);
    return v ? v : (g_codeNames ? 1 : 0);
}

/* a name id that is a name: not NULL, not the program's empty string, not "" */
static int IsName(u64 id)
{
    return id && id != (u64)EXE_STR(STR_EMPTY) && *(const volatile char *)id;
}

/* The program's display-name getter of metadata members jumps here (its own code: "mov rcx,[rcx+18h] ;
   jmp IdToString"). While code names are on, a member that has a code name other than its display id
   gives its code name - also a member without a display name, which the editor hides and which so
   becomes visible - except during a walk of a whole object tree, where a member without a display
   name keeps it (none: not a child, not matched). Otherwise the display name, as the program does.
   The metadata itself is never changed: the engine identifies some members by their display names. */
static const char *MemberDisplayName(const u8 *member)
{
    u64 id = MEMBER_DISPLAY(member);
    if (g_codeNames) {
        u64 code = MEMBER_CODE(member);
        if (IsName(code) && code != id && (IsName(id) || g_walkDepth <= 0))
            id = code;
    }
    return ((PFN_IdToString)(g_exe + g_build->rvaIdToString))(id);
}

/* Command callback: 1 = handled. */
static int Cmd_CodeNames(void *unused)
{
    (void)unused;
    g_codeNames = !g_codeNames;
    LogText(g_codeNames
            ? L"Code name ON: metadata members shown by their code names (through the program's display-name getter; "
              L"the metadata is not changed), the members the editor hides too, enum and flags values and the "
              L"Rendering menu's console variables too"
            : L"Code name OFF: display names again");
    return 1;
}

/* Walks of whole object trees through the child lists (the search box of the preferences dialog, the
   property tree filter, the resources a file holds, the row of a value): while one runs, the members
   the editor hides have no name again. Calls nest (counted); a call at or above the stack address of
   the outermost one cannot be nested in it, so a count left by an exception thrown through these
   calls is dropped there. */
static void WalkEnter(u64 frame)
{
    if (g_walkDepth > 0 && frame >= g_walkOuterFrame) g_walkDepth = 0;
    if (g_walkDepth++ == 0) g_walkOuterFrame = frame;
}

static void WalkLeave(void)
{
    if (g_walkDepth > 0) g_walkDepth--;
}

#define WALK(call)                                              \
    do {                                                        \
        u64 r_;                                                 \
        WalkEnter((u64)__builtin_frame_address(0));             \
        r_ = (call);                                            \
        WalkLeave();                                            \
        return r_;                                              \
    } while (0)

/* The search box of the preferences dialog: the search of one section (its name, then the property
   search of its object): SearchSection(section, text). */
static u64 Hook_SearchSection(u64 a, u64 b)
{
    WALK(((PFN_Pass2)(g_exe + g_build->rvaSearchSection))(a, b));
}

/* The search box: the tree under a result (every node below it): SearchResults(result, parent item,
   tree, item). */
static u64 Hook_SearchResults(u64 a, u64 b, u64 c, u64 d)
{
    WALK(((PFN_Pass4)(g_exe + g_build->rvaSearchResults))(a, b, c, d));
}

/* The property tree filter: does the row's node or anything under it match? FilterMatch(node, text). */
static u64 Hook_FilterMatch(u64 a, u64 b)
{
    WALK(((PFN_Pass2)(g_exe + g_build->rvaFilterMatch))(a, b));
}

/* The file browser: the resources a file holds, from the nodes under a node (6 arguments). */
static u64 Hook_LocalChildren(u64 a, u64 b, u64 c, u64 d, u64 e, u64 f)
{
    WALK(((PFN_Pass6)(g_exe + g_build->rvaLocalChildren))(a, b, c, d, e, f));
}

/* Message.PleaseShowNode: the node of a value under a node. FindNode(node, value). */
static u64 Hook_FindNode(u64 a, u64 b)
{
    WALK(((PFN_Pass2)(g_exe + g_build->rvaFindNode))(a, b));
}

/* Replaces "call GetGlobalCommandHandler" in the editor's startup, right before it
   registers its own tool commands (Free resource stock, ...) in that handler. */
static u64 Hook_EditorGlobalCommands(u64 a, u64 b, u64 c, u64 d)
{
    u64 handler = ((PFN_Pass4)(g_exe + g_build->rvaGetGlobalCmdHandler))(a, b, c, d);
    if (handler && !g_commandAdded) {
        g_commandAdded = 1;
        ((PFN_RegisterCommand)(g_exe + g_build->rvaRegisterCommand))(
            (void *)handler, EXE_STR(STR_CODENAME), EXE_STR(STR_CODENAME), Cmd_CodeNames, 0, 0);
        ((PFN_RegisterShortcut)(g_exe + g_build->rvaRegisterShortcut))(
            (void *)handler, EXE_STR(STR_CODENAME), EXE_STR(STR_EMPTY), KEY_CTRL_SHIFT_ALT_C, CAE_KEYPRESS, 0);
        LogText(L"command \"Code name\" registered in CommandHandler.Global with the shortcut Ctrl+Shift+Alt+C");
    }
    return handler;
}

/* ------------------------------------------------------------------------- */
/* 3: the world saving (editor)                                               */
/* ------------------------------------------------------------------------- */

/* The code the 9 bytes of the world saving jump to: the original "test edi,edi ; je skip ;
   lea rdx,[rsp+30h]", with the je also taken while res_bSaveInTextFormat is not 0. */
static void BuildTextSaveStub(u8 *p)
{
    u8 *site = g_exe + g_build->rvaTEXT_SAVE;
    u64 var = (u64)(g_exe + CVAR_RVA(CVAR_TEXT_SAVE));
    static const u8 code[] = {
        0x85, 0xFF,                         /*  0: test edi,edi                          */
        0x74, 0x24,                         /*  2: je   40                               */
        0x50,                               /*  4: push rax                              */
        0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, /*  5: mov  rax,&res_bSaveInTextFormat        */
        0x83, 0x38, 0x00,                   /* 15: cmp  dword ptr [rax],0                 */
        0x58,                               /* 18: pop  rax                               */
        0x75, 0x13,                         /* 19: jne  40                                */
        0x48, 0x8D, 0x54, 0x24, 0x30,       /* 21: lea  rdx,[rsp+30h]                     */
        0xFF, 0x25, 0, 0, 0, 0,             /* 26: jmp  [rip] -> site + 9                 */
        0, 0, 0, 0, 0, 0, 0, 0,             /* 32                                         */
        0xFF, 0x25, 0, 0, 0, 0,             /* 40: jmp  [rip] -> the je target            */
        0, 0, 0, 0, 0, 0, 0, 0              /* 46                                         */
    };
    memcpy(p, code, sizeof(code));
    *(u64 *)(p + 7) = var;
    *(u64 *)(p + 32) = (u64)(site + TEXT_SAVE_LEN);
    *(u64 *)(p + 46) = (u64)(g_exe + g_build->rvaTextSaveSkip);
}

/* ------------------------------------------------------------------------- */
/* Installing                                                                 */
/* ------------------------------------------------------------------------- */

static int ProgramHasStarted(void)
{
    wchar_t v[8];
    if (GetEnvironmentVariableW(L"SAM2017_ASI_WINDOW", v, 8)) return 0;     /* msimg32.dll loader */
    /* any other loader: before the C runtime starts the /GS cookie still has its default */
    return *(volatile u64 *)(g_exe + g_build->rvaSECURITY_COOKIE) != SECURITY_COOKIE_DEFAULT;
}

static int IsOurStub(const u8 *p)
{
    const u8 *block = (const u8 *)((u64)p & ~0xFFFFULL);
    return IsReadable(block, 0x40) && *(const u32 *)block == STUB_MAGIC &&
           StrEqA((const char *)block + 8, MOD_NAME_A);
}

/* a copy of this plugin already applied in this process: its stub block (STUB_MAGIC and its name, at the start of a
   64 KB allocation within 2 GB of the program, where AllocNearProgram puts it) */
static int OurBlockNearProgram(void)
{
    u64 a = (u64)g_exe > 0x80010000ULL ? (u64)g_exe - 0x80000000ULL : 0x10000, end = (u64)g_exe + 0x80000000ULL;
    const u8 *nt = g_exe + *(const u32 *)(g_exe + 0x3C);
    u64 imageEnd = (u64)g_exe + *(const u32 *)(nt + 24 + 56);
    MEMORY_BASIC_INFORMATION mbi;
    while (a < end) {
        if (a >= (u64)g_exe && a < imageEnd) { a = imageEnd; continue; }
        if (!VirtualQuery((void *)a, &mbi, sizeof(mbi)) || !mbi.RegionSize) break;
        if (mbi.State == MEM_COMMIT && mbi.BaseAddress == mbi.AllocationBase && !((u64)mbi.BaseAddress & 0xFFFF) &&
            IsOurStub((const u8 *)mbi.BaseAddress))
            return 1;
        a = (u64)mbi.BaseAddress + mbi.RegionSize;
    }
    return 0;
}

static void WriteJumpStub(u8 *at, void *target)
{
    /* jmp qword ptr [rip+0] ; dq target */
    at[0] = 0xFF; at[1] = 0x25; at[2] = 0; at[3] = 0; at[4] = 0; at[5] = 0;
    *(u64 *)(at + 6) = (u64)target;
}

static int WriteCode(u8 *at, const u8 *bytes, size_t n, DWORD *err)
{
    DWORD old, tmp;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) { *err = GetLastError(); return 0; }
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return 1;
}

/* the 5 bytes "call|jmp rel32 newTarget" for the instruction at site */
static int Rel32To(u8 *out, u8 opcode, const u8 *site, const u8 *newTarget)
{
    s64 rel = (s64)(newTarget - (site + 5));
    if (rel != (s64)(int)rel) return 0;
    out[0] = opcode;
    *(u32 *)(out + 1) = (u32)(int)rel;
    return 1;
}

static void RestoreVarPages(const DWORD *oldProt, unsigned n)
{
    unsigned j;
    DWORD tmp;
    for (j = 0; j < n; j++)
        if (oldProt[j]) VirtualProtect(g_exe + CVAR_RVA(j), 4, oldProt[j], &tmp);
}

/* The display-name getter as the program has it: mov rcx,[rcx+18h] ; jmp IdToString */
static void NameGetterOrig(u8 *o)
{
    const u8 *g = g_exe + g_build->rvaMemberNameGetter;
    s64 rel = (s64)(g_exe + g_build->rvaIdToString) - (s64)(g + NAME_GETTER_LEN);
    o[0] = 0x48; o[1] = 0x8B; o[2] = 0x49; o[3] = 0x18; o[4] = 0xE9;
    o[5] = (u8)rel; o[6] = (u8)(rel >> 8); o[7] = (u8)(rel >> 16); o[8] = (u8)(rel >> 24);
}

static void Incompatible(const wchar_t *what, const char *name)
{
    static Text reason;
    TReset(&reason);
    TW(&reason, L"This version of the program is not compatible with it: ");
    TW(&reason, what);
    if (name) { TW(&reason, L" ("); TA(&reason, name); TW(&reason, L")"); }
    TW(&reason, L". The program may have been updated; the plugin needs an update for it.");
    NotApplied(reason.buf);
}

/* the original bytes of a call at site to target */
static void CallBytes(u8 *o, u8 opcode, u64 site, u64 target)
{
    s64 rel = (s64)target - (s64)(site + 5);
    o[0] = opcode;
    o[1] = (u8)rel; o[2] = (u8)(rel >> 8); o[3] = (u8)(rel >> 16); o[4] = (u8)(rel >> 24);
}

/* Finds what it uses in the running program (the set of places of the editor or the game, places.h) and fills
   g_rt. 0 after the message (a place not found: then nothing is changed). */
static int Resolve(int program)
{
    unsigned int *field[NUM_FIELDS] = FIELD_PTRS(&g_rt);
    const char *bad = 0;
    unsigned int many = 0, i;
    const u8 *nt = g_exe + *(const u32 *)(g_exe + 0x3C);

    g_places = program == SIG_PROGRAM_EDITOR ? &g_edPlaces : &g_gmPlaces;
    g_rt.sizeOfImage = *(const u32 *)(nt + 24 + 56);
    if (!sig_image_init(g_exe)) { NotApplied(L"Its code could not be read."); return 0; }
    if (!sig_find_places(g_places->set, g_place, &bad, &many)) {
        Incompatible(many ? L"a place it uses was found more than once" : L"a place it uses was not found", bad);
        return 0;
    }
#define PLACE_RVA(ix) ((ix) >= 0 && g_place[ix] ? (unsigned int)(g_place[ix] - (u64)g_exe) : 0u)
    for (i = 0; i < NUM_FIELDS; i++) *field[i] = PLACE_RVA(g_places->field[i]);
    /* the redirected calls: what they must be now (a call of their target) */
    for (i = 0; i < NUM_SITES; i++) {
        g_rt.sites[i].rva = PLACE_RVA(g_places->site[i]);
        if (g_rt.sites[i].rva)
            CallBytes(g_rt.sites[i].orig, 0xE8, (u64)g_exe + g_rt.sites[i].rva, g_place[g_places->siteTarget[i]]);
    }
    /* the signature places (the editor): call SigWrite ; jne +37h ; call SigWrite */
    g_rt.sig = 0;
    if (g_places->sig[0] >= 0) {
        for (i = 0; i < NUM_SIG_SITES; i++) {
            SigSite *ss = &g_rt.sigSites[i];
            ss->rva = PLACE_RVA(g_places->sig[i]);
            ss->len = k_sigLen[i];
            if (ss->len == 5) CallBytes(ss->orig, 0xE8, (u64)g_exe + ss->rva, (u64)g_exe + g_rt.rvaSigWrite);
            else { ss->orig[0] = 0x75; ss->orig[1] = 0x37; }
        }
        g_rt.sig = g_rt.sigSites;
    }
    /* the strings: the program's own, or the plugin's copy */
    for (i = 0; i < NUM_STRINGS; i++)
        g_rt.str[i] = g_places->str[i] >= 0 ? (const char *)g_place[g_places->str[i]] : k_str[i];
    /* the console variables: those the program has and does not declare itself */
    for (i = 0; i < NUM_CVARS_EXE; i++) {
        g_rt.rvaCvar[i] = PLACE_RVA(g_places->cvar[i]);
        if (g_rt.rvaCvar[i] && meta_record(DECL_SYMBOL, 0, g_cvars[i].name, 0)) g_rt.rvaCvar[i] = 0;
    }
    /* the security cookie, from the load configuration */
    {
        u32 lc = *(const u32 *)(nt + 24 + 112 + 10 * 8), lcs = *(const u32 *)(nt + 24 + 112 + 10 * 8 + 4);
        u64 cookie = lc && lcs >= 0x60 ? *(const u64 *)(g_exe + lc + 0x58) : 0;
        g_rt.rvaSECURITY_COOKIE = cookie > (u64)g_exe && cookie < (u64)g_exe + g_rt.sizeOfImage ? (u32)(cookie - (u64)g_exe) : 0;
        if (!g_rt.rvaSECURITY_COOKIE) { Incompatible(L"its security cookie was not found", 0); return 0; }
    }
    /* the world saving: the je's target (when its code is the original) */
    g_rt.rvaTextSaveSkip = 0;
    if (g_rt.rvaTEXT_SAVE) {
        const u8 *t = g_exe + g_rt.rvaTEXT_SAVE;
        if (t[2] == 0x74) g_rt.rvaTextSaveSkip = g_rt.rvaTEXT_SAVE + 4 + (u32)(int)(signed char)t[3];
    }
    /* the testing functions it makes console functions: their records in the program's testing table */
    for (i = 0; i < NUM_TST_FUNCTIONS; i++) {
        const MetaQ *rec = meta_record(DECL_SYMBOL, 0, k_tstNames[i], 0);
        const MetaQ *table = (const MetaQ *)(g_exe + g_rt.rvaTstTable), *st, *en;
        const unsigned char *site;
        if (!rec || !g_rt.rvaTstTable || !meta_stream_of(rec, &st, &en, &site) || st != table || rec[3] == 0) {
            Incompatible(L"the testing functions are declared differently", k_tstNames[i]);
            return 0;
        }
        g_rt.tstName[i] = (unsigned short)(rec - table + 1);
    }
#undef PLACE_RVA
    return 1;
}

static void Install(void)
{
    static wchar_t envBuf[8];
    static Text reason;
    void *hookFns[NUM_SITES];
    DWORD err = 0, oldProt[NUM_CVARS];
    unsigned i, j, nSites = 0, nVars = 0;

    hookFns[SITE_CORE_DECLARATIONS] = (void *)Hook_CoreDeclarations;
    hookFns[SITE_EDITOR_COMMANDS]   = (void *)Hook_EditorGlobalCommands;
    for (i = 0; i < NUM_DEVFLAG_SITES; i++) hookFns[SITE_DEVFLAG_1 + i] = (void *)DevFlagForNames;
    hookFns[SITE_REN_MENU]          = (void *)DevFlagForNames;
    hookFns[SITE_DGM_DECLARATIONS]  = (void *)Hook_DgmDeclarations;
    hookFns[SITE_TEST_DECLARATIONS] = (void *)Hook_TestDeclarations;
    hookFns[SITE_SEARCH_SECTION]    = (void *)Hook_SearchSection;
    hookFns[SITE_SEARCH_RESULTS]    = (void *)Hook_SearchResults;
    hookFns[SITE_FILTER_MATCH]      = (void *)Hook_FilterMatch;
    hookFns[SITE_LOCAL_CHILDREN]    = (void *)Hook_LocalChildren;
    hookFns[SITE_FIND_NODE]         = (void *)Hook_FindNode;

    /* one copy per process */
    if (GetEnvironmentVariableW(APPLIED_ENV_VAR, envBuf, 8)) {
        LogText(L"already applied by another copy of this plugin, skipped");
        return;
    }

    if (ProgramHasStarted()) {
        NotApplied(L"It was loaded after the program had started, too late for its changes. "
                   L"Install the msimg32.dll loader that comes with it (copy msimg32.dll - or winmm.dll - "
                   L"next to the exe, with this plugin in the plugins folder), or use an ASI loader that "
                   L"loads plugins before the program starts.");
        return;
    }

    /* the code it redirects must be untouched (checked first: a copy that already redirected it
       changed the bytes around it too) */
    for (i = 0; i <= NUM_SITES + 1; i++) {
        u8 *site, getterOrig[NAME_GETTER_LEN];
        int same = 1;
        if (i < NUM_SITES) {
            if (!SITE_PRESENT(i)) continue;              /* the game: no editor command handler */
            site = g_exe + g_build->sites[i].rva;
            for (j = 0; j < 5; j++) if (site[j] != g_build->sites[i].orig[j]) same = 0;
            if (same) continue;
            if (site[0] == 0xE8 && IsOurStub(Rel32Target(site))) {
                LogText(L"already applied by another copy of this plugin, skipped");
                return;
            }
        } else if (i == NUM_SITES) {
            if (!HAS_TEXT_SAVE) continue;
            site = g_exe + g_build->rvaTEXT_SAVE;
            for (j = 0; j < TEXT_SAVE_LEN; j++) if (site[j] != k_textSaveOrig[j]) same = 0;
            if (same) continue;
            if (site[0] == 0xE9 && IsOurStub(Rel32Target(site))) {
                LogText(L"already applied by another copy of this plugin, skipped");
                return;
            }
        } else {
            if (!HAS_NAME_GETTER) continue;
            site = g_exe + g_build->rvaMemberNameGetter;
            NameGetterOrig(getterOrig);
            for (j = 0; j < NAME_GETTER_LEN; j++) if (site[j] != getterOrig[j]) same = 0;
            if (same) continue;
            if (site[0] == 0xE9 && IsOurStub(Rel32Target(site))) {
                LogText(L"already applied by another copy of this plugin, skipped");
                return;
            }
        }
        TReset(&reason);
        TW(&reason, L"The program code it changes was already changed by something else (at ");
        THex(&reason, (u64)site);
        TW(&reason, L"). Another mod, or the same mod in another form, may be installed.");
        NotApplied(reason.buf);
        return;
    }

    /* the code this plugin calls, changes or relies on: the same as in the builds it was made from (the hashes of
       those functions, with the addresses that differ between builds left out) */
    {
        const SigCheck *bad = 0;
        unsigned long long h = 0;
        if (!sig_run_checks(g_places->set, g_place, &bad, &h)) {
            Incompatible(L"the program code it relies on is different", bad->what);
            TReset(&g_line);
            TW(&g_line, L"  (the function at ");
            THex(&g_line, g_place[bad->sym] + (s64)bad->alt[0].off);
            TW(&g_line, L", hash ");
            THex(&g_line, h);
            TW(&g_line, L")");
            LogText(g_line.buf);
            return;
        }
    }

    /* variables in a read-only section (res_bSaveInTextFormat is in .rdata) get a writable page */
    for (i = 0; i < (unsigned)NUM_CVARS; i++) {
        MEMORY_BASIC_INFORMATION mbi;
        u8 *var = g_exe + CVAR_RVA(i);
        oldProt[i] = 0;
        if (!CVAR_PRESENT(i)) continue;
        if (!VirtualQuery(var, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) {
            RestoreVarPages(oldProt, i);
            TReset(&reason);
            TW(&reason, L"Internal error: variable at ");
            THex(&reason, (u64)var);
            TW(&reason, L" out of range.");
            NotApplied(reason.buf);
            return;
        }
        if (mbi.Protect & PROT_WRITABLE)
            continue;
        if (!VirtualProtect(var, 4, PAGE_READWRITE, &oldProt[i])) {
            err = GetLastError();
            oldProt[i] = 0;
            RestoreVarPages(oldProt, i);
            TReset(&reason);
            TW(&reason, L"VirtualProtect on the program failed (error ");
            TDec(&reason, err);
            TW(&reason, L").");
            NotApplied(reason.buf);
            return;
        }
    }

    /* asi_ns_bSignatures: only where the three places are the program's own code */
    g_sigActive = 0;
    if (HAS_SIGNATURES) {
        int same = 1;
        for (i = 0; i < NUM_SIG_SITES && same; i++) {
            const SigSite *ss = &g_build->sig[i];
            if (!IsReadable(g_exe + ss->rva, ss->len)) same = 0;
            for (j = 0; same && j < ss->len; j++) if (g_exe[ss->rva + j] != ss->orig[j]) same = 0;
            if (!same) {
                TReset(&g_line);
                TW(&g_line, VAR_SIGNATURES L" not added: the program code at ");
                THex(&g_line, (u64)(g_exe + ss->rva));
                TW(&g_line, L" is not the original (another mod, or a change made to the exe, may have changed it)");
                LogText(g_line.buf);
            }
        }
        g_sigActive = same;
    }

    BuildDeclarationTables();

    /* jump stubs within reach of the patched code */
    g_stub = AllocNearProgram();
    if (!g_stub) {
        RestoreVarPages(oldProt, NUM_CVARS);
        NotApplied(L"Could not reserve memory near the program code.");
        return;
    }
    *(u32 *)g_stub = STUB_MAGIC;
    *(u32 *)(g_stub + 4) = STUB_VERSION;
    memcpy(g_stub + 8, MOD_NAME_A, sizeof(MOD_NAME_A));
    for (i = 0; i < NUM_SITES; i++) WriteJumpStub(g_stub + STUB_SITES + 0x10 * i, hookFns[i]);
    if (HAS_TEXT_SAVE) BuildTextSaveStub(g_stub + STUB_TEXT_SAVE);
    if (HAS_NAME_GETTER) WriteJumpStub(g_stub + STUB_NAME_GETTER, (void *)MemberDisplayName);
    {
        DWORD old;
        if (!VirtualProtect(g_stub, 0x1000, PAGE_EXECUTE_READ, &old)) {
            err = GetLastError();
            VirtualFree(g_stub, 0, MEM_RELEASE);
            g_stub = 0;
            RestoreVarPages(oldProt, NUM_CVARS);
            TReset(&reason);
            TW(&reason, L"VirtualProtect failed (error ");
            TDec(&reason, err);
            TW(&reason, L").");
            NotApplied(reason.buf);
            return;
        }
        FlushInstructionCache(GetCurrentProcess(), g_stub, 0x1000);
    }

    /* redirect the calls, then the world saving, then the display-name getter */
    for (i = 0; i <= NUM_SITES + 1; i++) {
        u8 code[TEXT_SAVE_LEN], *site;
        size_t n;
        int ok;
        if (i < NUM_SITES) {
            if (!SITE_PRESENT(i)) continue;
            site = g_exe + g_build->sites[i].rva;
            ok = Rel32To(code, 0xE8, site, g_stub + STUB_SITES + 0x10 * i);
            n = 5;
        } else if (i == NUM_SITES) {
            if (!HAS_TEXT_SAVE) continue;
            site = g_exe + g_build->rvaTEXT_SAVE;
            ok = Rel32To(code, 0xE9, site, g_stub + STUB_TEXT_SAVE);
            for (j = 5; j < TEXT_SAVE_LEN; j++) code[j] = 0xCC;       /* never reached */
            n = TEXT_SAVE_LEN;
        } else {
            if (!HAS_NAME_GETTER) continue;
            site = g_exe + g_build->rvaMemberNameGetter;
            ok = Rel32To(code, 0xE9, site, g_stub + STUB_NAME_GETTER);
            for (j = 5; j < NAME_GETTER_LEN; j++) code[j] = 0xCC;     /* never reached */
            n = NAME_GETTER_LEN;
        }
        err = 0;
        if (!ok || !WriteCode(site, code, n, &err)) {
            for (j = 0; j < i && j < NUM_SITES; j++)
                if (SITE_PRESENT(j)) WriteCode(g_exe + g_build->sites[j].rva, g_build->sites[j].orig, 5, &err);
            if (i > NUM_SITES && HAS_TEXT_SAVE)
                WriteCode(g_exe + g_build->rvaTEXT_SAVE, k_textSaveOrig, TEXT_SAVE_LEN, &err);
            RestoreVarPages(oldProt, NUM_CVARS);
            VirtualFree(g_stub, 0, MEM_RELEASE);
            g_stub = 0;
            TReset(&reason);
            if (ok) {
                TW(&reason, L"VirtualProtect on the program failed (error ");
                TDec(&reason, err);
                TW(&reason, L").");
            } else {
                TW(&reason, L"Internal error: code at ");
                THex(&reason, (u64)site);
                TW(&reason, L" out of range.");
            }
            NotApplied(reason.buf);
            return;
        }
        if (i < NUM_SITES) nSites++;
    }

    /* the hooks live in this DLL: never let it be unloaded */
    {
        HMODULE pinned;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                           (const wchar_t *)(void *)Install, &pinned);
    }
    SetEnvironmentVariableW(APPLIED_ENV_VAR, L"1");

    TReset(&g_line);
    TW(&g_line, L"applied to ");
    TW(&g_line, g_exeFile);
    TW(&g_line, L" (");
    TDec(&g_line, nSites);
    TW(&g_line, L" call redirect(s)");
    if (HAS_NAME_GETTER) TW(&g_line, L", the display-name getter");
    if (HAS_TEXT_SAVE) TW(&g_line, L" and the world saving");
    TW(&g_line, L", stubs at ");
    THex(&g_line, (u64)g_stub);
    TW(&g_line, L"): adds");
    for (i = 0; i < (unsigned)NUM_CVARS; i++) {
        if (!CVAR_PRESENT(i)) continue;
        TW(&g_line, nVars++ ? L", " : L" ");
        TA(&g_line, g_cvars[i].name);
        if (oldProt[i]) TW(&g_line, L" (page made writable)");
    }
    TW(&g_line, L", " FN_DUMP_ATLASES L"(), " FN_SDB_DEBUG_BREAK L"() for scripts, the console functions tstReportSuccess() "
                L"and tstReportFailure()");
    if (HAS_COMMAND) TW(&g_line, L" and the command \"Code name\" (Ctrl+Shift+Alt+C)");
    if (g_sigActive) {
        TW(&g_line, L"; and its own variable " VAR_SIGNATURES L" (1; 0 turns off the writing of the signature at ");
        LogSignaturePlaces();
        TW(&g_line, L")");
    }
    LogText(g_line.buf);
}

/* ------------------------------------------------------------------------- */
/* Entry point                                                                */
/* ------------------------------------------------------------------------- */

BOOL WINAPI DllMain(HMODULE hinst, DWORD reason, void *reserved)
{
    (void)reserved;

    if (reason != DLL_PROCESS_ATTACH) return 1;
    g_self = hinst;
    DisableThreadLibraryCalls(hinst);

    g_exe = (u8 *)GetModuleHandleW(0);
    if (!GetModuleFileNameW(0, g_exePath, 1024)) g_exePath[0] = 0;
    if (!GetModuleFileNameW(hinst, g_selfPath, 1024)) {
        const wchar_t *def = L"Sam2017_MoreConsoleCommandsSED.asi";
        unsigned k = 0;
        while (def[k]) { g_selfPath[k] = def[k]; k++; }
        g_selfPath[k] = 0;
    }
    g_exeFile = FileNamePart(g_exePath);
    g_selfFile = FileNamePart(g_selfPath);
    BuildLogPath();

    {
        int program = sig_program();
        if (program == SIG_PROGRAM_EDITOR || program == SIG_PROGRAM_GAME) {
            static wchar_t envBuf[8];
            /* one copy per process (before it looks for its places: a copy that applied changed some of them) */
            if (GetEnvironmentVariableW(APPLIED_ENV_VAR, envBuf, 8) || OurBlockNearProgram()) {
                LogText(L"already applied by another copy of this plugin, skipped");
                return 1;
            }
            if (Resolve(program)) Install();
            return 1;
        }
    }

    /* another program loading the same plugins folder */
    TReset(&g_line);
    TW(&g_line, L"nothing to do: ");
    TW(&g_line, g_exeFile);
    TW(&g_line, L" is neither Sam2017_SeriousEditor.exe nor Sam2017_Unrestricted.exe");
    LogText(g_line.buf);
    return 1;
}
