/* ------------------------------------------------------------------ */
/* GUI border colours tests                                            */
/* ------------------------------------------------------------------ */

#define PREFS_INIT        0x1416360D0ULL   /* makes the list of preference modules */
#define PREF_MODULES      0x1432A7530ULL   /* that list */
#define FIND_PREF_SECTION 0x141635B30ULL   /* section *(module or 0, IDENT name) */
#define SAVE_ALL_PREFS    0x1416366C0ULL   /* writes every module to "<folder><module>.prefs" */
#define META_SAVE         0x140B30D60ULL   /* writes a meta object to a file (faked: records the file and the object) */
#define BASE_FOLDER_SET   0x1432A5550ULL   /* the user data folder is known... */
#define BASE_FOLDER       0x1432A56E0ULL   /* ...CString "UserData/<profile>/" */
#define GUI_COLORS_START  0x14167E630ULL   /* the GUI colours service starts: registers "Skins/Custom/Colors" */
#define GUI_COLORS        0x1432AB660ULL   /* the GUI colours (CGuiColorPreferences) */
#define REGISTER_COLOR    0x14167E8C0ULL   /* RegisterColor(IDENT colour, IDENT group, value, version) */
#define GET_COLOR         0x14167E800ULL   /* GetColor(IDENT colour) */
#define COLOR_POST_CHANGE 0x14167D940ULL   /* CGuiColorPreferences::mdPostChange */
#define COLOR_SET_DEFAULT 0x14167DEA0ULL   /* CGuiColorPreferences: set defaults (vtable slot 2) */
#define COLOR_PREFS_VTBL  0x142501168ULL
#define POST_MESSAGE      0x141623C20ULL   /* posts a GUI message (faked: records it) */
#define GUI_INTERFACES    0x141690060ULL   /* the GUI's interfaces start (the class registry) */
#define GUI_REGISTER      0x1417161B0ULL   /* the class "Interface.GuiRegister" (the borders' registry) is registered */
#define GUI_BORDERS_START 0x141655520ULL   /* the borders service starts */
#define GUI_REGISTER_TYPE 0x1432B61B0ULL   /* the classes CGuiRegister... (the meta types are not registered in this */
#define GUI_REGISTER_REF  0x1432B61C0ULL   /* harness: stand-ins that the type checks of the code run here accept) */
#define BORDER_REGISTRY   0x1432A9600ULL   /* its handle */
#define GET_BORDER_SIDES  0x141655EB0ULL   /* lists *(IDENT border) */
#define REGISTER_BORDER   0x141655EF0ULL
#define ADD_BORDER_COLOR  0x141655590ULL
#define ADD_BORDER_COLOR4 0x1416556F0ULL
#define SKIN_BORDERS      0x1417F9B50ULL   /* Border.None, Border.Thin... (AddBorderColor4 and AddBorderColor) */
#define TABBAR_BORDERS    0x1417A43E0ULL   /* the colour TabItem.BackColor, Border.TabBar */
#define TABITEM_BORDERS   0x1417A4FD0ULL   /* the colours TabItem.*, Border.TabItem_Active, Border.TabItem_Inactive */
#define PANEL_BORDER_TAIL 0x1415D052CULL   /* the end of the document panels' start (0x1415D0070): Borders.DocumentPanel */
#define COLORS_SECTION_CALL 0x14167E671ULL /* the call that registers "Skins/Custom/Colors" */

typedef struct { u32 *data; int count, cap, grow, pad; } BSide;
typedef struct { BSide side[4]; } BSides;
typedef struct { int active, pad0; u64 name; u32 color, def; int version, pad1; } GColor;
typedef struct { u64 name; GColor *colors; int count, cap, grow, pad; } GGroup;
typedef struct { void **vtbl; GGroup *groups; int count, cap, grow, pad; } GPrefs;

static const u64 k_borderHooks[5] = { COLORS_SECTION_CALL, REGISTER_BORDER, ADD_BORDER_COLOR, ADD_BORDER_COLOR4, COLOR_POST_CHANGE };

/* 1 when every byte that differs from the loaded image is in the two slots or (with borders) the five hooked places */
static int only_changes(int slots, int borders)
{
    for (u64 i = 0; i < g_exeSize; i++) {
        if (g_exe[i] == g_pristine[i]) continue;
        u64 a = EXE_BASE + i;
        int ok = 0;
        if (slots && ((a >= SLOT_REPARENT && a < SLOT_REPARENT + 8) || (a >= SLOT_IN_PLACE && a < SLOT_IN_PLACE + 8))) ok = 1;
        for (int k = 0; borders && k < 5; k++) if (a >= k_borderHooks[k] && a < k_borderHooks[k] + 5) ok = 1;
        if (!ok) { printf("      unexpected change at %#lx\n", (unsigned long)a); return 0; }
    }
    return 1;
}
/* the five places point to the plugin's stubs (a call and four jumps), and the stubs to the plugin */
static int hooks_in_place(void)
{
    for (int k = 0; k < 5; k++) {
        u8 *p = (u8 *)k_borderHooks[k];
        if (p[0] != (k ? 0xE9 : 0xE8)) return 0;
        u8 *stub = p + 5 + *(int32_t *)(p + 1);
        if (stub[0] != 0xFF || stub[1] != 0x25 || !in_plugin(*(u64 *)(stub + 6))) return 0;
    }
    return 1;
}

/* ---- the editor's preferences and GUI, as when it starts ---------------------------------------- */
static struct { char file[256]; u8 *module; } g_saved[16];
static int g_nsaved;
MSABI static void fake_MetaSave(u64 *err, const char *file, u64 *meta)
{
    if (g_nsaved < 16) { snprintf(g_saved[g_nsaved].file, 256, "%s", file); g_saved[g_nsaved].module = (u8 *)meta[1]; g_nsaved++; }
    printf("    saved %s\n", file);
    *err = 0;
}
static char g_posted[8][64];
static int g_nposted;
MSABI static int fake_PostMessage(int a, u64 msg, int b)
{
    (void)a; (void)b;
    if (g_nposted < 8) snprintf(g_posted[g_nposted++], 64, "%s", id_text(msg));
    return 1;
}
static int posted(const char *m) { for (int i = 0; i < g_nposted; i++) if (!strcmp(g_posted[i], m)) return 1; return 0; }

static int module_count(void) { u8 *l = *(u8 **)PREF_MODULES; return l ? *(int *)(l + 8) : 0; }
static u8 *module_at(int i) { return (*(u8 ***)*(u8 **)PREF_MODULES)[i]; }
static const char *module_name(u8 *m) { return id_text(*(u64 *)(m + 8)); }
static int module_sections(u8 *m) { return *(int *)(m + 0x18); }
static u8 *module_section(u8 *m, int i) { return (*(u8 ***)(m + 0x10))[i]; }
static u8 *module_named(const char *n) { for (int i = 0; i < module_count(); i++) if (!strcmp(module_name(module_at(i)), n)) return module_at(i); return 0; }
static u8 *pref_section(const char *name) { return ((u8 *(MSABI *)(void *, u64))FIND_PREF_SECTION)(0, ident(name)); }
static GPrefs *section_object(const char *name) { u8 *s = pref_section(name); return s ? *(GPrefs **)(s + 8) : 0; }
static BSides *border(const char *name) { return ((BSides *(MSABI *)(u64))GET_BORDER_SIDES)(ident(name)); }
static GGroup *find_group(GPrefs *p, const char *name)
{
    for (int g = 0; g < p->count; g++) if (!strcmp(id_text(p->groups[g].name), name)) return &p->groups[g];
    return 0;
}
static GColor *find_color(GPrefs *p, const char *name)
{
    for (int g = 0; g < p->count; g++)
        for (int c = 0; c < p->groups[g].count; c++)
            if (!strcmp(id_text(p->groups[g].colors[c].name), name)) return &p->groups[g].colors[c];
    return 0;
}
static int total_colors(GPrefs *p) { int n = 0; for (int g = 0; g < p->count; g++) n += p->groups[g].count; return n; }
static u32 line(const char *b, int side, int i) { BSides *s = border(b); return s && i < s->side[side].count ? s->side[side].data[i] : 0xDEADBEEF; }
static int lines_are(const char *b, int side, int n, const u32 *v)
{
    BSides *s = border(b);
    if (!s || s->side[side].count != n) return 0;
    for (int i = 0; i < n; i++) if (s->side[side].data[i] != v[i]) return 0;
    return 1;
}

/* the end of the document panels' start (registers Borders.DocumentPanel), run with that function's own frame:
   push rbx, rbp, rsi, rdi; sub rsp,48h; then its code from the border on (it returns to the caller) */
static void run_panel_border(void)
{
    static u8 *thunk;
    if (!thunk) {
        thunk = mmap(0, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        static const u8 code[] = { 0x53, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x48, 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 };
        memcpy(thunk, code, sizeof code);
        *(u64 *)(thunk + 10) = PANEL_BORDER_TAIL;
    }
    ((fn_void)thunk)();
}

static void register_editor_borders(void)
{
    ((fn_void)SKIN_BORDERS)();
    ((fn_void)TABBAR_BORDERS)();
    ((fn_void)TABITEM_BORDERS)();
    run_panel_border();
}

/* the preferences, the GUI colours service (with the plugin: its section too) and the borders service */
static void start_prefs(void)
{
    static char base[] = "UserData/Harness/";
    write_jmp(META_SAVE, (void *)fake_MetaSave);
    write_jmp(POST_MESSAGE, (void *)fake_PostMessage);
    *(u32 *)BASE_FOLDER_SET = 1;
    *(char **)BASE_FOLDER = base;
    ((fn_void)PREFS_INIT)();
}
static void start_borders_service(void)
{
    static u8 types[2][0x80];
    *(int *)(types[0] + 8) = 5;                          /* kind: class */
    *(int *)(types[1] + 8) = 5;
    *(u64 *)GUI_REGISTER_TYPE = (u64)types[0];
    *(u64 *)GUI_REGISTER_REF = (u64)types[1];
    ((fn_void)GUI_INTERFACES)();
    ((fn_void)GUI_REGISTER)();
    ((fn_void)GUI_BORDERS_START)();
}
static void start_gui(void)
{
    start_prefs();
    ((fn_void)GUI_COLORS_START)();
    start_borders_service();
}

static const u32 k_panelLT[4] = { 0xFFD4D0C8, 0xFFFFFFFF, 0xFFD4D0C8, 0xFFD4D0C8 };   /* left and top, outermost first */
static const u32 k_panelRB[4] = { 0xFF404040, 0xFF808080, 0xFFD4D0C8, 0xFFD4D0C8 };   /* right and bottom */
static const char *const k_panelNames[16] = {
    "Borders.DocumentPanel.Left.1", "Borders.DocumentPanel.Left.2", "Borders.DocumentPanel.Left.3", "Borders.DocumentPanel.Left.4",
    "Borders.DocumentPanel.Top.1", "Borders.DocumentPanel.Top.2", "Borders.DocumentPanel.Top.3", "Borders.DocumentPanel.Top.4",
    "Borders.DocumentPanel.Right.1", "Borders.DocumentPanel.Right.2", "Borders.DocumentPanel.Right.3", "Borders.DocumentPanel.Right.4",
    "Borders.DocumentPanel.Bottom.1", "Borders.DocumentPanel.Bottom.2", "Borders.DocumentPanel.Bottom.3", "Borders.DocumentPanel.Bottom.4" };
static int panel_lines_default(void)
{
    return lines_are("Borders.DocumentPanel", 0, 4, k_panelLT) && lines_are("Borders.DocumentPanel", 1, 4, k_panelLT) &&
           lines_are("Borders.DocumentPanel", 2, 4, k_panelRB) && lines_are("Borders.DocumentPanel", 3, 4, k_panelRB);
}

static GPrefs *g_bp;    /* the plugin's section object */
static void test_borders_section(void)
{
    printf("[10] the GUI starts: the preferences, the GUI colours service (its section, then the plugin's), the borders service\n");
    g_logLen = 0; g_logText[0] = 0;
    start_gui();
    GPrefs *colors = section_object("Skins/Custom/Colors");
    g_bp = section_object("Skins/Custom/Borders");
    CHECK(colors && *(GPrefs **)GUI_COLORS == colors && colors->vtbl == (void **)COLOR_PREFS_VTBL,
          "the editor's section \"Skins/Custom/Colors\" is there: its object is the GUI colours, with the editor's vtable");
    CHECK(g_bp && g_bp != colors && g_bp->count == 0, "the plugin's section \"Skins/Custom/Borders\" is there, with an object of its own, empty");
    CHECK(g_bp && in_plugin((u64)g_bp->vtbl) && g_bp->vtbl[0] == ((void **)COLOR_PREFS_VTBL)[0] &&
          g_bp->vtbl[1] == ((void **)COLOR_PREFS_VTBL)[1] && in_plugin((u64)g_bp->vtbl[2]),
          "its object is a CGuiColorPreferences made by the editor's create function, with a copy of the vtable whose "
          "\"set defaults\" is the plugin's");
    u8 *eg = module_named("EngineGUI"), *qm = module_named("Sam2017_EditorToolsQOLpatches");
    int egOk = eg && module_sections(eg) >= 1, qOk = qm && module_sections(qm) == 1 &&
               *(u64 *)module_section(qm, 0) == ident("Skins/Custom/Borders");
    for (int i = 0; eg && i < module_sections(eg); i++) if (*(u64 *)module_section(eg, i) == ident("Skins/Custom/Borders")) egOk = 0;
    CHECK(egOk && qOk, "two modules: \"EngineGUI\" (the editor's section, not the plugin's) and \"Sam2017_EditorToolsQOLpatches\" "
                       "(only \"Skins/Custom/Borders\")");
    CHECK(log_has("] Preferences section \"Skins/Custom/Borders\" added, kept in Sam2017_EditorToolsQOLpatches.prefs: no saved colours yet\r\n"),
          "logged: section added, no saved colours yet");
    CHECK(*(u32 *)BORDER_REGISTRY != 0, "the borders service is up");
}

static void test_borders_registered(void)
{
    printf("[11] the editor makes its borders (skin, tab bar, tab items, document panels): every line gets an entry, the lines keep the editor's colours\n");
    register_editor_borders();
    CHECK(panel_lines_default(), "Borders.DocumentPanel: left and top D4D0C8 FFFFFF D4D0C8 D4D0C8, right and bottom 404040 808080 D4D0C8 "
                                 "D4D0C8 (outermost first), as the editor gives them");
    GGroup *g = find_group(g_bp, "Borders.DocumentPanel");
    int ok = g && g->count == 16;
    for (int i = 0; ok && i < 16; i++) {
        const u32 v = (i < 8 ? k_panelLT : k_panelRB)[i % 4];
        GColor *c = &g->colors[i];
        if (strcmp(id_text(c->name), k_panelNames[i]) || c->color != v || c->def != v || c->version != 1 || c->active != 1) ok = 0;
    }
    CHECK(ok, "group \"Borders.DocumentPanel\": 16 colours Borders.DocumentPanel.Left.1 .. Bottom.4, each with the editor's colour as "
              "value and default, active");
    GGroup *t = find_group(g_bp, "Border.Thin");
    CHECK(t && t->count == 4 && !strcmp(id_text(t->colors[0].name), "Border.Thin.Left.1") &&
          !strcmp(id_text(t->colors[3].name), "Border.Thin.Bottom.1") && t->colors[2].def == 0xFF000000,
          "Border.Thin (one AddBorderColor4): Left.1, Top.1, Right.1, Bottom.1, black");
    GGroup *m3 = find_group(g_bp, "Border.M3D_In");
    CHECK(m3 && m3->count == 8 && !strcmp(id_text(m3->colors[4].name), "Border.M3D_In.Left.2") && m3->colors[4].def == 0xFF404040 &&
          line("Border.M3D_In", 0, 1) == 0xFF404040, "Border.M3D_In (two AddBorderColor4): 8 colours, Left.2 = 404040 as the line");
    CHECK(find_group(g_bp, "Border.TabBar") && find_color(g_bp, "Border.TabBar.Top.2") && find_group(g_bp, "Border.TabItem_Active") &&
          find_color(g_bp, "Border.TabItem_Inactive.Top.1") && !find_group(g_bp, "Border.None"),
          "Border.TabBar, Border.TabItem_Active and _Inactive have theirs; Border.None (no lines) has none");
    int lines = 0, nb = 0;
    const char *names[] = { "Border.None", "Border.Thin", "Border.Thin_Bright", "Border.Thin_Invisible", "Border.Thin_3D",
                            "Border.Splitter_LightV", "Border.S3D_Out", "Border.S3D_In", "Border.M3D_Out", "Border.M3D_In", "Border.Test",
                            "Border.Test_Thin", "Border.TabBar", "Border.TabItem_Active", "Border.TabItem_Inactive", "Borders.DocumentPanel" };
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        BSides *s = border(names[i]);
        if (!s) continue;
        nb++;
        for (int k = 0; k < 4; k++) lines += s->side[k].count;
    }
    CHECK(total_colors(g_bp) == lines, "one entry per line: %d lines in %d borders, %d entries in %d groups", lines, nb, total_colors(g_bp),
          g_bp->count);
    GPrefs *colors = section_object("Skins/Custom/Colors");
    int mine = 0;
    for (int i = 0; i < colors->count; i++) if (strstr(id_text(colors->groups[i].name), "Border")) mine++;
    CHECK(!mine && find_color(colors, "TabItem.BackColor") && find_color(colors, "TabItem.TextActiveColor"),
          "the editor's colours have none of them (and the tab colours the editor registered on the way are there)");
}

static void test_borders_change(void)
{
    printf("[12] a colour changed in Preferences (CGuiColorPreferences::mdPostChange): the border's line gets it at once\n");
    GColor *c = find_color(g_bp, "Borders.DocumentPanel.Right.1"), *c2 = find_color(g_bp, "Borders.DocumentPanel.Left.2");
    c->color = 0xFF317787;
    c2->color = 0x00FFFFFF;
    g_nposted = 0;
    u64 member[2] = { 0, 0 }, object[2] = { 0, (u64)g_bp };
    int r = ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(g_bp, member, object);
    CHECK(r == 1 && posted("Message.ColorShemeChanged"), "the editor's mdPostChange ran (it posted \"Message.ColorShemeChanged\")");
    CHECK(line("Borders.DocumentPanel", 2, 0) == 0xFF317787 && line("Borders.DocumentPanel", 0, 1) == 0x00FFFFFF,
          "Borders.DocumentPanel: the outermost right line is 317787, the second left line has alpha 0 (the editor does not draw it)");
    CHECK(line("Borders.DocumentPanel", 2, 1) == 0xFF808080 && line("Borders.DocumentPanel", 0, 0) == 0xFFD4D0C8 &&
          line("Border.Thin", 0, 0) == 0xFF000000, "the other lines and borders are as they were");
    GPrefs *colors = section_object("Skins/Custom/Colors");
    GColor *tab = find_color(colors, "TabItem.BackColor");
    u32 old = tab->color;
    tab->color = 0xFF222222;
    ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(colors, member, object);
    CHECK(((u32 (MSABI *)(u64))GET_COLOR)(ident("TabItem.BackColor")) == 0xFF222222 && line("Borders.DocumentPanel", 2, 0) == 0xFF317787,
          "a change of the editor's colours (Skins/Custom/Colors) works as before, and the borders keep their colours");
    tab->color = old;
}

static void test_borders_default(void)
{
    printf("[13] Default (the section's \"set defaults\", through its vtable as the Default button runs it): the lines get the editor's colours again\n");
    ((void (MSABI *)(void *))g_bp->vtbl[2])(g_bp);
    CHECK(panel_lines_default(), "Borders.DocumentPanel as the editor gives it");
    CHECK(find_color(g_bp, "Borders.DocumentPanel.Right.1")->color == 0xFF404040 && find_color(g_bp, "Borders.DocumentPanel.Left.2")->color ==
          0xFFFFFFFF, "and so are its entries");
}

static void test_borders_saved(void)
{
    printf("[14] saved colours: a border made again (as at the next start, its colours read from the file) gets them at once\n");
    int before = total_colors(g_bp);
    find_color(g_bp, "Border.TabBar.Top.1")->color = 0xFF102030;
    BSides *old = border("Border.TabBar");
    ((fn_void)TABBAR_BORDERS)();
    CHECK(border("Border.TabBar") != old && line("Border.TabBar", 1, 0) == 0xFF102030 && line("Border.TabBar", 1, 1) == 0xFFD4D0C8,
          "the new Border.TabBar: Top.1 = 102030 (saved), Top.2 = D4D0C8 (the editor's)");
    CHECK(total_colors(g_bp) == before && find_color(g_bp, "Border.TabBar.Top.1")->def == 0xFFD4D0C8,
          "no new entries; the entry keeps its value and the editor's colour as default");
    u64 member[2] = { 0, 0 }, object[2] = { 0, 0 };
    find_color(g_bp, "Border.TabBar.Top.2")->color = 0xFF405060;
    ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(g_bp, member, object);
    CHECK(line("Border.TabBar", 1, 1) == 0xFF405060 && old->side[1].data[1] == 0xFFD4D0C8,
          "a change goes to the new lists (the replaced ones are left alone)");
}

static void test_borders_files(void)
{
    printf("[15] saving the preferences (as the editor does when it closes or the Preferences are accepted): one file per module\n");
    g_nsaved = 0;
    int r = ((int (MSABI *)(const char *))SAVE_ALL_PREFS)("Prefs");
    int eg = -1, q = -1;
    for (int i = 0; i < g_nsaved; i++) {
        if (!strcmp(g_saved[i].file, "UserData/Harness/Prefs/EngineGUI.prefs")) eg = i;
        if (!strcmp(g_saved[i].file, "UserData/Harness/Prefs/Sam2017_EditorToolsQOLpatches.prefs")) q = i;
    }
    CHECK(r && g_nsaved == module_count() && eg >= 0 && q >= 0, "%d files, among them UserData/Harness/Prefs/EngineGUI.prefs and "
                                                                "UserData/Harness/Prefs/Sam2017_EditorToolsQOLpatches.prefs", g_nsaved);
    int egOk = eg >= 0, qOk = q >= 0 && module_sections(g_saved[q].module) == 1 &&
                         *(u64 *)module_section(g_saved[q].module, 0) == ident("Skins/Custom/Borders") &&
                         *(GPrefs **)(module_section(g_saved[q].module, 0) + 8) == g_bp;
    for (int i = 0; egOk && i < module_sections(g_saved[eg].module); i++) {
        u8 *s = module_section(g_saved[eg].module, i);
        if (*(u64 *)s == ident("Skins/Custom/Borders") || *(GPrefs **)(s + 8) == g_bp) egOk = 0;
    }
    CHECK(qOk && egOk, "Sam2017_EditorToolsQOLpatches.prefs has the section \"Skins/Custom/Borders\" (its object); "
                       "EngineGUI.prefs has nothing of the plugin");
}

static void run_borders(void)
{
    test_borders_section();
    test_borders_registered();
    test_borders_change();
    test_borders_default();
    test_borders_saved();
    test_borders_files();
}

/* without the plugin: the editor's borders, no "Skins/Custom/Borders" */
static void run_borders_baseline(void)
{
    printf("[*] without the plugin: the GUI starts, the editor makes its borders\n");
    start_gui();
    register_editor_borders();
    CHECK(section_object("Skins/Custom/Colors") && !pref_section("Skins/Custom/Borders") && !module_named("Sam2017_EditorToolsQOLpatches"),
          "the editor's section only");
    CHECK(panel_lines_default(), "Borders.DocumentPanel as the editor gives it");
}

/* borders made before the plugin's section exists: the section takes them in when it is set */
static void run_borders_order(void)
{
    printf("[*] borders made before the GUI colours service starts (the plugin's section takes them in when it is set)\n");
    g_dllMain(g_plugin, 1, (void *)1);
    start_editor_runtime();
    start_prefs();
    start_borders_service();
    ((fn_void)SKIN_BORDERS)();
    CHECK(line("Border.S3D_Out", 0, 0) == 0xFFEAEAE4 && line("Border.S3D_Out", 2, 0) == 0xFF404040, "Border.S3D_Out as the editor gives it");
    g_logLen = 0; g_logText[0] = 0;
    ((fn_void)GUI_COLORS_START)();
    g_bp = section_object("Skins/Custom/Borders");
    GGroup *g = find_group(g_bp, "Border.S3D_Out");
    const char *skin[] = { "Border.None", "Border.Thin", "Border.Thin_Bright", "Border.Thin_Invisible", "Border.Thin_3D",
                           "Border.Splitter_LightV", "Border.S3D_Out", "Border.S3D_In", "Border.M3D_Out", "Border.M3D_In",
                           "Border.Test", "Border.Test_Thin" };
    int lines = 0;
    for (size_t i = 0; i < sizeof skin / sizeof *skin; i++) for (int k = 0; k < 4; k++) lines += border(skin[i])->side[k].count;
    CHECK(g && g->count == 4 && g->colors[0].def == 0xFFEAEAE4 && g->colors[2].color == 0xFF404040 && total_colors(g_bp) == lines,
          "its section has their entries (%d for %d lines, Border.S3D_Out's among them) with the editor's colours", total_colors(g_bp), lines);
    CHECK(log_has("] Preferences section \"Skins/Custom/Borders\" added, kept in Sam2017_EditorToolsQOLpatches.prefs: no saved colours yet"),
          "logged");
    find_color(g_bp, "Border.S3D_Out.Right.1")->color = 0xFF000080;
    u64 member[2] = { 0, 0 }, object[2] = { 0, 0 };
    ((int (MSABI *)(void *, void *, void *))COLOR_POST_CHANGE)(g_bp, member, object);
    CHECK(line("Border.S3D_Out", 2, 0) == 0xFF000080 && line("Border.S3D_Out", 0, 0) == 0xFFEAEAE4, "a change goes to the border");
    register_editor_borders();
    CHECK(panel_lines_default() && find_group(g_bp, "Borders.DocumentPanel")->count == 16, "the borders made later get theirs as well");
}
