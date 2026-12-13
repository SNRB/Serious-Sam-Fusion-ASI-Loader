/*
 * Sam2017_EditorToolsQOLpatches.asi
 * ---------------------------------
 * ASI plugin for Serious Editor of Serious Sam Fusion 2017 (Sam2017_SeriousEditor.exe): quality-of-life changes for
 * the editor.  Two of them, each found, checked and applied on its own:
 *
 * 1. Skeleton editor, "Reparent" (Tool.SetBoneParent, Shift+S) and "Reparent in place"
 *    (Tool.SetBoneParentInPlace, Shift+Alt+S): with several bones selected, the editor asks for the
 *    new parent of the first one only ("Choose new parent for '<bone>' bone") and changes only that
 *    bone.  With this plugin the new parent goes to every selected bone, in one undo step.
 *
 * 2. GUI border colours: the editor draws the borders of its panels, tabs, buttons, menus... with
 *    colours fixed in its code (for instance "Borders.DocumentPanel", the light and dark lines
 *    around a docked panel).  The plugin lets them be changed in Preferences, section
 *    "Skins/Custom/Borders", the same way as the GUI colours of "Skins/Custom/Colors", and keeps
 *    them in their own file, Sam2017_EditorToolsQOLpatches.prefs, next to EngineGUI.prefs: the
 *    editor's own files never get anything it would not know.
 *
 * (The addresses below are those of the 7 June 2019 build. The 2026 builds have the same code at other
 * addresses, e.g. Reparent at 0x141A2ED70 (19 November) and 0x141A2F3B0 (27 November). The plugin does not
 * know builds: it finds what each change uses in the running editor - places.h, a set of places for each
 * change, made by tools/gen_sigs.py from the editors of 7 June 2019, 19 November 2026 and 27 November 2026
 * (tools/gen_expect.py holds their analysis): each place by a pattern of the code around it, or read from
 * code near a place found before; and every function the change calls, changes or relies on must be the
 * same code as in one of those builds (the hash of the whole function, with the addresses that differ
 * between builds left out). Otherwise that change is not made, and a message box says that this version
 * of the editor is not compatible with it.)
 *
 * 1. Both tools run the same function in this build, 0x1419EE000 (the "in place" argument it gets
 * is not used): it takes the first bone of the selection (0x1419D9DB0), asks for the parent name
 * (0x141673DB0, with the hint list "HintList.Bones"), then in one undo step sets the bone's parent
 * name (0x1419D2780) and gives it the placement relative to its new parent that keeps it where it
 * is in the model (its placement in the model 0x1419F5630 before, the parent's after, then
 * 0x1419D27A0), and rebuilds the skeleton tree (0x1419EC460 / 0x1419EC2A0).
 *
 * The plugin points slot 30 of the two tools' vtables (the slot the editor's tool activation
 * runs) to its own function.  With one bone selected (or none) that calls the editor's function
 * unchanged.  With several it does the same as the editor for each of them, in one undo step
 * "Reparent bones", after one dialog that names them:
 *   - a selected bone that is itself the new parent keeps its parent;
 *   - so does a selected bone that the new parent hangs below (it would make a loop);
 *   - an empty name makes the bones roots, as the editor does for one bone; a name no bone of
 *     their LOD has is set as their parent name the same way (they then have no parent bone);
 *   - the console says what was done.
 * Nothing about the skeleton format changes: the bones get the parent names and placements the
 * editor itself would give them one at a time.
 *
 * 2. A border is four lists of line colours (left, top, right, bottom; line 1 is the outermost),
 * made by RegisterBorder (0x141655EF0) and filled by AddBorderColor (0x141655590, one line on one
 * side) or AddBorderColor4 (0x1416556F0, one line on each side) when the GUI starts; the drawing
 * (0x1416558A0) reads them each time.  The GUI colours are a CGuiColorPreferences (groups of named
 * colours, each with its value and its default), the object of the preference section
 * "Skins/Custom/Colors" of the module "EngineGUI" (RegisterPrefSection 0x1416362E0, called by the
 * GUI colours service at 0x14167E671).  The preferences keep each module in "<folder><module>.prefs",
 * read when the module's first section is registered and written by the editor with the others.
 *   - Right after the editor registers "Skins/Custom/Colors", the plugin registers its section
 *     "Skins/Custom/Borders" in its own module "Sam2017_EditorToolsQOLpatches", with the same
 *     create function: a CGuiColorPreferences, shown and edited by the editor as its colours are.
 *   - RegisterBorder, AddBorderColor and AddBorderColor4 are hooked at their first instruction:
 *     every line added gets an entry in that object (group = the border's name, colour
 *     "<border>.<Left|Top|Right|Bottom>.<n>", default = the editor's colour; RegisterColorInHolder
 *     0x14167E130, as the editor registers its colours: a saved value is kept), and the line gets
 *     the entry's colour.
 *   - CGuiColorPreferences::mdPostChange (0x14167D940, run when a colour is changed in Preferences)
 *     is hooked, and the object gets a copy of its vtable whose "set defaults" (the Default button)
 *     calls the editor's: after either, the lines get the entries' colours again.
 *
 * It finds and checks the code and data each change relies on, never makes a change whose check fails, and writes what it did to <exe name>.asi.log next to the program.  The reparent fix
 * can be applied at any time (the slots are read whenever a tool starts); the border colours need
 * the plugin loaded before the editor sets up its GUI (as the loader does).  Built freestanding
 * (no C runtime).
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
DLLIMPORT BOOL    WINAPI VirtualProtect(void *, size_t, DWORD, DWORD *);
DLLIMPORT size_t  WINAPI VirtualQuery(const void *, MEMORY_BASIC_INFORMATION *, size_t);
DLLIMPORT DWORD   WINAPI GetLastError(void);
DLLIMPORT HANDLE  WINAPI CreateFileW(const wchar_t *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
DLLIMPORT BOOL    WINAPI WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
DLLIMPORT BOOL    WINAPI CloseHandle(HANDLE);
DLLIMPORT void    WINAPI OutputDebugStringW(const wchar_t *);
DLLIMPORT HMODULE WINAPI LoadLibraryW(const wchar_t *);
DLLIMPORT void   *WINAPI GetProcAddress(HMODULE, const char *);
DLLIMPORT void   *WINAPI VirtualAlloc(void *, size_t, DWORD, DWORD);
DLLIMPORT BOOL    WINAPI VirtualFree(void *, size_t, DWORD);
DLLIMPORT BOOL    WINAPI FlushInstructionCache(HANDLE, const void *, size_t);
DLLIMPORT HANDLE  WINAPI GetCurrentProcess(void);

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

int _fltused = 0;   /* floating point without the C runtime */

/* the compiler may emit calls to these for struct copies */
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

/* ------------------------------------------------------------------------- */
/* What the plugin knows about the exe                                        */
/* ------------------------------------------------------------------------- */

#include "places.h"       /* what each change looks for in the editor: a set of places for each */

#define APPLIED_ENV_VAR   L"SAM2017_EditorToolsQOLpatches"

_Static_assert(sizeof(MEMORY_BASIC_INFORMATION) == 48, "MEMORY_BASIC_INFORMATION layout");

static u8 *g_exe;                    /* image base of the program */

/* What it uses in the running editor, found there when it starts (FindPlaces: each change fills its part) */
typedef struct Slot { unsigned int rva; unsigned long long orig; } Slot;       /* orig: the tool's function */
typedef struct Hook { unsigned int rva; unsigned char orig[5]; } Hook;
typedef struct ExeBuild {
    unsigned int sizeOfImage;
    Slot slots[NUM_SLOTS];
    Hook hooks[NUM_HOOKS];
    unsigned int rvaReparent, rvaBoneSelection, rvaListRelease, rvaListCount, rvaListItem, rvaBoneName, rvaBoneLOD;
    unsigned int rvaBoneParentName, rvaFindBone, rvaBonePlacement, rvaBoneParent, rvaSetBoneParent, rvaSetBoneRelPlacement;
    unsigned int rvaAskText, rvaCStringFrom, rvaCStringFree, rvaIdentFromString, rvaIdentText, rvaUndoBegin, rvaUndoCommit;
    unsigned int rvaUndoEnd, rvaSkeletonTree, rvaSkeletonTreeReset, rvaConsoleInfo, rvaConsoleWarning, rvaRegisterPrefSection;
    unsigned int rvaFindPrefSection, rvaPrefModules, rvaGuiColors, rvaColorPrefsVtbl, rvaColorPrefsSetDefaults;
    unsigned int rvaRegisterColorInHolder, rvaGetBorderSides, rvaBorderRegistry;
} ExeBuild;
static ExeBuild g_rt;
static const ExeBuild *g_build = &g_rt;
static unsigned long long g_rpPlace[MAX_PLACES], g_bdPlace[MAX_PLACES];

/* the editor's functions (their RVAs in the running editor) */
typedef u64 IDENT;                                         /* pointer to an interned text */
typedef struct { float qx, qy, qz, qw, vx, vy, vz; } QuatVect;   /* rotation (x y z w), position */
typedef struct { char *s; } CString;

#define RVA_Reparent            (g_build->rvaReparent)             /* int (void *tool, int bInPlace): the editor's Reparent (first bone)  */
#define RVA_BoneSelection       (g_build->rvaBoneSelection)        /* int *(int *list): handle list of the selected bones, in that order   */
#define RVA_ListRelease         (g_build->rvaListRelease)          /* void (int list)                                                     */
#define RVA_ListCount           (g_build->rvaListCount)            /* int (const int *list)                                               */
#define RVA_ListItem            (g_build->rvaListItem)             /* int (const int *list, int i): a bone handle                         */
#define RVA_BoneName            (g_build->rvaBoneName)             /* IDENT *(IDENT *out, int bone)                                       */
#define RVA_BoneLOD             (g_build->rvaBoneLOD)              /* int (int bone): handle of its skeleton LOD                          */
#define RVA_BoneParentName      (g_build->rvaBoneParentName)       /* IDENT *(IDENT *out, int bone)                                       */
#define RVA_FindBone            (g_build->rvaFindBone)             /* int (int lod, IDENT name): bone handle or -1                        */
#define RVA_BonePlacement       (g_build->rvaBonePlacement)        /* QuatVect *(QuatVect *out, int bone, int flags): in the model         */
#define RVA_BoneParent          (g_build->rvaBoneParent)           /* int (int bone): parent bone handle or -1                            */
#define RVA_SetBoneParent       (g_build->rvaSetBoneParent)        /* void (int bone, IDENT parentName): undoable                         */
#define RVA_SetBoneRelPlacement (g_build->rvaSetBoneRelPlacement)  /* void (int bone, const QuatVect *rel): undoable                      */
#define RVA_AskText             (g_build->rvaAskText)              /* int (const CString *title, const CString *text, CString *value,
                                               int, int, IDENT hints, int): 1 = OK                                 */
#define RVA_CStringFrom         (g_build->rvaCStringFrom)          /* CString *(CString *out, const char *s)                              */
#define RVA_CStringFree         (g_build->rvaCStringFree)          /* void (CString *s)                                                   */
#define RVA_IdentFromString     (g_build->rvaIdentFromString)      /* IDENT *(IDENT *out, const char *s)                                  */
#define RVA_IdentText           (g_build->rvaIdentText)            /* const char *(IDENT id)                                              */
#define RVA_UndoBegin           (g_build->rvaUndoBegin)            /* void *(void *scope, void *tool)                                     */
#define RVA_UndoCommit          (g_build->rvaUndoCommit)           /* void (void *scope, const char *name, int)                           */
#define RVA_UndoEnd             (g_build->rvaUndoEnd)              /* void (void *scope)                                                  */
#define RVA_SkeletonTree        (g_build->rvaSkeletonTree)         /* void *(void): the skeleton tree view, 0 when there is none          */
#define RVA_SkeletonTreeReset   (g_build->rvaSkeletonTreeReset)    /* void (void *tree): it rebuilds its list                             */
#define RVA_ConsoleInfo         (g_build->rvaConsoleInfo)          /* void (const char *format, ...)                                      */
#define RVA_ConsoleWarning      (g_build->rvaConsoleWarning)       /* void (const char *format, ...)                                      */
#define ARG_TEXT                0xABCD0009u /* type tag of a text argument of the editor's formatter ("%1")       */
/* border colours */
#define RVA_RegisterPrefSection   (g_build->rvaRegisterPrefSection)   /* void (IDENT section, const char *module, create, set)   */
#define RVA_FindPrefSection       (g_build->rvaFindPrefSection)       /* section *(module, 0 = every module; IDENT section)      */
#define RVA_PrefModules           (g_build->rvaPrefModules)           /* data: the preference modules (0 before they exist)      */
#define RVA_GuiColors             (g_build->rvaGuiColors)             /* data: the GUI colours (0 before their service starts)   */
#define RVA_ColorPrefsVtbl        (g_build->rvaColorPrefsVtbl)        /* data: vtable of CGuiColorPreferences (3 entries)        */
#define RVA_ColorPrefsSetDefaults (g_build->rvaColorPrefsSetDefaults) /* void (CGuiColorPreferences *): every colour = default   */
#define RVA_RegisterColorInHolder (g_build->rvaRegisterColorInHolder) /* void (holder, IDENT colour, IDENT group, value, version) */
#define RVA_GetBorderSides        (g_build->rvaGetBorderSides)        /* lists *(IDENT border): 0 when there is none             */
#define RVA_BorderRegistry        (g_build->rvaBorderRegistry)        /* data: handle of the borders (0 before their service)    */

typedef int       (*PFN_Reparent)(void *tool, int inPlace);
typedef int      *(*PFN_BoneSelection)(int *list);
typedef void      (*PFN_ListRelease)(int list);
typedef int       (*PFN_ListCount)(const int *list);
typedef int       (*PFN_ListItem)(const int *list, int i);
typedef IDENT    *(*PFN_BoneIdent)(IDENT *out, int bone);
typedef int       (*PFN_BoneLOD)(int bone);
typedef int       (*PFN_FindBone)(int lod, IDENT name);
typedef QuatVect *(*PFN_BonePlacement)(QuatVect *out, int bone, int flags);
typedef int       (*PFN_BoneParent)(int bone);
typedef void      (*PFN_SetBoneParent)(int bone, IDENT parent);
typedef void      (*PFN_SetBoneRelPlacement)(int bone, const QuatVect *rel);
typedef int       (*PFN_AskText)(const CString *title, const CString *text, CString *value, int a, int b, IDENT hints, int c);
typedef CString  *(*PFN_CStringFrom)(CString *out, const char *s);
typedef void      (*PFN_CStringFree)(CString *s);
typedef IDENT    *(*PFN_IdentFromString)(IDENT *out, const char *s);
typedef const char *(*PFN_IdentText)(IDENT id);
typedef void     *(*PFN_UndoBegin)(void *scope, void *tool);
typedef void      (*PFN_UndoCommit)(void *scope, const char *name, int flag);
typedef void      (*PFN_UndoEnd)(void *scope);
typedef void     *(*PFN_SkeletonTree)(void);
typedef void      (*PFN_SkeletonTreeReset)(void *tree);
typedef void      (*PFN_Console)(const char *format, ...);

#define FN(type, rva) ((type)(void *)(g_exe + (rva)))

/* ------------------------------------------------------------------------- */
/* Freestanding helpers                                                       */
/* ------------------------------------------------------------------------- */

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
#define TEXT_MAX 2048
typedef struct Text { wchar_t buf[TEXT_MAX]; unsigned len; } Text;

static void TReset(Text *t) { t->len = 0; t->buf[0] = 0; }
static void TW(Text *t, const wchar_t *s)
{
    while (s && *s && t->len + 1 < TEXT_MAX) t->buf[t->len++] = *s++;
    t->buf[t->len] = 0;
}
static void TA(Text *t, const char *s)   /* ASCII / Latin-1 */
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

/* Text builder (8-bit, as the editor's texts), never overflowing */
typedef struct { char *buf; unsigned cap, len; } AText;
static void AReset(AText *t) { t->len = 0; t->buf[0] = 0; }
static void AS(AText *t, const char *s)
{
    while (s && *s && t->len + 1 < t->cap) t->buf[t->len++] = *s++;
    t->buf[t->len] = 0;
}
static void AI(AText *t, unsigned v)
{
    char tmp[12]; int n = 0;
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n--) { char c[2] = { tmp[n], 0 }; AS(t, c); }
}

/* ------------------------------------------------------------------------- */
/* Globals                                                                    */
/* ------------------------------------------------------------------------- */

static wchar_t  g_exePath[1100];
static wchar_t  g_selfPath[1100];
static wchar_t  g_logPath[1100];
static const wchar_t *g_exeFile;          /* file name parts */
static const wchar_t *g_selfFile;

static Text     g_line;                   /* one log line / message */
static Text     g_box;                    /* message box text */
static char     g_utf8[TEXT_MAX * 3 + 8];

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

static int IsReadable(const void *p, size_t n)
{
    MEMORY_BASIC_INFORMATION mbi;
    const u8 *a = (const u8 *)p, *end = a + n;
    while (a < end) {
        if (!VirtualQuery(a, &mbi, sizeof(mbi))) return 0;
        if (mbi.State != MEM_COMMIT) return 0;
        if (!(mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ |
                             PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return 0;
        if (mbi.Protect & 0x100 /* PAGE_GUARD */) return 0;
        a = (const u8 *)mbi.BaseAddress + mbi.RegionSize;
    }
    return 1;
}

/* ------------------------------------------------------------------------- */
/* Reparent with several bones selected                                       */
/* ------------------------------------------------------------------------- */

#define MAX_BONES   4096         /* bones handled by one command */
#define MAX_DEPTH   100000       /* steps up a parent chain (a skeleton may already have a loop) */
#define LIST_NAMES  8            /* bone names listed in a console message */
#define ASK_NAMES   4            /* ... and in the dialog */

enum { KEEP_NONE = 0, KEEP_SELF, KEEP_ABOVE };
static int  g_bone[MAX_BONES];
static u8   g_keep[MAX_BONES];
static char g_ask[1024], g_msg[8192], g_part[4096];

static const char *BoneName(int bone)
{
    IDENT id = 0;
    const char *s = FN(PFN_IdentText, RVA_IdentText)(*FN(PFN_BoneIdent, RVA_BoneName)(&id, bone));
    return s ? s : "";
}

/* 1 when 'bone' is 'p' or one of the bones above it */
static int IsAtOrAbove(int bone, int p)
{
    for (int k = 0; p != -1 && k < MAX_DEPTH; k++) {
        if (p == bone) return 1;
        p = FN(PFN_BoneParent, RVA_BoneParent)(p);
    }
    return 0;
}

/* placement relative to a parent that keeps the model placement 'abs' where it is (rel = parent^-1 * abs) */
static QuatVect RelativeTo(const QuatVect *parent, const QuatVect *abs)
{
    double px = -parent->qx, py = -parent->qy, pz = -parent->qz, pw = parent->qw;        /* conjugate */
    double n = px * px + py * py + pz * pz + pw * pw;
    double ax = abs->qx, ay = abs->qy, az = abs->qz, aw = abs->qw;
    double qx = pw * ax + px * aw + py * az - pz * ay;
    double qy = pw * ay - px * az + py * aw + pz * ax;
    double qz = pw * az + px * ay - py * ax + pz * aw;
    double qw = pw * aw - px * ax - py * ay - pz * az;
    double dx = abs->vx - parent->vx, dy = abs->vy - parent->vy, dz = abs->vz - parent->vz;
    /* the difference turned by the conjugate: v' = v + 2w (u x v) + 2 u x (u x v), u = (px py pz), w = pw */
    double tx = 2 * (py * dz - pz * dy), ty = 2 * (pz * dx - px * dz), tz = 2 * (px * dy - py * dx);
    double rx = dx + pw * tx + (py * tz - pz * ty);
    double ry = dy + pw * ty + (pz * tx - px * tz);
    double rz = dz + pw * tz + (px * ty - py * tx);
    QuatVect r;
    if (n > 0 && (n < 0.999999 || n > 1.000001)) {     /* not a unit quaternion: divide by its length squared */
        qx /= n; qy /= n; qz /= n; qw /= n; rx /= n; ry /= n; rz /= n;
    }
    r.qx = (float)qx; r.qy = (float)qy; r.qz = (float)qz; r.qw = (float)qw;
    r.vx = (float)rx; r.vy = (float)ry; r.vz = (float)rz;
    return r;
}

/* "'a', 'b' and 'c'" - the bones i < n with g_keep[i] == which, at most 'most' names, then "and N more" */
static unsigned NameList(AText *t, int n, int which, unsigned most)
{
    unsigned total = 0, shown = 0;
    for (int i = 0; i < n; i++) if (g_keep[i] == which) total++;
    for (int i = 0; i < n; i++) {
        if (g_keep[i] != which) continue;
        if (shown == most) {
            AS(t, " and "); AI(t, total - shown); AS(t, " more");
            break;
        }
        if (shown) AS(t, shown + 1 == total ? " and " : ", ");
        AS(t, "'"); AS(t, BoneName(g_bone[i])); AS(t, "'");
        shown++;
    }
    return total;
}

static void Say(int warning, const char *text)
{
    FN(PFN_Console, warning ? RVA_ConsoleWarning : RVA_ConsoleInfo)("%1", ARG_TEXT, text);
}

static int ReparentSelected(void *tool, int inPlace)
{
    int list = -1, n;
    FN(PFN_BoneSelection, RVA_BoneSelection)(&list);
    n = list == -1 ? 0 : FN(PFN_ListCount, RVA_ListCount)(&list);
    if (n < 2) {
        /* one bone (or none): the editor's own Reparent, which gets the selection itself */
        if (list != -1) FN(PFN_ListRelease, RVA_ListRelease)(list);
        return FN(PFN_Reparent, RVA_Reparent)(tool, inPlace);
    }
    int truncated = n > MAX_BONES;
    if (truncated) n = MAX_BONES;
    for (int i = 0; i < n; i++) { g_bone[i] = FN(PFN_ListItem, RVA_ListItem)(&list, i); g_keep[i] = KEEP_NONE; }

    /* the dialog: as the editor's, for all of them; it starts with the first bone's parent */
    AText ask = { g_ask, sizeof g_ask, 0 };
    AReset(&ask);
    AS(&ask, "Choose new parent for the ");
    AI(&ask, (unsigned)n);
    AS(&ask, " selected bones: ");
    NameList(&ask, n, KEEP_NONE, ASK_NAMES);
    CString title, text, value;
    IDENT first = 0, hints = 0;
    const char *firstParent = FN(PFN_IdentText, RVA_IdentText)(*FN(PFN_BoneIdent, RVA_BoneParentName)(&first, g_bone[0]));
    FN(PFN_CStringFrom, RVA_CStringFrom)(&title, "Reparent bones");
    FN(PFN_CStringFrom, RVA_CStringFrom)(&text, g_ask);
    FN(PFN_CStringFrom, RVA_CStringFrom)(&value, firstParent ? firstParent : "");
    FN(PFN_IdentFromString, RVA_IdentFromString)(&hints, "HintList.Bones");
    int ok = FN(PFN_AskText, RVA_AskText)(&title, &text, &value, 0, 1, hints, 0);
    FN(PFN_CStringFree, RVA_CStringFree)(&title);
    FN(PFN_CStringFree, RVA_CStringFree)(&text);
    if (!ok) {
        FN(PFN_CStringFree, RVA_CStringFree)(&value);
        FN(PFN_ListRelease, RVA_ListRelease)(list);
        return 1;
    }
    const char *newName = value.s ? value.s : "";
    IDENT parentName = 0;
    FN(PFN_IdentFromString, RVA_IdentFromString)(&parentName, newName);

    /* which bones change (decided on the skeleton as it is): not the new parent itself, and not a
       bone the new parent hangs below - each in the LOD of the bone, as the editor resolves names */
    int nChange = 0, nNoBone = 0;
    for (int i = 0; i < n; i++) {
        int b = g_bone[i];
        int p = newName[0] ? FN(PFN_FindBone, RVA_FindBone)(FN(PFN_BoneLOD, RVA_BoneLOD)(b), parentName) : -1;
        if (p == b) g_keep[i] = KEEP_SELF;
        else if (p != -1 && IsAtOrAbove(b, p)) g_keep[i] = KEEP_ABOVE;
        else { nChange++; if (p == -1 && newName[0]) nNoBone++; }
    }

    /* as the editor does for one bone: its parent name, then the placement relative to the new
       parent that keeps it in place; all in one undo step */
    if (nChange) {
        void *scope[4] = { 0, 0, 0, 0 };
        FN(PFN_UndoBegin, RVA_UndoBegin)(scope, tool);
        for (int i = 0; i < n; i++) {
            if (g_keep[i] != KEEP_NONE) continue;
            int b = g_bone[i];
            QuatVect abs, parent, rel;
            FN(PFN_BonePlacement, RVA_BonePlacement)(&abs, b, 0);
            FN(PFN_SetBoneParent, RVA_SetBoneParent)(b, parentName);
            int p = FN(PFN_BoneParent, RVA_BoneParent)(b);
            if (p == -1) rel = abs;
            else {
                FN(PFN_BonePlacement, RVA_BonePlacement)(&parent, p, 0);
                rel = RelativeTo(&parent, &abs);
            }
            FN(PFN_SetBoneRelPlacement, RVA_SetBoneRelPlacement)(b, &rel);
        }
        FN(PFN_UndoCommit, RVA_UndoCommit)(scope, "Reparent bones", 1);
        void *tree = FN(PFN_SkeletonTree, RVA_SkeletonTree)();
        if (tree) FN(PFN_SkeletonTreeReset, RVA_SkeletonTreeReset)(tree);
        FN(PFN_UndoEnd, RVA_UndoEnd)(scope);
    }

    /* what was done */
    AText m = { g_msg, sizeof g_msg, 0 }, part = { g_part, sizeof g_part, 0 };
    AReset(&m);
    if (nChange) {
        AS(&m, "Reparent bones: ");
        NameList(&m, n, KEEP_NONE, LIST_NAMES);
        if (!newName[0]) AS(&m, nChange == 1 ? " has no parent now" : " have no parent now");
        else {
            AS(&m, nChange == 1 ? " is now under '" : " are now under '");
            AS(&m, newName);
            AS(&m, "'");
        }
        AS(&m, " (kept in place)");
        if (nNoBone) {
            AS(&m, "; no bone of their skeleton LOD is named '"); AS(&m, newName);
            AS(&m, "', so they have that parent name but no parent bone");
        }
    } else {
        AS(&m, "Reparent bones - nothing done");
    }
    int self = 0, above = 0;
    for (int i = 0; i < n; i++) { if (g_keep[i] == KEEP_SELF) self++; if (g_keep[i] == KEEP_ABOVE) above++; }
    if (self || above) {
        AS(&m, nChange ? ". Not changed: " : ": ");
        if (self) {
            AReset(&part); NameList(&part, n, KEEP_SELF, LIST_NAMES); AS(&m, g_part);
            AS(&m, self == 1 ? " (it is the new parent)" : " (each is the new parent of its LOD)");
        }
        if (above) {
            if (self) AS(&m, ", ");
            AReset(&part); NameList(&part, n, KEEP_ABOVE, LIST_NAMES); AS(&m, g_part);
            AS(&m, " (the new parent hangs below ");
            AS(&m, above == 1 ? "it" : "them");
            AS(&m, ", so that would make a loop)");
        }
    }
    if (truncated) { AS(&m, ". Only the first "); AI(&m, MAX_BONES); AS(&m, " selected bones were handled"); }
    AS(&m, ".\n");
    Say(!nChange, g_msg);

    FN(PFN_CStringFree, RVA_CStringFree)(&value);
    FN(PFN_ListRelease, RVA_ListRelease)(list);
    return 1;
}

/* slot 30 of the two tools */
static int Tool_Reparent(void *tool) { return ReparentSelected(tool, 0); }
static int Tool_ReparentInPlace(void *tool) { return ReparentSelected(tool, 1); }

/* ------------------------------------------------------------------------- */
/* GUI border colours, in Preferences > Skins/Custom/Borders                  */
/* ------------------------------------------------------------------------- */

#define BORDER_SECTION   "Skins/Custom/Borders"
#define BORDER_MODULE    "Sam2017_EditorToolsQOLpatches"          /* its file: <folder>Sam2017_EditorToolsQOLpatches.prefs */
#define BORDER_FILE_W    L"Sam2017_EditorToolsQOLpatches.prefs"
#define ENTRY_VERSION    1               /* as the editor registers its colours: a saved value is kept */
#define MAX_BORDERS      256             /* borders handled (the editor has 46) */
#define MAX_LINES        8               /* lines of one side handled (the editor has at most 4) */

/* A border: four lists of line colours (CStaticStackArray<COLOR>: data, count, allocated, step), left, top, right,
   bottom; line 0 is the outermost.  The editor draws each line whose colour has a non-zero alpha. */
typedef struct { u32 *data; int count, cap, grow, pad; } BorderSide;
typedef struct { BorderSide side[4]; } BorderSides;
/* the GUI colours: CGuiColorPreferences { vtable; CGuiColorHolder { CStaticStackArray<CGuiColorGroup> } } */
typedef struct { int active, pad0; IDENT name; u32 color, def; int version, pad1; } GuiColor;     /* CGuiColor      */
typedef struct { IDENT name; GuiColor *colors; int count, cap, grow, pad; } GuiColorGroup;       /* CGuiColorGroup */
typedef struct { void **vtbl; GuiColorGroup *groups; int count, cap, grow, pad; } GuiColorPrefs; /* CGuiColorPreferences */
_Static_assert(sizeof(BorderSides) == 0x60, "border: four lists of 0x18 bytes");
_Static_assert(sizeof(GuiColor) == 0x20 && sizeof(GuiColorGroup) == 0x20 && sizeof(GuiColorPrefs) == 0x20, "GUI colours");

/* what the plugin knows of each border the editor registered */
typedef struct {
    IDENT        id;                     /* its name, e.g. "Borders.DocumentPanel" */
    BorderSides *sides;                  /* its lines (the latest registration of that name) */
    u8           lines[4];               /* lines added to each side (up to MAX_LINES) */
    u32          def[4][MAX_LINES];      /* their colours as the editor gave them */
    IDENT        entry[4][MAX_LINES];    /* the name of each line's entry ("<border>.<side>.<n>"), made on first use */
} BorderRec;

static BorderRec g_borders[MAX_BORDERS];
static int       g_numBorders;
static int       g_bordersFull, g_linesCut;   /* reported once */
static IDENT     g_sectionId;                 /* IDENT("Skins/Custom/Borders"), once the section is registered */
static void     *g_vtbl[3];                   /* the vtable of CGuiColorPreferences, with our "set defaults" */
static u8       *g_stub;                      /* jump stubs and trampolines near the program */

#define STUB_MAGIC   0x424C4F51u              /* "QOLB" */
#define STUB_VERSION 1
#define STUB_JUMPS   0x40                     /* one 16-byte "jmp [rip]" per hook */
#define STUB_TRAMPS  0x100                    /* one 32-byte trampoline per hooked function (hooks 1..4) */
#define MOD_NAME_A   "Sam2017_EditorToolsQOLpatches"
#define TRAMP(h)     ((void *)(g_stub + STUB_TRAMPS + 0x20 * ((h) - 1)))

typedef void      (*PFN_RegisterPrefSection)(IDENT section, const char *module, void *create, void *set);
typedef u8       *(*PFN_FindPrefSection)(void *module, IDENT section);
typedef void      (*PFN_SetDefaults)(void *prefs);
typedef void      (*PFN_RegisterColorInHolder)(void *holder, IDENT color, IDENT group, u32 value, int version);
typedef BorderSides *(*PFN_BorderSides)(IDENT border);
typedef void      (*PFN_AddBorderColor)(BorderSides *s, int side, u32 color);
typedef void      (*PFN_AddBorderColor4)(BorderSides *s, u32 left, u32 top, u32 right, u32 bottom);
typedef int       (*PFN_PostChange)(void *self, void *member, void *object);

static const char *const k_sideName[4] = { "Left", "Top", "Right", "Bottom" };

/* the name of a line's entry: "<border>.<side>.<n>" (n from 1, the outermost line) */
static IDENT EntryName(BorderRec *b, int side, int i)
{
    if (!b->entry[side][i]) {
        static char buf[320];
        AText t = { buf, sizeof buf, 0 };
        const char *border = FN(PFN_IdentText, RVA_IdentText)(b->id);
        AReset(&t);
        AS(&t, border ? border : "");
        AS(&t, ".");
        AS(&t, k_sideName[side]);
        AS(&t, ".");
        AI(&t, (unsigned)i + 1);
        FN(PFN_IdentFromString, RVA_IdentFromString)(&b->entry[side][i], buf);
    }
    return b->entry[side][i];
}

static GuiColor *FindEntry(GuiColorPrefs *p, IDENT name)
{
    for (int g = 0; g < p->count; g++)
        for (int c = 0; c < p->groups[g].count; c++)
            if (p->groups[g].colors[c].name == name) return &p->groups[g].colors[c];
    return 0;
}

/* the colour of a line: its entry's (the entry made first when 'make', with the editor's colour as its default) */
static u32 LineColor(GuiColorPrefs *p, BorderRec *b, int side, int i, int make)
{
    IDENT name = EntryName(b, side, i);
    GuiColor *c;
    if (make)
        FN(PFN_RegisterColorInHolder, RVA_RegisterColorInHolder)(&p->groups, name, b->id, b->def[side][i], ENTRY_VERSION);
    c = FindEntry(p, name);
    return c ? c->color : b->def[side][i];
}

/* the object of the section as the editor holds it now; 0 before the section is registered */
static GuiColorPrefs *SectionObject(void)
{
    u8 *sec;
    GuiColorPrefs *p;
    if (!g_sectionId || !*(void *volatile *)(g_exe + RVA_PrefModules)) return 0;
    sec = FN(PFN_FindPrefSection, RVA_FindPrefSection)(0, g_sectionId);
    p = sec ? *(GuiColorPrefs **)(sec + 8) : 0;
    if (!p) return 0;
    if (p->vtbl == (void **)(void *)(g_exe + RVA_ColorPrefsVtbl)) p->vtbl = g_vtbl;
    return p->vtbl == g_vtbl ? p : 0;
}

/* every known line gets its entry's colour (only borders the editor still has as recorded) */
static void ApplyAll(void)
{
    GuiColorPrefs *p = SectionObject();
    if (!p || !*(volatile u32 *)(g_exe + RVA_BorderRegistry)) return;
    for (int k = 0; k < g_numBorders; k++) {
        BorderRec *b = &g_borders[k];
        if (FN(PFN_BorderSides, RVA_GetBorderSides)(b->id) != b->sides) continue;
        for (int s = 0; s < 4; s++)
            for (int i = 0; i < b->lines[s] && i < b->sides->side[s].count; i++)
                b->sides->side[s].data[i] = LineColor(p, b, s, i, 0);
    }
}

static BorderRec *RecordOf(const BorderSides *s)
{
    for (int k = g_numBorders - 1; k >= 0; k--) if (g_borders[k].sides == s) return &g_borders[k];
    return 0;
}

/* a line is being added to a side of a border: the plugin keeps the editor's colour and gives the line its entry's */
static u32 LineAdded(BorderSides *s, int side, u32 color)
{
    BorderRec *b = RecordOf(s);
    GuiColorPrefs *p;
    int i;
    if (!b) return color;
    i = s->side[side].count;                         /* the index the line gets */
    if (i < 0 || i >= MAX_LINES) {
        if (!g_linesCut) {
            g_linesCut = 1;
            LogText(L"border colours: a border side has more than 8 lines; the lines after the 8th keep the editor's colours");
        }
        return color;
    }
    b->def[side][i] = color;
    if (b->lines[side] < i + 1) b->lines[side] = (u8)(i + 1);
    p = SectionObject();
    return p ? LineColor(p, b, side, i, 1) : color;
}

/* ---- the hooks -------------------------------------------------------------------------------- */

/* RegisterBorder(id): the border's lists; a name registered again gets new lists */
static BorderSides *Hook_RegisterBorder(IDENT id)
{
    BorderSides *s = ((PFN_BorderSides)TRAMP(HOOK_REGISTER_BORDER))(id);
    if (s) {
        BorderRec *b = 0;
        for (int k = 0; k < g_numBorders; k++) if (g_borders[k].id == id) { b = &g_borders[k]; break; }
        if (!b && g_numBorders < MAX_BORDERS) { b = &g_borders[g_numBorders++]; b->id = id; }
        if (b) {
            b->sides = s;
            b->lines[0] = b->lines[1] = b->lines[2] = b->lines[3] = 0;
        } else {
            if (!g_bordersFull) {
                g_bordersFull = 1;
                LogText(L"border colours: more than 256 borders; the others keep the editor's colours");
            }
        }
    }
    return s;
}

static void Hook_AddBorderColor(BorderSides *s, int side, u32 color)
{
    if (s && side >= 0 && side < 4) color = LineAdded(s, side, color);
    ((PFN_AddBorderColor)TRAMP(HOOK_ADD_BORDER_COLOR))(s, side, color);
}

static void Hook_AddBorderColor4(BorderSides *s, u32 left, u32 top, u32 right, u32 bottom)
{
    if (s) {
        left = LineAdded(s, 0, left);
        top = LineAdded(s, 1, top);
        right = LineAdded(s, 2, right);
        bottom = LineAdded(s, 3, bottom);
    }
    ((PFN_AddBorderColor4)TRAMP(HOOK_ADD_BORDER_COLOR4))(s, left, top, right, bottom);
}

/* CGuiColorPreferences::mdPostChange: a colour was changed in Preferences (this section's or the editor's) */
static int Hook_ColorPrefsPostChange(void *self, void *member, void *object)
{
    int r = ((PFN_PostChange)TRAMP(HOOK_POST_CHANGE))(self, member, object);
    ApplyAll();
    return r;
}

/* the section's "set defaults" (the Default button): the editor's, then the lines get the defaults too */
static void BorderPrefs_SetDefaults(void *self)
{
    FN(PFN_SetDefaults, RVA_ColorPrefsSetDefaults)(self);
    ApplyAll();
}

/* the section's set function: its object, made by the create function or read from the file */
static void BorderPrefs_Set(void *obj)
{
    GuiColorPrefs *p = (GuiColorPrefs *)obj;
    unsigned saved = 0, groups = 0;
    if (!p) return;
    if (p->vtbl == (void **)(void *)(g_exe + RVA_ColorPrefsVtbl)) p->vtbl = g_vtbl;
    if (p->vtbl != g_vtbl) {
        TReset(&g_line);
        TW(&g_line, L"border colours: the section \"Skins/Custom/Borders\" of " BORDER_FILE_W
                    L" holds something other than colours, so the borders keep the editor's colours");
        LogText(g_line.buf);
        return;
    }
    for (int g = 0; g < p->count; g++) { groups++; saved += (unsigned)p->groups[g].count; }
    for (int k = 0; k < g_numBorders; k++)               /* borders registered before (none, in the editor's order) */
        for (int s = 0; s < 4; s++)
            for (int i = 0; i < g_borders[k].lines[s]; i++) LineColor(p, &g_borders[k], s, i, 1);
    ApplyAll();
    TReset(&g_line);
    TW(&g_line, L"Preferences section \"Skins/Custom/Borders\" added, kept in " BORDER_FILE_W L": ");
    if (saved) {
        TDec(&g_line, saved);
        TW(&g_line, L" saved colour(s) of ");
        TDec(&g_line, groups);
        TW(&g_line, L" border(s) read");
    } else {
        TW(&g_line, L"no saved colours yet");
    }
    LogText(g_line.buf);
}

/* the editor registers its section "Skins/Custom/Colors" (module "EngineGUI"): then the plugin its own */
static void Hook_ColorsSection(IDENT section, const char *module, void *create, void *set)
{
    FN(PFN_RegisterPrefSection, RVA_RegisterPrefSection)(section, module, create, set);
    if (g_sectionId) return;
    FN(PFN_IdentFromString, RVA_IdentFromString)(&g_sectionId, BORDER_SECTION);
    FN(PFN_RegisterPrefSection, RVA_RegisterPrefSection)(g_sectionId, BORDER_MODULE, create, (void *)BorderPrefs_Set);
}

static void *HookFunction(unsigned h)
{
    switch (h) {
    case HOOK_COLORS_SECTION:    return (void *)Hook_ColorsSection;
    case HOOK_REGISTER_BORDER:   return (void *)Hook_RegisterBorder;
    case HOOK_ADD_BORDER_COLOR:  return (void *)Hook_AddBorderColor;
    case HOOK_ADD_BORDER_COLOR4: return (void *)Hook_AddBorderColor4;
    default:                     return (void *)Hook_ColorPrefsPostChange;
    }
}

/* ------------------------------------------------------------------------- */
/* Installing                                                                 */
/* ------------------------------------------------------------------------- */

/* Target of the "call rel32" / "jmp rel32" at site. */
static u8 *Rel32Target(const u8 *site)
{
    s64 rel = (s64)(int)((u32)site[1] | ((u32)site[2] << 8) | ((u32)site[3] << 16) | ((u32)site[4] << 24));
    return (u8 *)site + 5 + rel;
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

static int WriteCode(u8 *at, const u8 *bytes, size_t n, DWORD *err)
{
    DWORD old, tmp;
    if (!VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old)) { *err = GetLastError(); return 0; }
    memcpy(at, bytes, n);
    VirtualProtect(at, n, old, &tmp);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return 1;
}

/* jmp qword ptr [rip+0] ; dq target */
static void WriteJumpStub(u8 *at, const void *target)
{
    at[0] = 0xFF; at[1] = 0x25; at[2] = 0; at[3] = 0; at[4] = 0; at[5] = 0;
    *(u64 *)(at + 6) = (u64)target;
}

static int IsOurStub(const u8 *p)
{
    const u8 *block = (const u8 *)((u64)p & ~0xFFFFULL);
    return IsReadable(block, 0x40) && *(const u32 *)block == STUB_MAGIC && StrEqA((const char *)block + 8, MOD_NAME_A);
}

/* Reserves a 64 KB block within +-2 GB of every changed place, below the exe image first (the other Sam2017 mods use
   fixed blocks right after the image). */
static u8 *AllocNearProgram(void)
{
    const u64 gran = 0x10000, room = 0x7FFF0000ULL;
    u64 lo = 0, hi = ~0ULL, a;
    unsigned i;
    MEMORY_BASIC_INFORMATION mbi;

    for (i = 0; i < NUM_HOOKS; i++) {
        u64 next = (u64)(g_exe + g_build->hooks[i].rva + 5), l, h;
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

static void Pin(void)
{
    HMODULE pinned;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                       (const wchar_t *)(void *)Pin, &pinned);
}

static void Incompatible(Text *reason, const wchar_t *what, const char *name)
{
    TReset(reason);
    TW(reason, L"This version of the editor is not compatible with it: ");
    TW(reason, what);
    if (name) { TW(reason, L" ("); TA(reason, name); TW(reason, L")"); }
    TW(reason, L". The editor may have been updated; the plugin needs an update for it.");
}

/* finds the places of one change (its set) and fills the fields of g_rt it gives; 0 with *reason */
static int FindPlaces(const SigPlaceSet *set, const short *fieldIx, unsigned long long *val, Text *reason)
{
    unsigned int *field[NUM_FIELDS] = FIELD_PTRS(&g_rt);
    const char *bad = 0;
    unsigned int many = 0, i;
    if (!sig_find_places(set, val, &bad, &many)) {
        Incompatible(reason, many ? L"a place it uses was found more than once" : L"a place it uses was not found", bad);
        return 0;
    }
    for (i = 0; i < NUM_FIELDS; i++) if (fieldIx[i] >= 0) *field[i] = (unsigned int)(val[fieldIx[i]] - (u64)g_exe);
    return 1;
}

/* the code and data the change relies on: the same as in the builds it was made from; 0 with *reason */
static int RunChecks(const SigPlaceSet *set, const unsigned long long *val, Text *reason)
{
    const SigCheck *bad = 0;
    unsigned long long h = 0;
    if (sig_run_checks(set, val, &bad, &h)) return 1;
    Incompatible(reason, L"the program code it relies on is different", bad->what);
    TReset(&g_line);
    TW(&g_line, L"  (");
    TA(&g_line, bad->what);
    TW(&g_line, L": the function at ");
    THex(&g_line, val[bad->sym] + (s64)bad->alt[0].off);
    TW(&g_line, L", hash ");
    THex(&g_line, h);
    TW(&g_line, L")");
    LogText(g_line.buf);
    return 0;
}

static void ReasonChanged(Text *reason, const u8 *at)
{
    TReset(reason);
    TW(reason, L"The program code it changes was already changed by something else (at ");
    THex(reason, (u64)at);
    TW(reason, L"). Another mod, or the same mod in another form, may be installed.");
}

static void ReasonError(Text *reason, const wchar_t *what, DWORD err)
{
    TReset(reason);
    TW(reason, what);
    TW(reason, L" failed (error ");
    TDec(reason, err);
    TW(reason, L").");
}

/* 1. Reparent: the two vtable slots */
static u64 NewValue(unsigned i) { return i == 0 ? (u64)(void *)Tool_Reparent : (u64)(void *)Tool_ReparentInPlace; }

static int InstallReparent(Text *reason)
{
    DWORD old = 0, tmp;
    unsigned i;
    u8 *lo = 0, *hi = 0;

    if (!FindPlaces(&g_rpSet, g_rpField, g_rpPlace, reason)) return 0;
    /* slot 30 of the two tools' vtables, which hold their functions */
    for (i = 0; i < NUM_SLOTS; i++) {
        g_rt.slots[i].rva = (u32)(g_rpPlace[i ? RP_VT_IN_PLACE : RP_VT_REPARENT] + 8 * TOOL_SLOT - (u64)g_exe);
        g_rt.slots[i].orig = g_rpPlace[i ? RP_THUNK_IN_PLACE : RP_THUNK_REPARENT];
    }
    /* the slots it changes must hold their original values */
    for (i = 0; i < NUM_SLOTS; i++) {
        const u8 *f = g_exe + g_build->slots[i].rva;
        if (!IsReadable(f, 8) || *(volatile const u64 *)f != g_build->slots[i].orig) {
            TReset(reason);
            TW(reason, L"The program data it changes was already changed by something else (at ");
            THex(reason, (u64)f);
            TW(reason, L"). Another mod, or the same mod in another form, may be installed.");
            return 0;
        }
    }
    /* the code and data it depends on must be the original */
    if (!RunChecks(&g_rpSet, g_rpPlace, reason)) return 0;

    /* the slots point to this DLL from now on: never let it be unloaded */
    Pin();

    /* the two slots, in the read-only data of the program (one page) */
    for (i = 0; i < NUM_SLOTS; i++) {
        u8 *f = g_exe + g_build->slots[i].rva;
        if (!lo || f < lo) lo = f;
        if (!hi || f + 8 > hi) hi = f + 8;
    }
    if (!VirtualProtect(lo, (size_t)(hi - lo), PAGE_READWRITE, &old)) {
        ReasonError(reason, L"VirtualProtect on the program", GetLastError());
        return 0;
    }
    for (i = 0; i < NUM_SLOTS; i++) *(volatile u64 *)(g_exe + g_build->slots[i].rva) = NewValue(i);
    VirtualProtect(lo, (size_t)(hi - lo), old, &tmp);

    TReset(&g_line);
    TW(&g_line, L"applied to ");
    TW(&g_line, g_exeFile);
    TW(&g_line, L" (vtable slots ");
    THex(&g_line, (u64)(g_exe + g_build->slots[0].rva));
    TW(&g_line, L" and ");
    THex(&g_line, (u64)(g_exe + g_build->slots[1].rva));
    TW(&g_line, L"): Skeleton editor \"Reparent\" (Shift+S) and \"Reparent in place\" (Shift+Alt+S) give the new parent "
                L"to every selected bone");
    LogText(g_line.buf);
    return 1;
}

/* 2. Border colours: the section registration (a call) and four functions (their first instruction) */
static const unsigned k_hookOrder[NUM_HOOKS] = {      /* the section registration last */
    HOOK_REGISTER_BORDER, HOOK_ADD_BORDER_COLOR, HOOK_ADD_BORDER_COLOR4, HOOK_POST_CHANGE, HOOK_COLORS_SECTION };

static int InstallBorders(Text *reason)
{
    unsigned i, k;
    DWORD err = 0, old;

    if (!FindPlaces(&g_bdSet, g_bdField, g_bdPlace, reason)) return 0;
    /* the places it changes: the call that registers the GUI colours' section, the first instruction of four functions */
    for (i = 0; i < NUM_HOOKS; i++) {
        u8 *site = (u8 *)g_bdPlace[g_bdHook[i]];
        g_rt.hooks[i].rva = (u32)(site - g_exe);
        if (i == HOOK_COLORS_SECTION) {
            s64 rel = (s64)(g_exe + RVA_RegisterPrefSection) - (s64)(site + 5);
            g_rt.hooks[i].orig[0] = 0xE8;
            for (k = 0; k < 4; k++) g_rt.hooks[i].orig[1 + k] = (u8)(rel >> (8 * k));
        } else {
            for (k = 0; k < 5; k++) g_rt.hooks[i].orig[k] = k_hookOrig[i][k];
        }
    }

    /* before the GUI starts: the GUI colours service registers its section, then the borders are made */
    if (*(void *volatile *)(g_exe + RVA_GuiColors) || *(volatile u32 *)(g_exe + RVA_BorderRegistry)) {
        TReset(reason);
        TW(reason, L"It was loaded after the editor had set up its GUI colours and borders, too late for them. "
                   L"Use the msimg32.dll loader that comes with these plugins (or an ASI loader that loads plugins "
                   L"before the program starts).");
        return 0;
    }
    /* the places it changes must be untouched */
    for (i = 0; i < NUM_HOOKS; i++) {
        const u8 *site = g_exe + g_build->hooks[i].rva;
        unsigned same = 1;
        if (!IsReadable(site, 5)) { ReasonChanged(reason, site); return 0; }
        for (k = 0; k < 5; k++) if (site[k] != g_build->hooks[i].orig[k]) same = 0;
        if (same) continue;
        if ((site[0] == 0xE8 || site[0] == 0xE9) && IsOurStub(Rel32Target(site))) {
            TReset(reason);
            TW(reason, L"Another copy of this plugin already changed the program for them.");
            return 0;
        }
        ReasonChanged(reason, site);
        return 0;
    }
    /* the code and data it depends on must be the original */
    if (!RunChecks(&g_bdSet, g_bdPlace, reason)) return 0;

    /* jump stubs and trampolines within reach of the changed places */
    g_stub = AllocNearProgram();
    if (!g_stub) {
        TReset(reason);
        TW(reason, L"Could not reserve memory near the program code.");
        return 0;
    }
    *(u32 *)g_stub = STUB_MAGIC;
    *(u32 *)(g_stub + 4) = STUB_VERSION;
    memcpy(g_stub + 8, MOD_NAME_A, sizeof(MOD_NAME_A));
    for (i = 0; i < NUM_HOOKS; i++) {
        WriteJumpStub(g_stub + STUB_JUMPS + 0x10 * i, HookFunction(i));
        if (i == HOOK_COLORS_SECTION) continue;
        /* trampoline: the function's first instruction, then on to the rest of it */
        memcpy(TRAMP(i), g_build->hooks[i].orig, 5);
        WriteJumpStub((u8 *)TRAMP(i) + 5, g_exe + g_build->hooks[i].rva + 5);
    }
    if (!VirtualProtect(g_stub, 0x1000, PAGE_EXECUTE_READ, &old)) {
        err = GetLastError();
        VirtualFree(g_stub, 0, MEM_RELEASE);
        g_stub = 0;
        ReasonError(reason, L"VirtualProtect", err);
        return 0;
    }
    FlushInstructionCache(GetCurrentProcess(), g_stub, 0x1000);

    /* the section's vtable: the editor's destructor and type, its "set defaults" followed by the borders */
    g_vtbl[0] = ((void **)(void *)(g_exe + RVA_ColorPrefsVtbl))[0];
    g_vtbl[1] = ((void **)(void *)(g_exe + RVA_ColorPrefsVtbl))[1];
    g_vtbl[2] = (void *)BorderPrefs_SetDefaults;

    /* the hooks live in this DLL: never let it be unloaded */
    Pin();

    for (k = 0; k < NUM_HOOKS; k++) {
        u8 code[5], *site;
        int ok;
        i = k_hookOrder[k];
        site = g_exe + g_build->hooks[i].rva;
        ok = Rel32To(code, i == HOOK_COLORS_SECTION ? 0xE8 : 0xE9, site, g_stub + STUB_JUMPS + 0x10 * i);
        err = 0;
        if (!ok || !WriteCode(site, code, 5, &err)) {
            unsigned j;
            for (j = 0; j < k; j++)
                WriteCode(g_exe + g_build->hooks[k_hookOrder[j]].rva, g_build->hooks[k_hookOrder[j]].orig, 5, &err);
            VirtualFree(g_stub, 0, MEM_RELEASE);
            g_stub = 0;
            if (ok) ReasonError(reason, L"VirtualProtect on the program", err);
            else {
                TReset(reason);
                TW(reason, L"Internal error: code at ");
                THex(reason, (u64)site);
                TW(reason, L" out of range.");
            }
            return 0;
        }
    }

    TReset(&g_line);
    TW(&g_line, L"applied to ");
    TW(&g_line, g_exeFile);
    TW(&g_line, L" (the call at ");
    THex(&g_line, (u64)(g_exe + g_build->hooks[HOOK_COLORS_SECTION].rva));
    TW(&g_line, L" and the functions at ");
    for (k = 0, i = HOOK_REGISTER_BORDER; i < NUM_HOOKS; i++, k++) {
        if (k) TW(&g_line, i + 1 == NUM_HOOKS ? L" and " : L", ");
        THex(&g_line, (u64)(g_exe + g_build->hooks[i].rva));
    }
    TW(&g_line, L", stubs at ");
    THex(&g_line, (u64)g_stub);
    TW(&g_line, L"): GUI border colours in Preferences, section \"Skins/Custom/Borders\", kept in " BORDER_FILE_W);
    LogText(g_line.buf);
    return 1;
}

/* one log line per change not made, and one message box for all of them */
static void NotApplied(const wchar_t *what, const wchar_t *reason)
{
    TReset(&g_line);
    TW(&g_line, L"NOT APPLIED (");
    TW(&g_line, what);
    TW(&g_line, L"): ");
    TW(&g_line, reason);
    LogText(g_line.buf);

    if (!g_box.len) {
        TW(&g_box, g_selfFile);
        TW(&g_box, L" could not make these changes to ");
        TW(&g_box, g_exeFile);
        TW(&g_box, L":");
    }
    TW(&g_box, L"\n\n");
    TW(&g_box, what);
    TW(&g_box, L": ");
    TW(&g_box, reason);
}

static void Install(void)
{
    static wchar_t envBuf[8];
    static Text reason;
    int reparent, borders;

    /* one copy per process */
    if (GetEnvironmentVariableW(APPLIED_ENV_VAR, envBuf, 8)) {
        LogText(L"already applied by another copy of this plugin, skipped");
        return;
    }
    TReset(&g_box);
    reparent = InstallReparent(&reason);
    if (!reparent) NotApplied(L"Skeleton editor, Reparent with several bones selected", reason.buf);
    borders = InstallBorders(&reason);
    if (!borders) NotApplied(L"GUI border colours", reason.buf);
    if (reparent || borders) SetEnvironmentVariableW(APPLIED_ENV_VAR, L"1");
    if (g_box.len) {
        TW(&g_box, reparent || borders ? L"\n\nThe program continues with the other change of this mod. "
                                       : L"\n\nThe program continues without this mod. ");
        TW(&g_box, L"Details are in the file ");
        TW(&g_box, FileNamePart(g_logPath));
        TW(&g_box, L" next to the program.");
        ShowBox(g_box.buf);
    }
}

/* ------------------------------------------------------------------------- */
/* Entry point                                                                */
/* ------------------------------------------------------------------------- */

BOOL WINAPI DllMain(HMODULE hinst, DWORD reason, void *reserved)
{
    (void)reserved;

    if (reason != DLL_PROCESS_ATTACH) return 1;
    DisableThreadLibraryCalls(hinst);

    g_exe = (u8 *)GetModuleHandleW(0);
    if (!GetModuleFileNameW(0, g_exePath, 1024)) g_exePath[0] = 0;
    if (!GetModuleFileNameW(hinst, g_selfPath, 1024)) {
        const wchar_t *def = L"Sam2017_EditorToolsQOLpatches.asi";
        unsigned k = 0;
        while (def[k]) { g_selfPath[k] = def[k]; k++; }
        g_selfPath[k] = 0;
    }
    g_exeFile = FileNamePart(g_exePath);
    g_selfFile = FileNamePart(g_selfPath);
    BuildLogPath();

    {
        const u8 *nt = g_exe + *(const u32 *)(g_exe + 0x3C);
        g_rt.sizeOfImage = *(const u32 *)(nt + 24 + 56);
    }
    switch (sig_program()) {
    case SIG_PROGRAM_EDITOR:
        if (!sig_image_init(g_exe)) {
            TReset(&g_line);
            TW(&g_line, L"NOT APPLIED: the code of ");
            TW(&g_line, g_exeFile);
            TW(&g_line, L" could not be read");
            LogText(g_line.buf);
            return 1;
        }
        Install();
        return 1;
    case SIG_PROGRAM_GAME:
        /* the game (Sam2017_Unrestricted.exe) loading the same plugins folder */
        TReset(&g_line);
        TW(&g_line, L"nothing to do: ");
        TW(&g_line, g_exeFile);
        TW(&g_line, L" is the game, these changes are for the editor");
        break;
    default:
        TReset(&g_line);
        TW(&g_line, L"nothing to do: ");
        TW(&g_line, g_exeFile);
        TW(&g_line, L" is not Sam2017_SeriousEditor.exe");
        break;
    }
    LogText(g_line.buf);
    return 1;
}
