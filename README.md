# Serious Sam Fusion 2017 ASI Loader
A DLL hook for Serious Sam 2017's Unrestricted game and Serious Editor allowing loading ASI plugins into exe, plus a few scripts.

Tested in Singleplayer and Multiplayer on custom levels, compatible with save games, does not alter entity formats aside from 2 plugins mentioned at the very bottom of the list.

# Compatibility
works on update from 22.11.2026 (current ATM), plugins simply refuse to load on non-matching versions, loader and plugins only affect unrestricted exe and the editor, I will not provide support in altering non-moddable version of the game.

Plugins do have support code for legacy build as well, but i will not longer provide patches or support for these versions.

# Installing / Uninstalling
Download ASI-Loader.rar and any plugins you want/need and drop the contents into main Serious Sam Fusion folder.

loader is a single .dll library that hooks upon launching the game/exe and plugins are singlular script files loaded from bin/x64/plugins folder, no plugins are dependend on each other.

To uninstall plugins remove them from the folder, and to uninstall loader completely simply remove the .dll

# Current plugins:

## More Console Commands
Adds 90+ console commands dedicated to changing CVARs normally invisible or read only for user, along with restoring metadate codenames button and new command dedicated to saving files signature-less.

read in detail in-editor info by installing UpdatedMetahelp.gro!

Most notable commands:
### Toggle metadata codenames (Ctrl+Shift+Alt+C)
Key combination restored from Serious Sam 2 - displays internal metadata of all assets, allows editing past stuff normally not possible, such as assets without edit data.

<img width="444" alt="2026-11-18 22_02_59-Serious Editor 2017 -  64-bit  -  SE2017_PC_dev  -  SeriousSam2017  -  Beta  - C" src="https://github.com/user-attachments/assets/d637e61b-f997-43df-b9f5-3e746c7a3278" />

### res_bSaveInTextFormat (0,1,2)
Save assets in plain text format instead of binary, 1 skips certain formats, 2 saves every file, function stays on upon restarting editor and is saved to SeriousEditor.ini

### asi_ns_bSignatures (default - 1)
Custom command: set to 0 to prevent editor from adding signatures to any saved or created files. Useful with res_bSaveInTextFormat and LoadUnsigned plugin to essentially make any files be editable like a plain text with your notepad, and they will fully work in-game.
❗❗❗Signature-less files WILL NOT open in Fusion without LoadUnsigned plugin, don't upload files saved with it to workshop by accident❗❗❗

### scr_bUnsecureScripting

<img width="599" alt="2026-11-18 20_56_53-Simulation" src="https://github.com/user-attachments/assets/816aa103-d720-4cde-b42c-4d0bd3ac66a6" />

### prj_bAllowLevelChangeInEditor

Completing level in editor will not quit the simulation and instead load the next level. Remains on upon restart and is saved to SeriousEditor.ini

### ren_bFreezeVisibility

Freeze currently rendered frame and let the player into freecam, useful for screenshots and verification rendered assets for optimization.


https://github.com/user-attachments/assets/e9efe562-06a8-4159-881b-bf21f9ad44ac



### men_bMenuFrame

Re-eneables SS3's original frame around menu

### fil_bReportFileOpen

<img width="365" alt="2026-11-18 21_01_57-Simulation" src="https://github.com/user-attachments/assets/717f86df-ef6e-4911-ab80-553ff28afc40" />

And many others:
|Command||
| :---         |     :---:      | 
| `hud_bShowGeometryInfo`             | |
| `prj_bUnlockAutoShotgunScope`       | |
| `fxd_bShowDebug`                    | |
| `md_bReportReadStats`               | |
| `vis_bDebugReclassifiedRenderables` | |
| `sim_bForceSubStepping`             | |
| `sim_fSubStepSize`                  | |
| `sim_fSyncRate`                     | |
| `sim_fJogForward`                   | |
| `prf_bRecordFPSData`                | |
| `prf_fDataSavingFrequency`          | |
| `hud_bShowCopyright`                | |
| `prj_bDisableInGameMenu`            | |
| `prj_bDisableConsole`               | |
| `prj_bFreezeInfiniteViewBug`        | |
| `prj_bFixInfiniteViewBug`           | |
| `inp_bDebugTouchHUD`                | |
| `prj_bDebugNotifications`           | |
| `crm_fReportCachingTime`            | |
| `crm_iPreviewTileBoxes`             | |
| `shb_bShowOccludees`                | |
| `shb_bFastSort`                     | |
| `men_fNetricsaOverlayGain`          | |
| `men_fNetricsaOverlaySpeed`         | |
| `inp_fCutSceneHoldToSkipDuration`   | |
| `inp_fFingerRadiusMM`               | |
| `sim_fStepMin`                      | |
| `sim_fStepMax`                      | |
| `sim_fRealTimeFactor`               | |
| `efx_bShowEV`                       | |
| `plr_bPrintPlayerKillStats`         | |
| `prj_dgmDecapitatorGripMode`        | |
| `tex_bForbidLoading`                | |
| `ren_bShowOccludees`                | |
| `ren_iLogRenderQueue`               | |
| `dbg_bShowReferences`               | |
| `md_bLoadTypesWithExtraMembers`     | |
| `md_iReportUnusedObjects`           | |
| `res_bDebugResourceLoadingWaits`    | |
| `fil_bPreferZips`                   | |
| `men_bDemoRecording`                | |
| `men_bMenuReflection`               | |
| `men_bShowWidgetRectangles`         | |
| `men_bShowGlowRectangles`           | |
| `men_bAttractMode`                  | |
| `men_fAttractDelay`                 | |
| `men_bTestLobby`                    | |
| `men_bTestLobbyClient`              | |
| `men_bTestLobbyPlayers`             | |
| `prj_iShowAllLevels`                | |
| `prj_bTopShooter`                   | |
| `ts_iAimingMode`                    | |
| `ts_b8DirectionAiming`              | |
| `ts_b8DirectionMoving`              | |
| `men_fMenuHyperbolaAsymptoteA`      | |
| `men_fMenuHyperbolaAsymptoteB`      | |
| `men_fMenuWobbleOffsetAmplitudeY`   | |
| `men_fMenuWobbleOffsetAmplitudeX`   | |
| `men_fMenuReflectionPlane`          | |
| `men_fMenuReflectionScale`          | |
| `men_fMenuNormPos`                  | |
| `men_fMenuScrollFrontOffset`        | |
| `men_fMenuWobbleAngleFrequencyX`    | |
| `cht_ctAddLives`                    | |
| `men_fMenuHyperbolaNorthOpening`    | |
| `prf_bShowProfiler`                 | |
| `md_bPrecaching`                    | |
| `fnt_fConsoleFontScale`             | |
| `spwn_bEnableAutoDespawn`           | |
| `cht_bUnlimitedTimeInPast`          | |
| `plr_fSpeedOverride`                | |
| `ren_bDebugRenderer`                | |
| `shb_iDumpBuffer`                   | |
| `shb_iBufferPreview`                | |
| `shb_pixPreviewSize`                | |
| `ren_bLogScreenshot`                | |
| `ren_bDumpFastLights`               | |
| `vis_iDumpScanBuffer`               | |
| `vis_iDumpMirrorSpans`              | |
| `men_fMenuScrollSpeedH`             | |
| `men_fMenuScrollSpeedV`             | |
| `men_fMenuScrollSpacingH`           | |
| `men_fMenuScrollSpacingV`           | |
| `men_fMenuScrollFadeout`            | |
| `men_fMenuWobbleOffsetFrequencyX`   | |
| `men_fMenuWobbleOffsetFrequencyY`   | |
| `men_fMenuWobbleOffsetFrequencyZ`   | |
| `men_fMenuWobbleAngleFrequencyY`    | |
| `men_fMenuWobbleAngleFrequencyZ`    | |
| `men_fMenuGradient`                 | |
| `pro_bIsMatch`                      | |

## Cellshading
Adds new shader of "Cellshading" into the shader list when creating material, reusing code of Standard shader.

It mimmics classic sharp edge shading commonly used to give cartoony or anime-ish appearence in games.

Has options to control how shaded part should be recolored, threshold of shadow edge's sharpness, the intensity of shaded part and how much of the model should be shaded based on light direction.

Possibly can be expanded in the future to use color ramp and masks.

Models with cellshading can be safely loaded in plugin-less editor, the shader will simply get replaced with empty shader.

https://github.com/user-attachments/assets/77121eac-f190-4663-b97c-12bc294ba392

https://github.com/user-attachments/assets/0126a841-073d-49d5-8a8b-9ac3cde729b9

## Load Unsigned
Allows loading files with incorrect/missing signature, basically skipping usage of SeSigner, also allows loading world files saved with res_bSaveInTextFormat and may allow using SED's "finalize" option that removes Edit Data from files.

Additionally, removes "Cannot unshare licensed resources" error when unsharing in-game assets.

## Editor QOL Tools
To be expanded - a collection of minor patches to SED's various editors.

Currently features
### Skeleton Editor
- Setting parent for multiple selected bones now properly parents them all to that new bone, instead of just the first selected one.
### UI
- In File -> Preferences you can now change colors of any element of editor's UI, including normally uneditable window borders and buttons, you can create a proper dark theme with it. Plugin saves preferences changed there to it's own separate Sam2017_EditorToolsQOLpatches.prefs so it does not mess with normal user preferences and won't corrupt them in case of plugin being uninstalled.

## SS4 MultipathMarker
Backport of Serious Sam 4's MultipathMarker entity - a variant of PathMarker that allows selecting multiple next path markers that puppet will randomly pick upon reaching the marker.

Defined as sub-class of original PathMarker entity, meaning it can be directly conneted with the PathMarker and vice-versa, as well as targetted by Tactics, compatible with Auto Patrol plugin.

Worlds with MultipathMarkers can be safely loaded in plugin-less game and editor, the marker simply gets removed.

<img width="780" alt="2026-11-18 22_06_20-Serious Editor 2017 -  64-bit  -  SE2017_PC_dev  -  SeriousSam2017  -  Beta  - C" src="https://github.com/user-attachments/assets/84ad94de-2776-49bb-85b9-a380ab07fb65" />

## Anim Button Rebind
A tiny thing, rebinds playback button from spacebar to backspace because it's been getting on my nerves.

## SS2 Auto Patrol
❗❗❗IMPORTANT: Changes entity format. Worlds saved with this plugin installed require plugin, or md_bLoadIncompatibleTypes = 1 to load❗❗❗

Adds an "Auto Patrol" checkbox to all puppets, when checked upon spawning in the world, the puppet will immediatelly set it's nearest PathMarker (or MultipathMarker) as it's target marker and follow it using it's set Tactic.

This is essentially re-implementation of functionality that Serious Sam 2 had that was dropped in HD and up.

<img width="347" alt="2026-11-18 20_29_24-Serious Editor 2017 -  64-bit  -  SE2017_PC_dev  -  SeriousSam2017  -  Beta  - C" src="https://github.com/user-attachments/assets/3fd590f4-97d7-4727-ae4a-7d969729c78f" />


## Multi Spawner Expansion
❗❗❗IMPORTANT: Changes entity format. Worlds saved with this plugin installed require plugin, or md_bLoadIncompatibleTypes = 1 to load❗❗❗

Adds dropdown menu to MultiSpawnerEntity, that when used overwrites spawner's default behavior and adds new spawning methods.
If menu is on "Default", MultiSpawner functionality is unchanged, this is setting on any non-plugin worlds, leaving them unchanged.

Options:
### Groups
Spawns enemies in randomly ordered groups, with count of a group defined by enemy's weight, each position has the same chance to be selected, uses the same static seed as normal MultiSpawner, so order of spawning remains unchanged upon every loading of the level.
### Full Random
like randomize template order check, except makes MultiSpawner generate random seed every time the world is loaded, including loaded from Saves and upon subsequent re-spawns of all entities from it.
### Groups Full Random
mix of two above, spawns enemies in groups ordered by random seed each time the world is loaded.

<img width="379" alt="2026-11-18 20_05_57-Serious Editor 2017 -  64-bit  -  SE2017_PC_dev  -  SeriousSam2017  -  Beta  - C" src="https://github.com/user-attachments/assets/8eda8338-1849-4cd8-a3ee-8a95d268e61a" />

# Optional Test Levels:

I've attached two .gro files for anyone to test the functionality of these plugins, in-game they are in "SeriousNorbo's Test Maps" campaign:

SN_TestLevelforASIStuff.gro contains level with Multipath Marker, a Groups Full Random Multi Spawner, puppets that Auto Patrol upon spawn and a cellshaded Demon observing them.

SN_TestLevelforASIStuff_NOCUSTOM.gro is the same level WITHOUT the two scripts that use custom entities - Auto Patrol and custom Multi Spawner, it should even load in plugin-less game.

# Build from source

Each plugin and loader are independend, so they were sorted to folders with their own build executables and sources.

ASI_Loader, AnimButtonTweak, CellShaded and MultiPathMarker may have differences in the way source code is written compared to further plugins, that is due to them being initially embedded modifications into EXE before being re-written as standalone ASI Plugins.

NetricsaMessagesSED is for preservation only, a now obsolete plugin that restored SSHD's way of editing NETRICSA messages.

# Special thanks to:

Nigmas for testing and providing majority of information and addresses to create MoreConsoleCommands and LoadUnsigned plugins, as well as sharing UpdatedMetahelp.gro

Yurka and Cyborg for addresses of ren_bFreezeVisibility command.

Andeiki, Shockwave and one more friend for testing the plugins on their games.

# AI
Yes, AI disassembled the exe and wrote plugins, because in this space nobody else will, stuff was firmly tested over weeks of use on different machines to confirm stability of this code. Original readme files written by AI for each plugin has been left in the source code for help in research and reverse engineering of the code.
