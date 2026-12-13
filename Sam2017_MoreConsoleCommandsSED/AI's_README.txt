# Sam2017_MoreConsoleCommandsSED.asi

ASI plugin for Serious Sam Fusion 2017: Serious Editor (`Sam2017_SeriousEditor.exe`) and the game
(`Sam2017_Unrestricted.exe`). It was made from the builds of 7 June 2019, 19 November 2026 and 27 November 2026, and
it is not tied to them: it finds what it uses in the program it is loaded into (see "Compatibility" below). It:

- declares 97 console variables whose code is in the program but which its console does not know (40 of them are
  saved to the .ini);
- adds the console function `daDumpAtlases()`;
- makes the program's testing functions `tstReportSuccess()` and `tstReportFailure()` console functions;
- lets world scripts call `sdbDebugBreak()`, the break of the program's script debugger;
- makes `res_bSaveInTextFormat` also save worlds (.wld) completely in text (editor);
- adds the command "Code name" (Ctrl+Shift+Alt+C), which shows the metadata, the enum and flags values and the
  Rendering menu by their code names (editor);
- adds its own console variable `asi_ns_bSignatures` (editor): at 0 the editor saves files without their signature.

**It adds no text of its own to the program.** The only names it supplies are those of the console variables, of
`daDumpAtlases` and of `sdbDebugBreak`. The description of `asi_ns_bSignatures` is in a help file that comes with it
(`Help/Cvars/ASI_cvars.xml`), which the program reads like its own. Everything else its declarations and its command use (the type names,
"min"/"max" and their values, the empty description, the command's name "Code name", the names of the testing
functions) is a string of the program itself, with one exception: the value "0.5" (the min of `fnt_fConsoleFontScale`)
is the plugin's own copy, because the program's "0.5" cannot be found the same way in every build. The descriptions the console shows are the program's own, from its help
files, or none. It writes nothing to the console: what it did goes to its log file only.

## Changes

**11 December 2026**
- **No longer tied to the three builds.** The plugin no longer recognizes the exe by its date and checksum. It finds
  everything it uses in the program it is loaded into: each place by a pattern of the code around it (with the bytes
  that differ between builds, and those the plugins of the set change, left out), through the program's type
  descriptions (the declaration tables), or from a place found before. Then it checks every function it calls,
  changes or relies on: the whole function must be the same code as in one of the builds it was made from (a hash
  of it, with the addresses that differ between builds left out, and the bytes the plugins of the set change). An
  update of the program that leaves those functions as they were does not stop it. If a place is not found exactly
  once, or one of those functions is different, it changes nothing and says so in a message box:
  "This version of the program is not compatible with it: ... The program may have been updated; the plugin needs an
  update for it." A console variable that is not found is only not declared (the lobby test variables of the 2026
  builds, for example), and one that the program declares itself is left to it.
- **`tstStartTesting()` and `tstStopTesting()` are no longer made console functions** (they did not work as one would
  expect from the console). The program declares them as before (flags 0: neither the console nor a script can call
  them). `tstReportSuccess()` and `tstReportFailure()` stay console functions.

**8 December 2026**
- **`asi_ns_bSignatures`** (editor), a BOOL console variable of the plugin's own, 1 by default. At 0 the editor saves
  files without their signature: the three places you found in the 2022 internal editor (0x140BBC005, 0x140BDB627,
  0x140BDBB97) were found in the three editors the plugin knows, by their code (the same instructions in all four
  exes, see below), and only those three are changed: `E8 xx xx xx xx` to `90 90 90 90 90`, `75 37` to `90 90` and
  `E8 xx xx xx xx` to `90 90 90 90 90`. Setting it back to 1 (any value but 0) puts the original bytes back. Its
  description comes from `Help/Cvars/ASI_cvars.xml` (see below). It is not saved to the .ini: every session starts at
  1. The game has the same signing code but no such variable (the request was for the editor).

**7 December 2026**
- **The executables of 27 November 2026.** The plugin now also works with the editor and the game of 27 November 2026,
  and still with those of 7 June 2019 and 19 November 2026; it recognizes the build. The update changed a few
  functions of the program (none that the plugin uses) and moved almost everything else to other addresses. Every
  address the plugin uses was found again by matching the code of the two November builds function by function, and
  `gen_expect.py` checks all of it in the new exes exactly as in the others (the same code patterns, the same tables,
  the same declarations). Nothing else changed: the same variables, functions and command. The new addresses are in
  the table below and in `src/gen_expect.py`.

**3 December 2026**
- **Code name no longer turns the shader modifiers off.** The engine finds some metadata members by their display
  names. A shader modifier names the shader parameter it changes by that parameter's display name: the Texture
  animator's `tam_idOffsetU`, for example, is "base offset U", the display name of `sp_fBaseOffsetU` of the shader
  parameters. The code that finds that parameter (2026 editor `0x1405368E5`, and similar loops in a few other places)
  compares that name with the display names of the shader's parameters. The versions of 28 November wrote the code
  names into the display names in the metadata while Code name was on, so no parameter had the name the modifier
  looked for, and the modifier changed nothing: the same picture as with the modifier removed, as you saw. Switching
  Code name off wrote the display names back.

  Now the metadata is never changed. The editor gets the name it shows for a member from one function of the
  program, the display-name getter (`0x140B732E0`, used by the property sheets, the property search and the child
  lists). That function now jumps to the plugin's getter, which gives the code name while Code name is on (the first
  versions of the plugin also worked at that getter). The engine's own lookups read the display names in the
  metadata directly, so they always find the real ones.
- **The Rendering menu switches too.** That menu of the views chooses between the name of each of its console
  variables and its label by the same developer flag as the enum values, through a call (`0x1416483CA`) that the
  plugin did not redirect. Now it does: with Code name on, the menu shows the variables' names. The values in its
  submenus (the `TMM_` values under Texture metrics, for example) were already switched.
- **The testing functions** `tstStartTesting()`, `tstStopTesting()`, `tstReportSuccess()` and `tstReportFailure()`
  can be called from the console. The two you named take no arguments. See below.
- **`sdbDebugBreak()`** can be called from world scripts. See below.
- **25 more console variables** (97 in all). The addresses you gave for them are those of the 2026 editor, and all
  were right. Those of the other three exes were found by the code that uses each variable.
  - `md_bPrecaching`, `fnt_fConsoleFontScale`;
  - `spwn_bEnableAutoDespawn`, `cht_bUnlimitedTimeInPast`, `plr_fSpeedOverride`, `ren_bDebugRenderer`,
    `shb_iDumpBuffer`, `shb_iBufferPreview`, `shb_pixPreviewSize`, `ren_bLogScreenshot`, `ren_bDumpFastLights`,
    `vis_iDumpScanBuffer`, `vis_iDumpMirrorSpans`;
  - `men_fMenuScrollSpeedH`, `men_fMenuScrollSpeedV`, `men_fMenuScrollSpacingH`, `men_fMenuScrollSpacingV`,
    `men_fMenuScrollFadeout`, `men_fMenuWobbleOffsetFrequencyX`, `men_fMenuWobbleOffsetFrequencyY`,
    `men_fMenuWobbleOffsetFrequencyZ`, `men_fMenuWobbleAngleFrequencyY`, `men_fMenuWobbleAngleFrequencyZ`,
    `men_fMenuGradient` and `pro_bIsMatch` (`men_bMenuReflection`, `men_fMenuReflectionPlane` and
    `men_fMenuReflectionScale` of that list were already there).
- **37 more are saved** to the .ini (40 in all, column "Saved"): all those you listed, the new ones and the old ones.
- **`prj_bShowAllLevels` is now `prj_iShowAllLevels`**, still INDEX.

**28 November 2026, second update**
- **Code name shows the hidden members again.** Members that have no display name (the editor hides them) get their
  code name too, as in the first version, and appear in the property sheets. Switching back gives each of them the
  same empty name it had, so they are hidden again.
- **The freeze is fixed.** Typing in a search box walks through whole object trees: the property tree's filter box
  checks, for each row, everything under it until something matches, and the search box of the preferences dialog
  searches each object, then everything under it, and builds the whole tree under each result. These walks follow
  each object's child list, then the children's child lists, and so on. They have no depth limit and do not check
  for objects they have already visited.

  A member is in a child list only when its display name is not empty, so the editor's own walks never see the hidden
  members. Some of those point to other objects: every resource, for example, has a hidden pointer to its resource
  file, and a thread of a task pool one back to its pool. Once they had names, the walks went through those pointers
  in circles and never finished. The rest of the editor kept running, so the log went on.

  Now, while such a walk runs, the hidden members have no name again: for the child lists, and for the names the
  property search compares. The walks go through, find and list the same members as with code names off, shown by
  their code names. Two other places that walk whole trees the same way get the same treatment: the file browser's
  list of the resources a file holds, and the search for the row of a value (Message.PleaseShowNode). Everywhere else
  the hidden members stay visible.
  - The limit: on the way down, the walks do not go into hidden members, and the preferences search does not match
    their names. In the property tree, the row of a hidden member (shown when you expand the object that has it) is
    still checked by the filter, by its code name and by what is under it.

**28 November 2026**
- **62 more console variables** (72 in all, table below), in the editor and in the game, wherever the program has code
  that uses them. Each address is the one the program's code reads, checked in all four exes:
  - The addresses of the first list were right for the 2026 editor.
  - Those of the second list are from a build whose data is laid out differently (0x2FD0 to 0x3040 bytes off). For
    example, `dbg_bShowReferences` is at 0x142B08C58 in the 2026 editor, not 0x142B05C78. Each was found again by
    the code that uses it.
  - `men_bTestLobby`, `men_bTestLobbyClient` and `men_bTestLobbyPlayers` exist only in the 2026 builds.
  - `prf_bShowProfiler` is declared by the 2026 builds themselves (as INDEX), so the plugin adds it to the 2019 builds
    only, declared the same way.
  - `men_fMenuHyperbolaNorthOpening` is an on/off integer in the code, so it is declared BOOL.
- **`daDumpAtlases()`**, the program's own atlas dump for every dynamic texture atlas (see below).
- **`res_bSaveInTextFormat` and the world saving.** While it is not 0, worlds are saved as if the byte at 0x140BDCEAA
  were EB instead of 74, as you described ("ren_bSaveInTextFormat" was taken as `res_bSaveInTextFormat`, the only
  variable of that name). See below.
- **No text of its own** (see above). The previous version wrote its own descriptions ("(undocumented)" and the type
  line) into the help records. It also printed the codename mode's on/off in the console. Both are gone.
- **The codename mode** (now the command "Code name", the program's own string):
  - The flags lists show code names too.
  - The property search should no longer crash with it on. The crash could not be reproduced here, but its likely
    cause is gone: the old byte switch made every metadata member answer with its code name, also the members the
    editor hides, which then turned up in the property search. Now only members that have a display name (different
    from the code name) are switched.
- `prj_dgmDecapitatorGripMode` is of a type that the game declares late. The program looks up the type of every cvar
  when it saves its cvars, and a cvar whose type is not declared yet would make that crash. So this variable is
  declared right after the game declares its type, not with the others.

**25 November 2026**
- The plugin also works in `Sam2017_Unrestricted.exe`, both builds.
- New variable `ren_bFreezeVisibility`.

**19 November 2026 build**
- The plugin works with the editor of 19 November 2026 as well as the one of 7 June 2019; it recognizes the build and
  uses its addresses.

## Console variables

| Console variable                    | Type                | Saved | Editor 2019 | Ed. 19 Nov 26 | Ed. 27 Nov 26 | Game 2019   | Game 19 Nov 26 | Game 27 Nov 26 |
|-------------------------------------|---------------------|-------|-------------|---------------|---------------|-------------|----------------|----------------|
| `hud_bShowGeometryInfo`             | BOOL                | no    | 0x142AB9874 | 0x142B1ACA8   | 0x142B1BCA8   | 0x141E14804 | 0x141DAF408    | 0x141DB0408    |
| `res_bSaveInTextFormat`             | INDEX (0..2)        | yes   | 0x141EFB2D8 | 0x141F3C158   | 0x141F3D198   | -           | -              | -              |
| `scr_bUnsecureScripting`            | BOOL                | no    | 0x142A72FD8 | 0x142AD4488   | 0x142AD5488   | 0x141DCB238 | 0x141D65EB8    | 0x141D66EB8    |
| `prj_bUnlockAutoShotgunScope`       | BOOL                | no    | 0x143279248 | 0x1432DA35C   | 0x1432DB35C   | 0x141D87F48 | 0x141D228EC    | 0x141D238EC    |
| `men_bMenuFrame`                    | BOOL                | no    | 0x143289A70 | 0x1432EABA0   | 0x1432EBBB4   | 0x141DA0140 | 0x141D3AB10    | 0x141D3BB24    |
| `prj_bAllowLevelChangeInEditor`     | BOOL                | yes   | 0x143278EAC | 0x1432D9FBC   | 0x1432DAFBC   | -           | -              | -              |
| `fxd_bShowDebug`                    | BOOL                | no    | 0x142AC5C50 | 0x142B27120   | 0x142B28120   | 0x141DFB3A0 | 0x141D96030    | 0x141D97030    |
| `fil_bReportFileOpen`               | BOOL                | no    | 0x1431DE4C8 | 0x14323F988   | 0x143240988   | 0x141E6CF28 | 0x141E07BC8    | 0x141E08BC8    |
| `md_bReportReadStats`               | BOOL                | yes   | 0x1431DE960 | 0x14323FE20   | 0x143240E20   | 0x141EEDBB0 | 0x141E88830    | 0x141E89830    |
| `ren_bFreezeVisibility`             | BOOL                | no    | 0x142AE7DF0 | 0x142B492B0   | 0x142B4A2B0   | 0x141E3BD20 | 0x141DD69C0    | 0x141DD79C0    |
| `vis_bDebugReclassifiedRenderables` | BOOL                | no    | 0x142AAA23C | 0x142B0B70C   | 0x142B0C70C   | 0x141E008CC | 0x141D9B55C    | 0x141D9C55C    |
| `sim_bForceSubStepping`             | BOOL                | no    | 0x142AAA610 | 0x142B0BAE0   | 0x142B0CAE0   | 0x141DF51B0 | 0x141D8FE40    | 0x141D90E40    |
| `sim_fSubStepSize`                  | FLOAT               | no    | 0x1428AE270 | 0x142917280   | 0x142918280   | 0x141CC9D00 | 0x141C6EE00    | 0x141C6FE00    |
| `sim_fSyncRate`                     | FLOAT               | no    | 0x142AAA614 | 0x142B0BAE4   | 0x142B0CAE4   | 0x141DF51B4 | 0x141D8FE44    | 0x141D90E44    |
| `sim_fJogForward`                   | FLOAT               | no    | 0x142AAA618 | 0x142B0BAE8   | 0x142B0CAE8   | 0x141DF51B8 | 0x141D8FE48    | 0x141D90E48    |
| `prf_bRecordFPSData`                | BOOL                | no    | 0x143271C80 | 0x1432D2D58   | 0x1432D3D58   | 0x141D8D548 | 0x141D27EE0    | 0x141D28EE0    |
| `prf_fDataSavingFrequency`          | FLOAT               | yes   | 0x143271C84 | 0x1432D2D5C   | 0x1432D3D5C   | 0x141D8D54C | 0x141D27EE4    | 0x141D28EE4    |
| `hud_bShowCopyright`                | BOOL                | yes   | 0x14327927C | 0x1432DA390   | 0x1432DB390   | 0x141D87F7C | 0x141D22920    | 0x141D23920    |
| `prj_bDisableInGameMenu`            | BOOL                | no    | 0x143279288 | 0x1432DA39C   | 0x1432DB39C   | 0x141D87F88 | 0x141D2292C    | 0x141D2392C    |
| `prj_bDisableConsole`               | BOOL                | no    | 0x14327928C | 0x1432DA3A0   | 0x1432DB3A0   | 0x141D87F8C | 0x141D22930    | 0x141D23930    |
| `prj_bFreezeInfiniteViewBug`        | BOOL                | yes   | 0x143279290 | 0x1432DA3A4   | 0x1432DB3A4   | 0x141D87F90 | 0x141D22934    | 0x141D23934    |
| `prj_bFixInfiniteViewBug`           | BOOL                | yes   | 0x142986C44 | 0x1429E77A4   | 0x1429E87A4   | 0x141C9BBB4 | 0x141C42BF4    | 0x141C43BF4    |
| `inp_bDebugTouchHUD`                | BOOL                | no    | 0x143289620 | 0x1432EA758   | 0x1432EB758   | 0x141D9FCE0 | 0x141D3A6B8    | 0x141D3B6B8    |
| `prj_bDebugNotifications`           | BOOL                | no    | 0x14328D380 | 0x1432EE638   | 0x1432EF638   | 0x141DA3F88 | 0x141D3EA90    | 0x141D3FA90    |
| `crm_fReportCachingTime`            | FLOAT               | no    | 0x142A60028 | 0x142AC14E8   | 0x142AC24E8   | 0x141DB1478 | 0x141D4B928    | 0x141D4C928    |
| `crm_iPreviewTileBoxes`             | INDEX               | no    | 0x142A6002C | 0x142AC14EC   | 0x142AC24EC   | 0x141DB147C | 0x141D4B92C    | 0x141D4C92C    |
| `shb_bShowOccludees`                | INDEX               | no    | 0x142A83130 | 0x142AE4600   | 0x142AE5600   | 0x141DF6310 | 0x141D90FB0    | 0x141D91FB0    |
| `shb_bFastSort`                     | BOOL                | no    | 0x142A83138 | 0x142AE4608   | 0x142AE5608   | 0x141DF6318 | 0x141D90FB8    | 0x141D91FB8    |
| `men_fNetricsaOverlayGain`          | FLOAT               | no    | 0x142993220 | 0x1429F3F14   | 0x1429F4F14   | 0x141CAB620 | 0x141C527E4    | 0x141C537E4    |
| `men_fNetricsaOverlaySpeed`         | FLOAT               | no    | 0x142993224 | 0x1429F3F18   | 0x1429F4F18   | 0x141CAB624 | 0x141C527E8    | 0x141C537E8    |
| `inp_fCutSceneHoldToSkipDuration`   | FLOAT               | no    | 0x142989334 | 0x1429E9E44   | 0x1429EAE44   | 0x141C9F0E4 | 0x141C460C4    | 0x141C470C4    |
| `inp_fFingerRadiusMM`               | FLOAT               | yes   | 0x142989330 | 0x1429E9E40   | 0x1429EAE40   | 0x141C9F0E0 | 0x141C460C0    | 0x141C470C0    |
| `sim_fStepMin`                      | FLOAT               | no    | 0x1428AE268 | 0x142917278   | 0x142918278   | 0x141CC9CF8 | 0x141C6EDF8    | 0x141C6FDF8    |
| `sim_fStepMax`                      | FLOAT               | no    | 0x1428AE26C | 0x14291727C   | 0x14291827C   | 0x141CC9CFC | 0x141C6EDFC    | 0x141C6FDFC    |
| `sim_fRealTimeFactor`               | FLOAT               | no    | 0x1428AE278 | 0x142917288   | 0x142918288   | 0x141CC9D08 | 0x141C6EE08    | 0x141C6FE08    |
| `efx_bShowEV`                       | BOOL                | no    | 0x142A5D638 | 0x142ABE2F0   | 0x142ABF2F0   | 0x141DB22D4 | 0x141D4C920    | 0x141D4D920    |
| `plr_bPrintPlayerKillStats`         | BOOL                | yes   | 0x14327733C | 0x1432D87BC   | 0x1432D97C4   | 0x141D8A16C | 0x141D24614    | 0x141D2561C    |
| `prj_dgmDecapitatorGripMode`        | DecapitatorGripMode | yes   | 0x14298B58C | 0x1429EC09C   | 0x1429ED09C   | 0x141CA1FDC | 0x141C48FBC    | 0x141C49FBC    |
| `tex_bForbidLoading`                | BOOL                | no    | 0x142A846CC | 0x142AE5B9C   | 0x142AE6B9C   | 0x141DD40DC | 0x141D6ED6C    | 0x141D6FD6C    |
| `ren_bShowOccludees`                | BOOL                | no    | 0x142A83134 | 0x142AE4604   | 0x142AE5604   | 0x141DF6314 | 0x141D90FB4    | 0x141D91FB4    |
| `ren_iLogRenderQueue`               | INDEX               | no    | 0x142A83158 | 0x142AE4628   | 0x142AE5628   | 0x141DF6348 | 0x141D90FD8    | 0x141D91FD8    |
| `dbg_bShowReferences`               | BOOL                | yes   | 0x142AA7788 | 0x142B08C58   | 0x142B09C58   | 0x141DF5BF8 | 0x141D90888    | 0x141D91888    |
| `md_bLoadTypesWithExtraMembers`     | BOOL                | no    | 0x1431DE96C | 0x14323FE2C   | 0x143240E2C   | 0x141EEDBBC | 0x141E8883C    | 0x141E8983C    |
| `md_iReportUnusedObjects`           | INDEX               | yes   | 0x1431E55B8 | 0x143246A78   | 0x143247A78   | 0x141EF21A0 | 0x141E8CDA0    | 0x141E8DDA0    |
| `res_bDebugResourceLoadingWaits`    | BOOL                | no    | 0x1431E1D0C | 0x1432431CC   | 0x1432441CC   | 0x141EEE48C | 0x141E8910C    | 0x141E8A10C    |
| `fil_bPreferZips`                   | BOOL                | yes   | 0x1431DE590 | 0x14323FA50   | 0x143240A50   | 0x141E6D1A0 | 0x141E07E30    | 0x141E08E30    |
| `men_bDemoRecording`                | BOOL                | no    | 0x1432898D8 | 0x1432EA9F8   | 0x1432EB9F8   | 0x141D9FF98 | 0x141D3A958    | 0x141D3B958    |
| `men_bMenuReflection`               | BOOL                | yes   | 0x142990F2C | 0x1429F1A3C   | 0x1429F2A3C   | 0x141CA932C | 0x141C5030C    | 0x141C5130C    |
| `men_bShowWidgetRectangles`         | BOOL                | yes   | 0x1432898A8 | 0x1432EA9C8   | 0x1432EB9C8   | 0x141D9FF68 | 0x141D3A928    | 0x141D3B928    |
| `men_bShowGlowRectangles`           | INDEX               | no    | 0x1432898B0 | 0x1432EA9D0   | 0x1432EB9D0   | 0x141D9FF70 | 0x141D3A930    | 0x141D3B930    |
| `men_bAttractMode`                  | BOOL                | yes   | 0x1432898C4 | 0x1432EA9E4   | 0x1432EB9E4   | 0x141D9FF84 | 0x141D3A944    | 0x141D3B944    |
| `men_fAttractDelay`                 | FLOAT               | no    | 0x142990BBC | 0x1429F16C4   | 0x1429F26CC   | 0x141CA8FBC | 0x141C4FF94    | 0x141C50F9C    |
| `men_bTestLobby`                    | BOOL                | no    | -           | 0x1432EBB48   | 0x1432ECB48   | -           | 0x141D3BAB8    | 0x141D3CAB8    |
| `men_bTestLobbyClient`              | BOOL                | no    | -           | 0x1432EBD2C   | 0x1432ECD2C   | -           | 0x141D3BC9C    | 0x141D3CC9C    |
| `men_bTestLobbyPlayers`             | BOOL                | no    | -           | 0x1432EBD28   | 0x1432ECD28   | -           | 0x141D3BC98    | 0x141D3CC98    |
| `prj_iShowAllLevels`                | INDEX               | yes   | 0x1432898D0 | 0x1432EA9F0   | 0x1432EB9F0   | 0x141D9FF90 | 0x141D3A950    | 0x141D3B950    |
| `prj_bTopShooter`                   | BOOL                | yes   | 0x1432791F8 | 0x1432DA308   | 0x1432DB308   | 0x141D87EF8 | 0x141D22898    | 0x141D23898    |
| `ts_iAimingMode`                    | INDEX               | yes   | 0x142986B50 | 0x1429E76B0   | 0x1429E86B0   | 0x141C9BAC0 | 0x141C42B00    | 0x141C43B00    |
| `ts_b8DirectionAiming`              | BOOL                | yes   | 0x143279200 | 0x1432DA310   | 0x1432DB310   | 0x141D87F00 | 0x141D228A0    | 0x141D238A0    |
| `ts_b8DirectionMoving`              | BOOL                | yes   | 0x1432791FC | 0x1432DA30C   | 0x1432DB30C   | 0x141D87EFC | 0x141D2289C    | 0x141D2389C    |
| `men_fMenuHyperbolaAsymptoteA`      | FLOAT               | no    | 0x142990F04 | 0x1429F1A14   | 0x1429F2A14   | 0x141CA9304 | 0x141C502E4    | 0x141C512E4    |
| `men_fMenuHyperbolaAsymptoteB`      | FLOAT               | no    | 0x142990F08 | 0x1429F1A18   | 0x1429F2A18   | 0x141CA9308 | 0x141C502E8    | 0x141C512E8    |
| `men_fMenuWobbleOffsetAmplitudeY`   | FLOAT               | no    | 0x142990F0C | 0x1429F1A1C   | 0x1429F2A1C   | 0x141CA930C | 0x141C502EC    | 0x141C512EC    |
| `men_fMenuWobbleOffsetAmplitudeX`   | FLOAT               | no    | 0x142990F10 | 0x1429F1A20   | 0x1429F2A20   | 0x141CA9310 | 0x141C502F0    | 0x141C512F0    |
| `men_fMenuReflectionPlane`          | FLOAT               | yes   | 0x142990F30 | 0x1429F1A40   | 0x1429F2A40   | 0x141CA9330 | 0x141C50310    | 0x141C51310    |
| `men_fMenuReflectionScale`          | FLOAT               | yes   | 0x142990F3C | 0x1429F1A4C   | 0x1429F2A4C   | 0x141CA933C | 0x141C5031C    | 0x141C5131C    |
| `men_fMenuNormPos`                  | FLOAT               | no    | 0x142990F38 | 0x1429F1A48   | 0x1429F2A48   | 0x141CA9338 | 0x141C50318    | 0x141C51318    |
| `men_fMenuScrollFrontOffset`        | FLOAT               | no    | 0x142990F40 | 0x1429F1A50   | 0x1429F2A50   | 0x141CA9340 | 0x141C50320    | 0x141C51320    |
| `men_fMenuWobbleAngleFrequencyX`    | FLOAT               | no    | 0x142990F20 | 0x1429F1A30   | 0x1429F2A30   | 0x141CA9320 | 0x141C50300    | 0x141C51300    |
| `cht_ctAddLives`                    | INDEX               | no    | 0x143274CD0 | 0x1432D5DA8   | 0x1432D6DA8   | 0x141DA2630 | 0x141D3D168    | 0x141D3E168    |
| `men_fMenuHyperbolaNorthOpening`    | BOOL                | no    | 0x142990F00 | 0x1429F1A10   | 0x1429F2A10   | 0x141CA9300 | 0x141C502E0    | 0x141C512E0    |
| `prf_bShowProfiler`                 | INDEX               | no    | 0x1431E5580 | -             | -             | 0x141EF1878 | -              | -              |
| `md_bPrecaching`                    | BOOL                | yes   | 0x1431DE964 | 0x14323FE24   | 0x143240E24   | 0x141EEDBB4 | 0x141E88834    | 0x141E89834    |
| `fnt_fConsoleFontScale`             | FLOAT (0.5..5.0)    | yes   | 0x142899F94 | 0x142902FA0   | 0x142903FA0   | 0x141CC719C | 0x141C6C298    | 0x141C6D298    |
| `spwn_bEnableAutoDespawn`           | BOOL                | yes   | 0x142984B20 | 0x1429E5640   | 0x1429E6640   | 0x141CA49C0 | 0x141C4B9A0    | 0x141C4C9A0    |
| `cht_bUnlimitedTimeInPast`          | BOOL                | no    | 0x143274C94 | 0x1432D5D6C   | 0x1432D6D6C   | 0x141DA25F4 | 0x141D3D12C    | 0x141D3E12C    |
| `plr_fSpeedOverride`                | FLOAT               | yes   | 0x142983534 | 0x1429E3F8C   | 0x1429E4F8C   | 0x141C9F7B4 | 0x141C466CC    | 0x141C476CC    |
| `ren_bDebugRenderer`                | BOOL                | no    | 0x142AB8A60 | 0x142B19F30   | 0x142B1AF30   | 0x141E031F0 | 0x141D9DE80    | 0x141D9EE80    |
| `shb_iDumpBuffer`                   | INDEX               | no    | 0x142AE5614 | 0x142B46AD4   | 0x142B47AD4   | 0x141E36E94 | 0x141DD1B34    | 0x141DD2B34    |
| `shb_iBufferPreview`                | INDEX               | no    | 0x142AE5618 | 0x142B46AD8   | 0x142B47AD8   | 0x141E36E98 | 0x141DD1B38    | 0x141DD2B38    |
| `shb_pixPreviewSize`                | INDEX               | yes   | 0x142903730 | 0x14296C6C0   | 0x14296D6C0   | 0x141D2F430 | 0x141CD44A0    | 0x141CD54A0    |
| `ren_bLogScreenshot`                | BOOL                | no    | 0x142A8315C | 0x142AE462C   | 0x142AE562C   | 0x141DF634C | 0x141D90FDC    | 0x141D91FDC    |
| `ren_bDumpFastLights`               | BOOL                | no    | 0x142AC62E0 | 0x142B277A0   | 0x142B287A0   | 0x141E1D1C0 | 0x141DB7E60    | 0x141DB8E60    |
| `vis_iDumpScanBuffer`               | INDEX               | no    | 0x142AE6EC0 | 0x142B48380   | 0x142B49380   | 0x141E382E0 | 0x141DD2F80    | 0x141DD3F80    |
| `vis_iDumpMirrorSpans`              | INDEX               | no    | 0x142AE6EC4 | 0x142B48384   | 0x142B49384   | 0x141E382E4 | 0x141DD2F84    | 0x141DD3F84    |
| `men_fMenuScrollSpeedH`             | FLOAT               | yes   | 0x142990EE8 | 0x1429F19F8   | 0x1429F29F8   | 0x141CA92E8 | 0x141C502C8    | 0x141C512C8    |
| `men_fMenuScrollSpeedV`             | FLOAT               | yes   | 0x142990EEC | 0x1429F19FC   | 0x1429F29FC   | 0x141CA92EC | 0x141C502CC    | 0x141C512CC    |
| `men_fMenuScrollSpacingH`           | FLOAT               | yes   | 0x142990EF0 | 0x1429F1A00   | 0x1429F2A00   | 0x141CA92F0 | 0x141C502D0    | 0x141C512D0    |
| `men_fMenuScrollSpacingV`           | FLOAT               | yes   | 0x142990EF4 | 0x1429F1A04   | 0x1429F2A04   | 0x141CA92F4 | 0x141C502D4    | 0x141C512D4    |
| `men_fMenuScrollFadeout`            | FLOAT               | yes   | 0x142990EFC | 0x1429F1A0C   | 0x1429F2A0C   | 0x141CA92FC | 0x141C502DC    | 0x141C512DC    |
| `men_fMenuWobbleOffsetFrequencyX`   | FLOAT               | yes   | 0x142990F14 | 0x1429F1A24   | 0x1429F2A24   | 0x141CA9314 | 0x141C502F4    | 0x141C512F4    |
| `men_fMenuWobbleOffsetFrequencyY`   | FLOAT               | yes   | 0x142990F18 | 0x1429F1A28   | 0x1429F2A28   | 0x141CA9318 | 0x141C502F8    | 0x141C512F8    |
| `men_fMenuWobbleOffsetFrequencyZ`   | FLOAT               | yes   | 0x142990F1C | 0x1429F1A2C   | 0x1429F2A2C   | 0x141CA931C | 0x141C502FC    | 0x141C512FC    |
| `men_fMenuWobbleAngleFrequencyY`    | FLOAT               | yes   | 0x142990F24 | 0x1429F1A34   | 0x1429F2A34   | 0x141CA9324 | 0x141C50304    | 0x141C51304    |
| `men_fMenuWobbleAngleFrequencyZ`    | FLOAT               | yes   | 0x142990F28 | 0x1429F1A38   | 0x1429F2A38   | 0x141CA9328 | 0x141C50308    | 0x141C51308    |
| `men_fMenuGradient`                 | FLOAT               | yes   | 0x142990F34 | 0x1429F1A44   | 0x1429F2A44   | 0x141CA9334 | 0x141C50314    | 0x141C51314    |
| `pro_bIsMatch`                      | BOOL                | yes   | 0x1431E57B0 | 0x143246C70   | 0x143247C70   | 0x141EEE4E4 | 0x141E89164    | 0x141E8A164    |

What a program has no code for is "-". In the game, `res_bSaveInTextFormat` and `prj_bAllowLevelChangeInEditor` would
do nothing (resources are saved, and "in editor" level changes happen, only in the editor).

All of them start at the value the program gives the variable (0 for most). The 40 marked "saved" are written by the
program itself when it closes, like its own saved settings, as lines such as `md_bReportReadStats = 1;`: the editor
writes them to `SeriousEditor.ini`, the game to its own .ini. The program reads them back when it starts. A session
that ends in a crash saves nothing, as with the built-in settings. If the plugin is removed later, the program keeps
those lines in the file and ignores them.

**Descriptions.** The console's search tooltip and `help <name>` show what the program's help files
(`Help/Cvars/*_cvars.xml`) say about the variable, exactly as for its own variables. A variable they do not describe
shows no description.

Notes on some of them (what their code does):

- `res_bSaveInTextFormat`: `0` = compressed binary (default), `1` = text, except resource types that are normally kept
  binary, `2` = text for all resources. The console keeps it within 0..2. See also the world saving below.
- `fnt_fConsoleFontScale`: the size of the console's text (the program starts it at 1.1). The console's drawing keeps
  it within 0.5..5.0 (2026 editor `0x141565CB0`). It is declared with the same limits, so the console also keeps it
  within them when you set it.
- `md_bPrecaching`: the program turns it on itself while it finalizes a file (2026 editor `0x140B7FE30`, the code of
  the messages "Cannot finalize '%1' ...") and puts the previous value back after. While it is on, the metadata
  reader makes one more call on each object it reads (`0x140B7E593`).
- `md_bReportReadStats` prints part of its report as a **Trace** console message: the Trace type must not be filtered
  out in the console to see it.
- `efx_bShowEV` and `plr_bPrintPlayerKillStats` print to the console (you noted that `con_bFiltering` must be 0).
- `sim_fJogForward`: the game keeps it at 0 or more and sets it back to 0 when the simulation starts, so it acts only
  while the simulation runs (a world script, for instance, can set it).
- `prj_bDebugNotifications`: the game prints its notifications to the console.
- `shb_bShowOccludees` is a number in the code (levels 1 to 3), so it is declared INDEX.
- `men_fNetricsaOverlayGain` and `men_fNetricsaOverlaySpeed` are read by the Netricsa overlay code.
- `inp_bDebugTouchHUD` and `inp_fFingerRadiusMM` belong to the touch controls.
- `prj_dgmDecapitatorGripMode` has the game's type DecapitatorGripMode: set it by number (`prj_dgmDecapitatorGripMode = 2`).

### ren_bFreezeVisibility

`ren_bFreezeVisibility = 1` freezes the visibility. On the next frame the console says `Visibility is now frozen!`,
and the variable reads 2. `ren_bFreezeVisibility = 0` unfreezes it. This is the renderer's own code (2026: game
`0x140BF7BA0`, editor `0x140787ED0`). About twenty places in the renderer read the variable, and in the editor also
its viewport code (`0x1404EE840`). It is not saved: every session starts unfrozen.

## daDumpAtlases()

Type `daDumpAtlases()` in the console. Every dynamic texture atlas the program has is dumped to `Temp/` with the
program's own dump function (2026 editor `0x140684B10`, the one you pointed at), with both of its parts (flags 3):

- the list of the textures in the atlas: `Temp/DynamicAtlas_<atlas>_<format>__<n>.txt`;
- its content, one image per slice and mip level: `Temp/DynamicAtlas_<atlas>_<format>_slice_<s>_mip_<m>__<n>.tga`.

The dump runs under the program's atlas lock, as when the program dumps an atlas itself. The log file says how many
atlases were dumped.

## The testing functions

The program has four functions for its unit tests, in the editor and in the game. It declares them with the flags 0,
so neither its console nor a script could call them. Right after the program registers them, the plugin gives two of
them the flags of the program's console functions (0x10002). In the console:

- `tstReportSuccess()`: counts one success.
- `tstReportFailure("description", "file")`: counts one failure and prints `description: (file) Failed.`

The other two, `tstStartTesting()` (which resets the counts and maps `temp:/` to a folder of its own) and
`tstStopTesting()` (which prints the counts and gives `temp:/` back), are left as the program declares them: they did
not work as one would expect from the console.

## sdbDebugBreak() (world scripts)

`sdbDebugBreak()` is the break of the program's script debugger (2026 editor `0x1405AF530`, the one you pointed at).
The program calls it from its debugger hooks but does not declare it, so scripts could not call it. The plugin
declares it like the program's own script functions (`mthRndF`, `conInfoF`...): its function type has the flags
0x4000, which lets world scripts call it, and the symbol has the flags 0, like theirs. It takes no arguments and
returns an INDEX:

- called by a script that runs under the script debugger (on the script debugging thread): the script stops there,
  as at a breakpoint, until the debugger continues. The program prints `Script debug continuing with action:
  <action>`, and the function returns that action: 1 continue, 2 step over, 3 step out, 4 step into;
- called anywhere else (no debugger, or another thread): it only prints the program's `sdbDebugBreak failed: not
  called from script debugging thread!` and returns 0.

It is there in the editor and the game, both builds (2019 editor `0x1405AF310`, 2019 game `0x140A1B520`, 2026 game
`0x140982900`).

## res_bSaveInTextFormat and the world saving (editor)

When a world is saved, the editor uses the world saver if the file name ends in ".wld", or else the general resource
saver. The world saver writes worlds to text incompletely. Changing 0x140BDCEAA from `74 28` (je) to `EB 28` (jmp)
makes the editor always use the general saver.

The plugin makes that choice when each file is saved, from `res_bSaveInTextFormat`:

- `res_bSaveInTextFormat = 0` (binary): the editor's own choice, unchanged;
- `res_bSaveInTextFormat = 1` or `2` (text): the general saver, as with `EB 28`.

The 9 bytes at 0x140BDCEA8 (`test edi,edi; je +28h; lea rdx,[rsp+30h]`) jump to a few bytes of the plugin that do
the same and also take the jump while the variable is not 0. (2019 editor: 0x140BDD058.)

## asi_ns_bSignatures (editor)

`asi_ns_bSignatures = 0` in the console: the files saved from then on are written without the signature (no
`SIGSTRM12GIS` header, no key name, no block signature). `asi_ns_bSignatures = 1` (or any value but 0): signed again,
as always. It starts at 1 in every session (it is not saved), so it is off only after you set it.

When a saved file is signed, the editor writes the signature in three places of its code. The plugin changes exactly
those three, and nothing else:

| What the program writes there                                    | Internal 2022 | 7 June 2019 | 19 November 2026 | 27 November 2026 | At 0                |
|------------------------------------------------------------------|---------------|-------------|------------------|------------------|---------------------|
| `call` the stream write of `"SIGSTRM1"`, when a signed file is opened for writing | 0x140BBC005 | 0x140BBC2D5 | 0x140BBC115 | 0x140BBC8C5 | `90 90 90 90 90` |
| `jne` to the `"2GIS"` header (key name, signature), taken when the file has its signer | 0x140BDB627 | 0x140BDB7B7 | 0x140BDB5E7 | 0x140BDBD97 | `90 90` |
| `call` the stream write of the block signature, after `"Block signature calculation failed!"` | 0x140BDBB97 | 0x140BDBD27 | 0x140BDBB57 | 0x140BDC307 | `90 90 90 90 90` |

The two calls are to the program's stream write (`sub rsp,28h; mov rcx,[rcx]; mov rax,[rcx]; call [rax+18h]`), the
same function at both places (27 November 2026: 0x140B5C460). With the jne gone, the header function falls into its
"no signer" path and returns without writing.

How the change is made: the variable lives in the plugin. When the program has declared it, the plugin starts a
small thread that looks at it 50 times a second and, when it changed, rewrites the three places (each with one
16-byte compare-exchange of the aligned block that holds it, so code running there sees the old instruction or the new
one, never half of each). Each change goes to the log, e.g.

    asi_ns_bSignatures = 0: the files saved from now on get no signature (0x140bbc8c5, 0x140bdbd97 and 0x140bdc307 are 90 90 90 90 90, 90 90 and 90 90 90 90 90)

So set it before you save: a file saved within the same fiftieth of a second as the change may still be written
the old way.

If the three places are not the original code when the editor starts (another mod, or bytes you changed in the exe
file), the plugin adds everything else and leaves `asi_ns_bSignatures` out, with a log line that names the address.

**The help file.** The console reads the descriptions of variables from `Help/Cvars/*_cvars.xml` (the program's own
parser, 27 November 2026 editor 0x14075B640): `<HELP>`, `<CVARS>`, then for each variable `<CVAR>` with `<NAME>` (the
only one it requires) and, in this order and each optional, `<SOURCE>`, `<BRIEF_COMMENT>` (the tooltip),
`<DETAIL_COMMENT>`, `<SAVED>`, `<PURITY>`, `<METACONST>`, `<TYPE>`, `<FUNCTION>`, `<PARAMS>`, `<USER_NAME>`. `help`
prints "saved " and "metaconst " when those are `true`. `ASI_cvars.xml` goes to the `Help\Cvars` folder of the
game (next to `Bin` and `Content`); it gives `asi_ns_bSignatures` the brief comment "CUSTOM: Include signature in your
file?".

## Command: Code name (Ctrl+Shift+Alt+C) - editor only

It appears in Help > Commands list under the program's own string "Code name". Each press switches the names the
editor shows between the display names and the code names. Names already on screen may only change after their
window refreshes, for example after selecting something else and back. The metadata itself is never changed.

- **Properties.** The editor gets the name it shows for a metadata member from the program's display-name getter
  (`0x140B732E0`: the property sheets, the property search and the child lists use it). That getter now jumps to the
  plugin's. While Code name is on, it gives the member's code name when the member has one that differs from its
  display name. This includes the members without a display name, which the editor hides: they become visible. While
  Code name is off, it gives what the program's getter gives, so the hidden members are hidden again. The engine's
  code that finds members by their display names (the shader modifiers, for example) reads them in the metadata,
  not through this getter, so it is not affected.
- **Enum and flags values.** The 7 places that choose between the display names and the code names of values by a
  developer flag (`0x14330AA74`) read the plugin's flag instead: the program's, or 1 while Code name is on.
- **The Rendering menu** of the views chooses between the names of its console variables and their labels by the
  same flag (`0x1416483CA`), and reads the plugin's flag too: with Code name on, it shows the variables' names.
- **Walks of whole object trees.** Some of the editor's code goes through all the objects under an object: it takes
  the node's child list, then the child list of each child, and so on, with no depth limit and no check for objects
  already visited. These are:
  - the property tree's filter box: for each row, everything under it until something matches (`0x1416FAF80`,
    called at `0x1416F6CA1`);
  - the search box of the preferences dialog: the property search of each section's object (`0x141764CE0`, through
    the dialog's call at `0x141764124`), then the whole tree under each result (`0x141764710`, called at
    `0x141764223`);
  - the file browser's list of the resources a file holds (`0x1416B1320`, called at `0x1416AFDC2`);
  - the search for the row of a value, Message.PleaseShowNode (`0x1416FBB30`, called at `0x1416F7830`).

  A class member is in a child list when its display name is not empty (the test at `0x1416C0FF8` in the child
  enumeration). While one of these walks runs, the plugin's getter gives the members the editor hides no name again,
  for that test and for the name the property search matches (`0x141764D81`). So the walks go through, find and list
  what they do with code names off, by the code names. Without this, the hidden pointers to other objects (some back
  to their owners) made them go round in circles: the editor froze.

The log file says when it was switched on and off.

## Install

Put `Sam2017_MoreConsoleCommandsSED.asi` in the `plugins` folder next to the exes (`Bin\x64`, shared by the editor and
the game), with the `msimg32.dll` loader next to the exes (same setup as the other Sam2017 plugins). It replaces the
previous version of the same name. What it did is written to `Sam2017_SeriousEditor.asi.log` or
`Sam2017_Unrestricted.asi.log` next to the exe, for example:

    [Sam2017_MoreConsoleCommandsSED.asi] applied to Sam2017_SeriousEditor.exe (17 call redirect(s), the display-name getter and the world saving, stubs at 0x...): adds hud_bShowGeometryInfo, res_bSaveInTextFormat (page made writable), ..., pro_bIsMatch, daDumpAtlases(), sdbDebugBreak() for scripts, the console functions tstReportSuccess() and tstReportFailure() and the command "Code name" (Ctrl+Shift+Alt+C)
    [Sam2017_MoreConsoleCommandsSED.asi] declared: BOOL hud_bShowGeometryInfo at 0x142b1aca8, saved INDEX res_bSaveInTextFormat (0..2) at 0x141f3c158, ..., saved BOOL pro_bIsMatch at 0x143246c70; the console function daDumpAtlases() at 0x...; the script function INDEX sdbDebugBreak(): the program's script debugger break at 0x1405af530
    [Sam2017_MoreConsoleCommandsSED.asi] console functions: tstReportSuccess() at 0x140ba0650, tstReportFailure() at 0x140ba0660 (the program's own, declared with the flags 0: 2 given the console flags 0x10002)
    [Sam2017_MoreConsoleCommandsSED.asi] declared: saved DecapitatorGripMode prj_dgmDecapitatorGripMode at 0x1429ec09c (after the game declared its type)
    [Sam2017_MoreConsoleCommandsSED.asi] command "Code name" registered in CommandHandler.Global with the shortcut Ctrl+Shift+Alt+C

## How it works

The plugin changes the program in memory only: it redirects calls (seventeen in the editor, three in the game), and
in the editor it replaces the 9 bytes of the display-name getter and 9 bytes of the world saving. The exe file on disk
is never changed. The addresses below are those of the editor of 19 November 2026; `tools/gen_expect.py` has those of
all six exes the plugin was made from (the plugin itself finds them in the running program: `src/places.h`).

- **Declaring.** Console variables and functions are declared by static record tables passed to the engine's
  `RegisterDeclarations` (0x140B2E0F0) while each engine module initializes. The plugin redirects that call in a
  "Core" module initializer (0x140B6A8DB) and registers its own tables right after, exactly like built-in ones:
  - the variables, with flags 0x10002 like `md_bLoadIncompatibleTypes`, 0x10006 for the saved ones like
    `hud_bShowCoords`, 0x40002 for `prf_bShowProfiler` as the 2026 builds declare it;
  - `daDumpAtlases()`, a function record like the program's own console functions;
  - `sdbDebugBreak()`, a function record like the program's own script functions (function type flags 0x4000,
    symbol flags 0), at the program's address of the function.

  `prj_dgmDecapitatorGripMode` is declared through the call that registers the game's declarations, right after that
  table (0x1411CC453).
- **The testing functions.** The call that registers their table (0x140BA0727) is redirected too. Right after it, the
  plugin finds `tstReportSuccess` and `tstReportFailure` by their names with the program's `FindSymbol`
  (0x140B91590), checks that each is the function of that table, and sets the console flags 0x10002 on it.
- **The world saving (editor).** As described above, 9 bytes at 0x140BDCEA8.
- **The command (editor).** The editor's startup fetches `CommandHandler.Global` (0x140160FE8) right before
  registering its tool commands. The plugin adds its command and shortcut there.
- **Code names (editor).** The display-name getter of metadata members (0x140B732E0, `mov rcx,[rcx+18h]` then a jump
  to the function that turns a name into text: 9 bytes) becomes a jump to the plugin's getter and 4 int3. The 7 calls
  of the developer flag getter that choose value names (0x141726A79 ...) and the one of the Rendering menu
  (0x1416483CA) are redirected to the plugin's flag getter.
- **The walks (editor).** The five calls that start a walk of a whole object tree (listed above) go through the
  plugin, which counts that a walk is running. During a walk, the plugin's getter gives the program's empty name for
  a member that has no display name.
- **asi_ns_bSignatures (editor).** Declared with the variables (flags 0x10002, its own variable in the plugin); its
  thread changes the three signature places as described above.
- **Write access.** `res_bSaveInTextFormat` lives in the read-only `.rdata` section, so its page is made writable.
- **Finding and checks.** Before changing anything, the plugin:
  - checks that the program is `Sam2017_SeriousEditor.exe` or `Sam2017_Unrestricted.exe` (by its file name; the
    loader loads plugins into those two only) and that no copy of the plugin was applied already;
  - finds each place it uses in that program (`src/places.h`, a set for the editor and one for the game, made by
    `tools/gen_sigs.py`): by a pattern of the code around it, unique in the program (the 32-bit displacements and
    other addresses that differ between builds, and the bytes the plugins of the set change, left out), through the
    program's declaration tables (the Core declarations, the testing functions' table, the game's declarations of
    `DecapitatorGripMode`: found by the names of their records), or from a place found before;
  - checks the whole of every function it calls, changes or relies on (45 in the editor, 13 in the game): FNV-1a
    hashes of their code with those addresses and bytes left out must be those of one of the builds it was made
    from;
  - checks the original bytes of what it changes (each redirected call must still call what it called: its target
    is a place found too).

  If a place is not found exactly once, or a function is different, it changes nothing and says so (a message box,
  and the log file); a console variable that is not found is only not declared.

## Adding more variables

In `tools/gen_expect.py`, add the variable to `CVARS` (name, type, flags, min, max), its address minus 0x140000000 in
each of the six exes to the tables of each build (`None` where a program has no code that uses it), and an
instruction of that exe that reads it. A min or max is one of the program's strings: a new one goes into `STRINGS`,
with its address in each exe in the `STR_*` tables. Then run

    python3 tools/gen_sigs.py
    src/build.sh

`gen_sigs.py` (with `_PortTools/sigkit`; the exes in `SAM2017_EXES`, by default `/mnt/user-data/uploads`) runs the
analysis of `gen_expect.py` on the six exes, checks every address there, and writes `src/places.h`: the patterns,
the derived places and the checks of each program. For the tests, `gen_expect.py` writes what each build has into
`test/exe_expect.h`:

    python3 tools/gen_expect.py <editor of 7 June 2019> <editor of 19 November 2026> <editor of 27 November 2026> \
                                <game of 7 June 2019> <game of 19 November 2026> <game of 27 November 2026> test/exe_expect.h

`build.sh` needs clang, lld-link and llvm-dlltool (no Windows SDK or C runtime).

## Test harness

`test/harness.c` (Linux x86-64) maps the real exe at 0x140000000, loads the plugin with a fake kernel32 and runs the
program's own code:

- the Core module initialization, then the game's declarations (the decapitator grip mode type, then the plugin's
  variable), the symbols they made, cvar assignment, the console's write handler (with min/max clamping:
  `res_bSaveInTextFormat` 0..2, `fnt_fConsoleFontScale` 0.5..5.0);
- `sdbDebugBreak` through its symbol: a script function (type flags 0x4000, symbol flags 0) at the program's address;
  called off the script debugging thread, it returns 0 with the program's message;
- the registration of the testing functions: `tstReportSuccess` and `tstReportFailure` get the console flags,
  `tstStartTesting` and `tstStopTesting` keep the flags 0, and with a made-up table, a function that is not found is
  left as it is. They are not called (their code needs the program's timer, which is not started in the harness);
- the program's own saving to and loading from its .ini, with only the file stream faked;
- `daDumpAtlases()` through its symbol, with the atlas lock;
- the world saving's choice with `res_bSaveInTextFormat` 0, 1 and 2;
- (editor) `asi_ns_bSignatures`: its record and symbol (the plugin's variable, BOOL, flags 0x10002, starting at 1),
  its thread started once with the declarations, then the thread's loop run with the variable at 1 (nothing changes),
  0 (the three places become 90s, the 16 bytes before and after each stay as they were, one log line), 2 (the
  program's code again), 0 then 1 between two looks (no change); and with one place already changed before the start
  (mode `sigchanged`): everything else applied, no variable, no thread, the log names the place;
- (editor) creation of `CommandHandler.Global` and the real `RegisterCommand`/`RegisterShortcut`; the command "Code
  name" on made-up types and on the program's own registered types: what the getter gives with code names on and
  off, also for the hidden members; the program's lookup of a member by its display name, which still finds it; the
  metadata, which is never changed;
- (editor) the 8 calls of the developer flag (the 7 value lists and the Rendering menu) give the plugin's flag;
- (editor) the five calls that start a walk, with stand-ins for the walks: their arguments and results go through,
  what the getter gives inside and outside a walk, a walk inside a walk, a walk left by an exception (longjmp),
  code names on and off. The program's own child enumeration runs on a made-up class: with code names off its child
  list has the 4 members that have a display name, with code names on all 7, and during each walk the same 4 again.

Run:

    test/build.sh       # builds the harness for each exe from harness.c (apply_map.py with the addr_*.txt maps)
    test/run_all.sh /folder/with/the/six/exes

`run_all.sh` takes the exes of 27 November 2026 as `Sam2017_SeriousEditor_1.exe` and `Sam2017_Unrestricted_1.exe` (the
others as `Sam2017_SeriousEditorOLD.exe` / `Sam2017_UnrestrictedOLD.exe` for 7 June 2019 and without a suffix for
19 November 2026). The harnesses of 27 November 2026 (`harness26b`, `harness_game26b`) are those of 19 November 2026
with the addresses of `addr_2026b.txt` / `addr_game2026b.txt`. What the plugin must have found and done in each
build comes from `test/exe_expect.h` (see "Adding more variables"). The six harnesses pass every mode (editor: full,
realcore, cookie, late, twice, conflict, relied, noplace, otherexe, wrongbuild, realcmd, badgetter, textsave,
sigchanged; game: the first ten): 72 runs. Among them:

- `wrongbuild`: the exe with another date and checksum but the same code: the plugin applies, as with the original;
- `relied`: a byte changed in a function the plugin relies on (the atlas clear-all): not applied, "not compatible"
  in a message box, nothing changed;
- `noplace`: the code around one of the calls it redirects changed: the place is not found, not applied, "not
  compatible" in a message box, nothing changed;
- `conflict`: one of the calls it redirects already redirected by something else: not applied, nothing changed (in
  the game, where those calls are the declarations' registrations, the place is then not found: "not compatible");
- `otherexe`: loaded by another program: nothing done, no message box;
- `twice`: a second copy, and a third with the marker variable cleared (found by its stub block): skipped.
