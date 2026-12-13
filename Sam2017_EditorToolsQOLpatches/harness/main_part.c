/* ------------------------------------------------------------------ */

static void restore_bytes(u64 at, const u8 *orig, int n) { memcpy((void *)at, orig, n); }

int main(int argc, char **argv)
{
    const char *exePath = argc > 1 ? argv[1] : "Sam2017_SeriousEditor.exe";
    const char *pluginPath = argc > 2 ? argv[2] : "Sam2017_EditorToolsQOLpatches.asi";
    const char *mode = argc > 3 ? argv[3] : "full";
    setvbuf(stdout, 0, _IONBF, 0);

    struct sigaction sa = { 0 };
    sa.sa_sigaction = on_crash; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGBUS, &sa, 0); sigaction(SIGFPE, &sa, 0);

    load_editor(exePath);
    map_pristine();
    setup_teb();
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\Sam2017_SeriousEditor.exe", g_exePathW, 512);
    utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\plugins\\Sam2017_EditorToolsQOLpatches.asi", g_selfPathW, 512);
    if (strcmp(mode, "baseline")) g_plugin = load_plugin(pluginPath, &g_pluginSize);
    printf("editor mapped at %p, plugin at %p\n", (void *)g_exe, (void *)g_plugin);

    if (!strcmp(mode, "full")) {
        run_full();
    } else if (!strcmp(mode, "baseline")) {
        run_baseline();
        run_borders_baseline();
    } else if (!strcmp(mode, "order")) {
        run_borders_order();
    } else if (!strcmp(mode, "late")) {
        printf("[*] loaded after the program started: the reparent fix still works (the slots are read when a tool starts), "
               "the border colours come too late\n");
        *(u64 *)GUI_COLORS = 0x1234567890ULL;               /* the GUI colours service has started */
        g_dllMain(g_plugin, 1, 0);
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots 0x142622060 and 0x142622180)"), "the reparent fix applied");
        CHECK(log_has("] NOT APPLIED (GUI border colours): It was loaded after the editor had set up its GUI colours and borders, "
                      "too late for them."), "the border colours: not applied, and why");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "\n\nGUI border colours: It was loaded after") &&
              strstr(g_lastBox, "The program continues with the other change of this mod."), "one message box says so");
        *(u64 *)GUI_COLORS = 0;
        CHECK(only_changes(1, 0) && in_plugin(*(u64 *)SLOT_REPARENT), "only the two slots changed");
    } else if (!strcmp(mode, "twice")) {
        printf("[*] two copies of the plugin\n");
        g_dllMain(g_plugin, 1, (void *)1);
        u64 s1 = *(u64 *)SLOT_REPARENT, s2 = *(u64 *)SLOT_IN_PLACE;
        u8 h[5][5];
        for (int k = 0; k < 5; k++) memcpy(h[k], (void *)k_borderHooks[k], 5);
        u32 sz2; u8 *second = load_plugin(pluginPath, &sz2);
        g_logLen = 0; g_logText[0] = 0;
        g_dllMain(second, 1, (void *)1);
        CHECK(log_has("already applied by another copy of this plugin, skipped"), "second copy skips (environment variable)");
        int same = 1;
        for (int k = 0; k < 5; k++) if (memcmp(h[k], (void *)k_borderHooks[k], 5)) same = 0;
        CHECK(*(u64 *)SLOT_REPARENT == s1 && *(u64 *)SLOT_IN_PLACE == s2 && same && g_boxes == 0,
              "the first copy's slots and hooks kept, no message box");
        printf("[*] ... and without the environment variable (another process environment): it sees its stubs\n");
        env_set("SAM2017_EditorToolsQOLpatches", 0);
        g_logLen = 0; g_logText[0] = 0;
        g_dllMain(second, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): Another copy of this plugin already changed the program for them."),
              "the border colours: another copy's stubs recognised");
        same = 1;
        for (int k = 0; k < 5; k++) if (memcmp(h[k], (void *)k_borderHooks[k], 5)) same = 0;
        CHECK(same, "the hooks are left as the first copy made them");
    } else if (!strcmp(mode, "conflict")) {
        printf("[*] another mod already replaced the Reparent tool's slot\n");
        *(u64 *)SLOT_REPARENT = 0x140001000ULL;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (Skeleton editor, Reparent with several bones selected): The program data it changes was already "
                      "changed by something else (at 0x142622060)"), "conflict reported with its address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (the call at"), "the border colours applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "The program continues with the other change of this mod."), "user told with a message box");
        *(u64 *)SLOT_REPARENT = ORIG_REPARENT;
        CHECK(only_changes(0, 1) && hooks_in_place(), "only the border colours' five places changed");
    } else if (!strcmp(mode, "conflictb")) {
        printf("[*] another mod already changed one of the places the border colours change (AddBorderColor)\n");
        u8 orig[5];
        memcpy(orig, (void *)ADD_BORDER_COLOR, 5);
        *(u8 *)ADD_BORDER_COLOR = 0xE9;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): The program code it changes was already changed by something else (at "
                      "0x141655590)"), "conflict reported with its address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots"), "the reparent fix applied all the same");
        CHECK(g_boxes == 1, "user told with a message box");
        restore_bytes(ADD_BORDER_COLOR, orig, 5);
        CHECK(only_changes(1, 0), "only the two slots changed");
    } else if (!strcmp(mode, "relied")) {
        printf("[*] code the reparent fix relies on was changed (the editor's Reparent)\n");
        *(u8 *)0x1419EE100ULL ^= 1;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (Skeleton editor, Reparent with several bones selected): This version of the editor is not "
                      "compatible with it: the program code it relies on is different (the editor's Reparent") &&
              log_has(": the function at 0x1419ee000, hash "), "reported, with the function's address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (the call at"), "the border colours applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible") &&
              strstr(g_lastBox, "The program continues with the other change of this mod."), "user told with a message box");
        *(u8 *)0x1419EE100ULL ^= 1;
        CHECK(only_changes(0, 1) && hooks_in_place(), "only the border colours' five places changed");
    } else if (!strcmp(mode, "reliedb")) {
        printf("[*] code the border colours rely on was changed (the border drawing)\n");
        *(u8 *)0x1416558C0ULL ^= 1;
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): This version of the editor is not compatible with it: the program code "
                      "it relies on is different (border drawing (reads the colour lists))") &&
              log_has(": the function at 0x1416558a0, hash "), "reported, with the function's address");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots"), "the reparent fix applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible"), "user told with a message box");
        *(u8 *)0x1416558C0ULL ^= 1;
        CHECK(only_changes(1, 0), "only the two slots changed");
    } else if (!strcmp(mode, "game")) {
        printf("[*] loaded by the game, Sam2017_Unrestricted.exe\n");
        utf8_to_w("C:\\Games\\Serious Sam Fusion 2017\\Bin\\x64\\Sam2017_Unrestricted.exe", g_exePathW, 512);
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("nothing to do: Sam2017_Unrestricted.exe is the game, these changes are for the editor"),
              "logs 'nothing to do' for the game");
        CHECK(g_boxes == 0 && g_nprot == 0, "no message box, nothing changed");
    } else if (!strcmp(mode, "wrongbuild")) {
        /* a build it was not made from (another date and checksum) with the same code: it finds what it uses */
        printf("[*] another build of Sam2017_SeriousEditor.exe with the same code\n");
        u32 ts0 = *(u32 *)(g_exe + pe_nt(g_exe) + 8), ck0 = *(u32 *)(g_exe + pe_nt(g_exe) + 24 + 64);
        *(u32 *)(g_exe + pe_nt(g_exe) + 8) = 0x5D000000;
        *(u32 *)(g_exe + pe_nt(g_exe) + 24 + 64) ^= 0x10101;
        g_dllMain(g_plugin, 1, (void *)1);
        *(u32 *)(g_exe + pe_nt(g_exe) + 8) = ts0;                 /* (for the comparison with the original below) */
        *(u32 *)(g_exe + pe_nt(g_exe) + 24 + 64) = ck0;
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots 0x142622060 and 0x142622180)") &&
              log_has("] applied to Sam2017_SeriousEditor.exe (the call at 0x14167e671 and the functions at "),
              "both changes applied, at the same places");
        CHECK(g_boxes == 0, "no message box");
        CHECK(only_changes(1, 1) && hooks_in_place() && in_plugin(*(u64 *)SLOT_REPARENT), "the slots and the five places changed");
    } else if (!strcmp(mode, "noplace")) {
        /* the editor's code changed where the border colours look for a place (their string "Skins/Custom/Colors"):
           they are not applied, the reparent fix is */
        printf("[*] the string of the GUI colours' section is different\n");
        u8 *str = (u8 *)memmem(g_exe + 0x2000000, 0x1000000, "Skins/Custom/Colors", 20);
        CHECK(str != 0, "the string found in the editor (%p)", str);
        if (str) str[6] = 'k';
        g_dllMain(g_plugin, 1, (void *)1);
        CHECK(log_has("NOT APPLIED (GUI border colours): This version of the editor is not compatible with it: a place it uses "
                      "was not found (str_SkinsCustomColors)"), "the border colours: not applied, the place named");
        CHECK(log_has("] applied to Sam2017_SeriousEditor.exe (vtable slots"), "the reparent fix applied all the same");
        CHECK(g_boxes == 1 && strstr(g_lastBox, "not compatible") &&
              strstr(g_lastBox, "The program continues with the other change of this mod."), "user told with a message box");
        if (str) str[6] = 'C';
        CHECK(only_changes(1, 0), "only the two slots changed");
    } else {
        printf("unknown mode %s\n", mode);
        return 2;
    }
    if (g_logLen) printf("  plugin log:\n%s", g_logText);
    printf("%s: %d failure(s)\n", mode, g_failures);
    return g_failures ? 1 : 0;
}
