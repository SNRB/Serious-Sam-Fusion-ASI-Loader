#!/usr/bin/env python3
"""The analysis of the builds the plugin was made from, and test/exe_expect.h, what the tests expect the plugin to find
in each: for each program and build - Sam2017_SeriousEditor.exe and Sam2017_Unrestricted.exe of 7 June 2019,
19 November 2026 and 27 November 2026 - its identity, the RVAs the plugin uses (engine functions and data, the strings
of the program it points its declarations at, the console variables), FNV-1a 64 hashes of the code and data the plugin
relies on, and the original bytes of the code it redirects. tools/gen_sigs.py runs this analysis and makes from it
src/places.h, with which the plugin finds all of that in the program it is loaded into (it does not know builds). The six exes share the engine code the plugin uses, at
other addresses; every assertion below is checked for each. What a program does not have is None here and 0 in
exe_expect.h: the game has no editor command handler (so no "Code name" command, no codename mode) and no
res_bSaveInTextFormat (so no change to the world saving); the lobby menu cvars are not in the 2019 builds.
Usage: gen_expect.py <editor of 7 June 2019> <editor of 19 November 2026> <editor of 27 November 2026>
                     <game of 7 June 2019> <game of 19 November 2026> <game of 27 November 2026> <out.h>"""
import sys, struct, re

EDITOR, GAME = 'Sam2017_SeriousEditor.exe', 'Sam2017_Unrestricted.exe'

# The strings of the program the plugin's declarations point at (it adds no text of its own: only the names of the
# console variables, of daDumpAtlases and of sdbDebugBreak are its own). 'Code name' is the id and tooltip of the
# editor command.
STRINGS = [('EMPTY', ''), ('BOOL', 'BOOL'), ('INDEX', 'INDEX'), ('FLOAT', 'FLOAT'),
           ('DGM', 'DecapitatorGripMode'), ('MIN', 'min'), ('MAX', 'max'), ('ZERO', '0'), ('TWO', '2'),
           ('VOID', 'void'), ('CODENAME', 'Code name'), ('HALF', '0.5'), ('FIVE', '5.0')]
STRING_KEY = {s: k for k, s in STRINGS}
EDITOR_ONLY_STRINGS = ('CODENAME',)
CVARS = [  # name, engine type, declaration flags, "min", "max" (exe strings)
    ('hud_bShowGeometryInfo', 'BOOL', 0x10002, None, None),
    ('res_bSaveInTextFormat', 'INDEX', 0x10006, '0', '2'),
    ('scr_bUnsecureScripting', 'BOOL', 0x10002, None, None),
    ('prj_bUnlockAutoShotgunScope', 'BOOL', 0x10002, None, None),
    ('men_bMenuFrame', 'BOOL', 0x10002, None, None),
    ('prj_bAllowLevelChangeInEditor', 'BOOL', 0x10006, None, None),
    ('fxd_bShowDebug', 'BOOL', 0x10002, None, None),
    ('fil_bReportFileOpen', 'BOOL', 0x10002, None, None),
    ('md_bReportReadStats', 'BOOL', 0x10006, None, None),
    ('ren_bFreezeVisibility', 'BOOL', 0x10002, None, None),
    ('vis_bDebugReclassifiedRenderables', 'BOOL', 0x10002, None, None),
    ('sim_bForceSubStepping', 'BOOL', 0x10002, None, None),
    ('sim_fSubStepSize', 'FLOAT', 0x10002, None, None),
    ('sim_fSyncRate', 'FLOAT', 0x10002, None, None),
    ('sim_fJogForward', 'FLOAT', 0x10002, None, None),
    ('prf_bRecordFPSData', 'BOOL', 0x10002, None, None),
    ('prf_fDataSavingFrequency', 'FLOAT', 0x10006, None, None),
    ('hud_bShowCopyright', 'BOOL', 0x10006, None, None),
    ('prj_bDisableInGameMenu', 'BOOL', 0x10002, None, None),
    ('prj_bDisableConsole', 'BOOL', 0x10002, None, None),
    ('prj_bFreezeInfiniteViewBug', 'BOOL', 0x10006, None, None),
    ('prj_bFixInfiniteViewBug', 'BOOL', 0x10006, None, None),
    ('inp_bDebugTouchHUD', 'BOOL', 0x10002, None, None),
    ('prj_bDebugNotifications', 'BOOL', 0x10002, None, None),
    ('crm_fReportCachingTime', 'FLOAT', 0x10002, None, None),
    ('crm_iPreviewTileBoxes', 'INDEX', 0x10002, None, None),
    ('shb_bShowOccludees', 'INDEX', 0x10002, None, None),
    ('shb_bFastSort', 'BOOL', 0x10002, None, None),
    ('men_fNetricsaOverlayGain', 'FLOAT', 0x10002, None, None),
    ('men_fNetricsaOverlaySpeed', 'FLOAT', 0x10002, None, None),
    ('inp_fCutSceneHoldToSkipDuration', 'FLOAT', 0x10002, None, None),
    ('inp_fFingerRadiusMM', 'FLOAT', 0x10006, None, None),
    ('sim_fStepMin', 'FLOAT', 0x10002, None, None),
    ('sim_fStepMax', 'FLOAT', 0x10002, None, None),
    ('sim_fRealTimeFactor', 'FLOAT', 0x10002, None, None),
    ('efx_bShowEV', 'BOOL', 0x10002, None, None),
    ('plr_bPrintPlayerKillStats', 'BOOL', 0x10006, None, None),
    ('prj_dgmDecapitatorGripMode', 'DecapitatorGripMode', 0x10006, None, None),
    ('tex_bForbidLoading', 'BOOL', 0x10002, None, None),
    ('ren_bShowOccludees', 'BOOL', 0x10002, None, None),
    ('ren_iLogRenderQueue', 'INDEX', 0x10002, None, None),
    ('dbg_bShowReferences', 'BOOL', 0x10006, None, None),
    ('md_bLoadTypesWithExtraMembers', 'BOOL', 0x10002, None, None),
    ('md_iReportUnusedObjects', 'INDEX', 0x10006, None, None),
    ('res_bDebugResourceLoadingWaits', 'BOOL', 0x10002, None, None),
    ('fil_bPreferZips', 'BOOL', 0x10006, None, None),
    ('men_bDemoRecording', 'BOOL', 0x10002, None, None),
    ('men_bMenuReflection', 'BOOL', 0x10006, None, None),
    ('men_bShowWidgetRectangles', 'BOOL', 0x10006, None, None),
    ('men_bShowGlowRectangles', 'INDEX', 0x10002, None, None),
    ('men_bAttractMode', 'BOOL', 0x10006, None, None),
    ('men_fAttractDelay', 'FLOAT', 0x10002, None, None),
    ('men_bTestLobby', 'BOOL', 0x10002, None, None),
    ('men_bTestLobbyClient', 'BOOL', 0x10002, None, None),
    ('men_bTestLobbyPlayers', 'BOOL', 0x10002, None, None),
    ('prj_iShowAllLevels', 'INDEX', 0x10006, None, None),
    ('prj_bTopShooter', 'BOOL', 0x10006, None, None),
    ('ts_iAimingMode', 'INDEX', 0x10006, None, None),
    ('ts_b8DirectionAiming', 'BOOL', 0x10006, None, None),
    ('ts_b8DirectionMoving', 'BOOL', 0x10006, None, None),
    ('men_fMenuHyperbolaAsymptoteA', 'FLOAT', 0x10002, None, None),
    ('men_fMenuHyperbolaAsymptoteB', 'FLOAT', 0x10002, None, None),
    ('men_fMenuWobbleOffsetAmplitudeY', 'FLOAT', 0x10002, None, None),
    ('men_fMenuWobbleOffsetAmplitudeX', 'FLOAT', 0x10002, None, None),
    ('men_fMenuReflectionPlane', 'FLOAT', 0x10006, None, None),
    ('men_fMenuReflectionScale', 'FLOAT', 0x10006, None, None),
    ('men_fMenuNormPos', 'FLOAT', 0x10002, None, None),
    ('men_fMenuScrollFrontOffset', 'FLOAT', 0x10002, None, None),
    ('men_fMenuWobbleAngleFrequencyX', 'FLOAT', 0x10002, None, None),
    ('cht_ctAddLives', 'INDEX', 0x10002, None, None),
    ('men_fMenuHyperbolaNorthOpening', 'BOOL', 0x10002, None, None),
    ('prf_bShowProfiler', 'INDEX', 0x40002, None, None),
    ('md_bPrecaching', 'BOOL', 0x10006, None, None),
    ('fnt_fConsoleFontScale', 'FLOAT', 0x10006, '0.5', '5.0'),
    ('spwn_bEnableAutoDespawn', 'BOOL', 0x10006, None, None),
    ('cht_bUnlimitedTimeInPast', 'BOOL', 0x10002, None, None),
    ('plr_fSpeedOverride', 'FLOAT', 0x10006, None, None),
    ('ren_bDebugRenderer', 'BOOL', 0x10002, None, None),
    ('shb_iDumpBuffer', 'INDEX', 0x10002, None, None),
    ('shb_iBufferPreview', 'INDEX', 0x10002, None, None),
    ('shb_pixPreviewSize', 'INDEX', 0x10006, None, None),
    ('ren_bLogScreenshot', 'BOOL', 0x10002, None, None),
    ('ren_bDumpFastLights', 'BOOL', 0x10002, None, None),
    ('vis_iDumpScanBuffer', 'INDEX', 0x10002, None, None),
    ('vis_iDumpMirrorSpans', 'INDEX', 0x10002, None, None),
    ('men_fMenuScrollSpeedH', 'FLOAT', 0x10006, None, None),
    ('men_fMenuScrollSpeedV', 'FLOAT', 0x10006, None, None),
    ('men_fMenuScrollSpacingH', 'FLOAT', 0x10006, None, None),
    ('men_fMenuScrollSpacingV', 'FLOAT', 0x10006, None, None),
    ('men_fMenuScrollFadeout', 'FLOAT', 0x10006, None, None),
    ('men_fMenuWobbleOffsetFrequencyX', 'FLOAT', 0x10006, None, None),
    ('men_fMenuWobbleOffsetFrequencyY', 'FLOAT', 0x10006, None, None),
    ('men_fMenuWobbleOffsetFrequencyZ', 'FLOAT', 0x10006, None, None),
    ('men_fMenuWobbleAngleFrequencyY', 'FLOAT', 0x10006, None, None),
    ('men_fMenuWobbleAngleFrequencyZ', 'FLOAT', 0x10006, None, None),
    ('men_fMenuGradient', 'FLOAT', 0x10006, None, None),
    ('pro_bIsMatch', 'BOOL', 0x10006, None, None),
]
CV_ED19 = {
    'hud_bShowGeometryInfo': (0x2AB9874, [(0x0648693, 7)]),
    'res_bSaveInTextFormat': (0x1EFB2D8, [(0x0BD8BA6, 6), (0x1576FB2, 6)]),
    'scr_bUnsecureScripting': (0x2A72FD8, [(0x054A570, 7)]),
    'prj_bUnlockAutoShotgunScope': (0x3279248, [(0x0E8D721, 6)]),
    'men_bMenuFrame': (0x3289A70, [(0x139D2BF, 7)]),
    'prj_bAllowLevelChangeInEditor': (0x3278EAC, [(0x0F79886, 7)]),
    'fxd_bShowDebug': (0x2AC5C50, [(0x0543A9F, 7)]),
    'fil_bReportFileOpen': (0x31DE4C8, [(0x0B5A5AE, 7)]),
    'md_bReportReadStats': (0x31DE960, [(0x0B6B5C7, 7)]),
    'ren_bFreezeVisibility': (0x2AE7DF0, [(0x0788080, 7)]),
    'vis_bDebugReclassifiedRenderables': (0x2AAA23C, [(0x056ADD9, 7)]),
    'sim_bForceSubStepping': (0x2AAA610, [(0x057522C, 7)]),
    'sim_fSubStepSize': (0x28AE270, [(0x05750AE, 8)]),
    'sim_fSyncRate': (0x2AAA614, [(0x0571FA7, 8)]),
    'sim_fJogForward': (0x2AAA618, [(0x0571F8C, 8)]),
    'prf_bRecordFPSData': (0x3271C80, [(0x0D5295E, 6)]),
    'prf_fDataSavingFrequency': (0x3271C84, [(0x0D54C3C, 7)]),
    'hud_bShowCopyright': (0x327927C, [(0x1093EC4, 7)]),
    'prj_bDisableInGameMenu': (0x3279288, [(0x1214598, 6)]),
    'prj_bDisableConsole': (0x327928C, [(0x0F7C0A7, 7)]),
    'prj_bFreezeInfiniteViewBug': (0x3279290, [(0x0DEEAF4, 7)]),
    'prj_bFixInfiniteViewBug': (0x2986C44, [(0x0DEEAEB, 7)]),
    'inp_bDebugTouchHUD': (0x3289620, [(0x13828FD, 7)]),
    'prj_bDebugNotifications': (0x328D380, [(0x14C37CF, 7)]),
    'crm_fReportCachingTime': (0x2A60028, [(0x044786A, 8)]),
    'crm_iPreviewTileBoxes': (0x2A6002C, [(0x043F83D, 6)]),
    'shb_bShowOccludees': (0x2A83130, [(0x04DF1BF, 7)]),
    'shb_bFastSort': (0x2A83138, [(0x05EAC2E, 7)]),
    'men_fNetricsaOverlayGain': (0x2993220, [(0x146E4BB, 8)]),
    'men_fNetricsaOverlaySpeed': (0x2993224, [(0x146E90E, 8)]),
    'inp_fCutSceneHoldToSkipDuration': (0x2989334, [(0x108C224, 8)]),
    'inp_fFingerRadiusMM': (0x2989330, [(0x13368E1, 8)]),
    'sim_fStepMin': (0x28AE268, [(0x0571F94, 7)]),
    'sim_fStepMax': (0x28AE26C, [(0x0575057, 8)]),
    'sim_fRealTimeFactor': (0x28AE278, [(0x035A400, 8)]),
    'efx_bShowEV': (0x2A5D638, [(0x0429EE0, 7)]),
    'plr_bPrintPlayerKillStats': (0x327733C, [(0x0F11B09, 7)]),
    'prj_dgmDecapitatorGripMode': (0x298B58C, [(0x119276B, 7)]),
    'tex_bForbidLoading': (0x2A846CC, [(0x0561ECC, 6)]),
    'ren_bShowOccludees': (0x2A83134, [(0x051211E, 7)]),
    'ren_iLogRenderQueue': (0x2A83158, [(0x0511364, 6)]),
    'dbg_bShowReferences': (0x2AA7788, [(0x0544466, 7)]),
    'md_bLoadTypesWithExtraMembers': (0x31DE96C, [(0x015FE9B, 6)]),
    'md_iReportUnusedObjects': (0x31E55B8, [(0x0BB5AAF, 7)]),
    'res_bDebugResourceLoadingWaits': (0x31E1D0C, [(0x0B7ED9C, 6)]),
    'fil_bPreferZips': (0x31DE590, [(0x0B6018A, 7)]),
    'men_bDemoRecording': (0x32898D8, [(0x13CBAAE, 6)]),
    'men_bMenuReflection': (0x2990F2C, [(0x0F89104, 7)]),
    'men_bShowWidgetRectangles': (0x32898A8, [(0x13ACBD6, 7)]),
    'men_bShowGlowRectangles': (0x32898B0, [(0x145B90A, 7)]),
    'men_bAttractMode': (0x32898C4, [(0x0F89629, 7)]),
    'men_fAttractDelay': (0x2990BBC, [(0x0F89687, 7)]),
    'prj_iShowAllLevels': (0x32898D0, [(0x1396038, 7)]),
    'prj_bTopShooter': (0x32791F8, [(0x0DC9C30, 6)]),
    'ts_iAimingMode': (0x2986B50, [(0x109235D, 6)]),
    'ts_b8DirectionAiming': (0x3279200, [(0x0DD4443, 7)]),
    'ts_b8DirectionMoving': (0x32791FC, [(0x0DD42CB, 7)]),
    'men_fMenuHyperbolaAsymptoteA': (0x2990F04, [(0x139F92E, 8)]),
    'men_fMenuHyperbolaAsymptoteB': (0x2990F08, [(0x0F89B1D, 8)]),
    'men_fMenuWobbleOffsetAmplitudeY': (0x2990F0C, [(0x13A001E, 8)]),
    'men_fMenuWobbleOffsetAmplitudeX': (0x2990F10, [(0x13A0033, 8)]),
    'men_fMenuReflectionPlane': (0x2990F30, [(0x139EBDA, 8)]),
    'men_fMenuReflectionScale': (0x2990F3C, [(0x139EB9F, 8)]),
    'men_fMenuNormPos': (0x2990F38, [(0x139BE34, 8)]),
    'men_fMenuScrollFrontOffset': (0x2990F40, [(0x0F890C4, 8)]),
    'men_fMenuWobbleAngleFrequencyX': (0x2990F20, [(0x13A006C, 8)]),
    'cht_ctAddLives': (0x3274CD0, [(0x0E5D5CC, 6)]),
    'men_fMenuHyperbolaNorthOpening': (0x2990F00, [(0x139F983, 7)]),
    'prf_bShowProfiler': (0x31E5580, [(0x0B8DBCD, 6)]),
    'md_bPrecaching': (0x31DE964, [(0x0B7E373, 7)]),
    'fnt_fConsoleFontScale': (0x2899F94, [(0x0E918D5, 8)]),
    'spwn_bEnableAutoDespawn': (0x2984B20, [(0x0ED051A, 7)]),
    'cht_bUnlimitedTimeInPast': (0x3274C94, [(0x14FD726, 7)]),
    'plr_fSpeedOverride': (0x2983534, [(0x0DD9B76, 8)]),
    'ren_bDebugRenderer': (0x2AB8A60, [(0x0630E7C, 6)]),
    'shb_iDumpBuffer': (0x2AE5614, [(0x0511DD4, 6)]),
    'shb_iBufferPreview': (0x2AE5618, [(0x0511D9D, 6)]),
    'shb_pixPreviewSize': (0x2903730, [(0x0759F16, 9)]),
    'ren_bLogScreenshot': (0x2A8315C, [(0x051137A, 6)]),
    'ren_bDumpFastLights': (0x2AC62E0, [(0x072ECE3, 7)]),
    'vis_iDumpScanBuffer': (0x2AE6EC0, [(0x077DDF8, 6)]),
    'vis_iDumpMirrorSpans': (0x2AE6EC4, [(0x077DE26, 6)]),
    'men_fMenuScrollSpeedH': (0x2990EE8, [(0x0F89B59, 8)]),
    'men_fMenuScrollSpeedV': (0x2990EEC, [(0x139EB0D, 8)]),
    'men_fMenuScrollSpacingH': (0x2990EF0, [(0x0F89AFD, 8)]),
    'men_fMenuScrollSpacingV': (0x2990EF4, [(0x1464D5B, 8)]),
    'men_fMenuScrollFadeout': (0x2990EFC, [(0x139BC53, 8)]),
    'men_fMenuWobbleOffsetFrequencyX': (0x2990F14, [(0x139FF83, 8)]),
    'men_fMenuWobbleOffsetFrequencyY': (0x2990F18, [(0x139FFC2, 8)]),
    'men_fMenuWobbleOffsetFrequencyZ': (0x2990F1C, [(0x139FFF6, 8)]),
    'men_fMenuWobbleAngleFrequencyY': (0x2990F24, [(0x13A00A0, 8)]),
    'men_fMenuWobbleAngleFrequencyZ': (0x2990F28, [(0x13A00D1, 8)]),
    'men_fMenuGradient': (0x2990F34, [(0x13A3FB8, 8)]),
    'pro_bIsMatch': (0x31E57B0, [(0x13A95CD, 7)]),
}
STR_ED19 = {'': 0x1B77AB0, 'BOOL': 0x1B78278, 'INDEX': 0x1B787BC, 'FLOAT': 0x1B8DB5C, 'DecapitatorGripMode': 0x229B948, 'min': 0x1BA67BC, 'max': 0x1BA67C4, '0': 0x1BA26F4, '2': 0x1B783EC, 'void': 0x1B7AB40, 'Code name': 0x1BAA630, '0.5': 0x2059224, '5.0': 0x1D7ED08}
CV_ED26 = {
    'hud_bShowGeometryInfo': (0x2B1ACA8, [(0x0648733, 7)]),
    'res_bSaveInTextFormat': (0x1F3C158, [(0x0BD8A36, 6), (0x15B6CE2, 6)]),
    'scr_bUnsecureScripting': (0x2AD4488, [(0x054A380, 7)]),
    'prj_bUnlockAutoShotgunScope': (0x32DA35C, [(0x0EC5E51, 6)]),
    'men_bMenuFrame': (0x32EABA0, [(0x13D755F, 7)]),
    'prj_bAllowLevelChangeInEditor': (0x32D9FBC, [(0x0FB2236, 7)]),
    'fxd_bShowDebug': (0x2B27120, [(0x054389F, 7)]),
    'fil_bReportFileOpen': (0x323F988, [(0x0B5A5BE, 7)]),
    'md_bReportReadStats': (0x323FE20, [(0x0B6B777, 7)]),
    'ren_bFreezeVisibility': (0x2B492B0, [(0x0787ED0, 7)]),
    'vis_bDebugReclassifiedRenderables': (0x2B0B70C, [(0x056AD89, 7)]),
    'sim_bForceSubStepping': (0x2B0BAE0, [(0x057529C, 7)]),
    'sim_fSubStepSize': (0x2917280, [(0x057511E, 8)]),
    'sim_fSyncRate': (0x2B0BAE4, [(0x0571F67, 8)]),
    'sim_fJogForward': (0x2B0BAE8, [(0x0571F4C, 8)]),
    'prf_bRecordFPSData': (0x32D2D58, [(0x0D8A3AE, 6)]),
    'prf_fDataSavingFrequency': (0x32D2D5C, [(0x0D8C68C, 7)]),
    'hud_bShowCopyright': (0x32DA390, [(0x10CCC94, 7)]),
    'prj_bDisableInGameMenu': (0x32DA39C, [(0x124E0D8, 6)]),
    'prj_bDisableConsole': (0x32DA3A0, [(0x0FB4B37, 7)]),
    'prj_bFreezeInfiniteViewBug': (0x32DA3A4, [(0x0E27124, 7)]),
    'prj_bFixInfiniteViewBug': (0x29E77A4, [(0x0E2711B, 7)]),
    'inp_bDebugTouchHUD': (0x32EA758, [(0x13BCC5D, 7)]),
    'prj_bDebugNotifications': (0x32EE638, [(0x150296F, 7)]),
    'crm_fReportCachingTime': (0x2AC14E8, [(0x044699A, 8)]),
    'crm_iPreviewTileBoxes': (0x2AC14EC, [(0x043E9AD, 6)]),
    'shb_bShowOccludees': (0x2AE4600, [(0x04DE83F, 7)]),
    'shb_bFastSort': (0x2AE4608, [(0x05EAA7E, 7)]),
    'men_fNetricsaOverlayGain': (0x29F3F14, [(0x14AD3FB, 8)]),
    'men_fNetricsaOverlaySpeed': (0x29F3F18, [(0x14AD84E, 8)]),
    'inp_fCutSceneHoldToSkipDuration': (0x29E9E44, [(0x10C52A8, 8)]),
    'inp_fFingerRadiusMM': (0x29E9E40, [(0x1370A61, 8)]),
    'sim_fStepMin': (0x2917278, [(0x0571F54, 7)]),
    'sim_fStepMax': (0x291727C, [(0x05750C7, 8)]),
    'sim_fRealTimeFactor': (0x2917288, [(0x03598A0, 8)]),
    'efx_bShowEV': (0x2ABE2F0, [(0x0429230, 7)]),
    'plr_bPrintPlayerKillStats': (0x32D87BC, [(0x0F4A149, 7)]),
    'prj_dgmDecapitatorGripMode': (0x29EC09C, [(0x11CC1FB, 7)]),
    'tex_bForbidLoading': (0x2AE5B9C, [(0x0561D2C, 6)]),
    'ren_bShowOccludees': (0x2AE4604, [(0x0511B5E, 7)]),
    'ren_iLogRenderQueue': (0x2AE4628, [(0x0510DA4, 6)]),
    'dbg_bShowReferences': (0x2B08C58, [(0x0544266, 7)]),
    'md_bLoadTypesWithExtraMembers': (0x323FE2C, [(0x016033B, 6)]),
    'md_iReportUnusedObjects': (0x3246A78, [(0x0BB593F, 7)]),
    'res_bDebugResourceLoadingWaits': (0x32431CC, [(0x0B7EFBC, 6)]),
    'fil_bPreferZips': (0x323FA50, [(0x0B601BA, 7)]),
    'men_bDemoRecording': (0x32EA9F8, [(0x1405A1E, 6)]),
    'men_bMenuReflection': (0x29F1A3C, [(0x0FC1C34, 7)]),
    'men_bShowWidgetRectangles': (0x32EA9C8, [(0x13E6DF6, 7)]),
    'men_bShowGlowRectangles': (0x32EA9D0, [(0x149A2AA, 7)]),
    'men_bAttractMode': (0x32EA9E4, [(0x0FC2159, 7)]),
    'men_fAttractDelay': (0x29F16C4, [(0x0FC21B7, 7)]),
    'men_bTestLobby': (0x32EBB48, [(0x1439929, 7)]),
    'men_bTestLobbyClient': (0x32EBD2C, [(0x1441773, 6)]),
    'men_bTestLobbyPlayers': (0x32EBD28, [(0x144200B, 7)]),
    'prj_iShowAllLevels': (0x32EA9F0, [(0x13D0358, 7)]),
    'prj_bTopShooter': (0x32DA308, [(0x0E01827, 6)]),
    'ts_iAimingMode': (0x29E76B0, [(0x10CB3CA, 6)]),
    'ts_b8DirectionAiming': (0x32DA310, [(0x0E0BFA3, 7)]),
    'ts_b8DirectionMoving': (0x32DA30C, [(0x0E0BE2B, 7)]),
    'men_fMenuHyperbolaAsymptoteA': (0x29F1A14, [(0x13D9BCE, 8)]),
    'men_fMenuHyperbolaAsymptoteB': (0x29F1A18, [(0x0FC264D, 8)]),
    'men_fMenuWobbleOffsetAmplitudeY': (0x29F1A1C, [(0x13DA2BE, 8)]),
    'men_fMenuWobbleOffsetAmplitudeX': (0x29F1A20, [(0x13DA2D3, 8)]),
    'men_fMenuReflectionPlane': (0x29F1A40, [(0x13D8E7A, 8)]),
    'men_fMenuReflectionScale': (0x29F1A4C, [(0x13D8E3F, 8)]),
    'men_fMenuNormPos': (0x29F1A48, [(0x13D6144, 8)]),
    'men_fMenuScrollFrontOffset': (0x29F1A50, [(0x0FC1BF4, 8)]),
    'men_fMenuWobbleAngleFrequencyX': (0x29F1A30, [(0x13DA30C, 8)]),
    'cht_ctAddLives': (0x32D5DA8, [(0x0E95C1C, 6)]),
    'men_fMenuHyperbolaNorthOpening': (0x29F1A10, [(0x13D9C23, 7)]),
    'md_bPrecaching': (0x323FE24, [(0x0B7E593, 7)]),
    'fnt_fConsoleFontScale': (0x2902FA0, [(0x0ECA005, 8)]),
    'spwn_bEnableAutoDespawn': (0x29E5640, [(0x0F08ABA, 7)]),
    'cht_bUnlimitedTimeInPast': (0x32D5D6C, [(0x153CED6, 7)]),
    'plr_fSpeedOverride': (0x29E3F8C, [(0x0E11FB6, 8)]),
    'ren_bDebugRenderer': (0x2B19F30, [(0x063101C, 6)]),
    'shb_iDumpBuffer': (0x2B46AD4, [(0x0511814, 6)]),
    'shb_iBufferPreview': (0x2B46AD8, [(0x05117DD, 6)]),
    'shb_pixPreviewSize': (0x296C6C0, [(0x0759CA6, 9)]),
    'ren_bLogScreenshot': (0x2AE462C, [(0x0510DBA, 6)]),
    'ren_bDumpFastLights': (0x2B277A0, [(0x072E7C3, 7)]),
    'vis_iDumpScanBuffer': (0x2B48380, [(0x077DC18, 6)]),
    'vis_iDumpMirrorSpans': (0x2B48384, [(0x077DC46, 6)]),
    'men_fMenuScrollSpeedH': (0x29F19F8, [(0x0FC2689, 8)]),
    'men_fMenuScrollSpeedV': (0x29F19FC, [(0x13D8DAD, 8)]),
    'men_fMenuScrollSpacingH': (0x29F1A00, [(0x0FC262D, 8)]),
    'men_fMenuScrollSpacingV': (0x29F1A04, [(0x14A390B, 8)]),
    'men_fMenuScrollFadeout': (0x29F1A0C, [(0x13D5F73, 8)]),
    'men_fMenuWobbleOffsetFrequencyX': (0x29F1A24, [(0x13DA223, 8)]),
    'men_fMenuWobbleOffsetFrequencyY': (0x29F1A28, [(0x13DA262, 8)]),
    'men_fMenuWobbleOffsetFrequencyZ': (0x29F1A2C, [(0x13DA296, 8)]),
    'men_fMenuWobbleAngleFrequencyY': (0x29F1A34, [(0x13DA340, 8)]),
    'men_fMenuWobbleAngleFrequencyZ': (0x29F1A38, [(0x13DA371, 8)]),
    'men_fMenuGradient': (0x29F1A44, [(0x13DE258, 8)]),
    'pro_bIsMatch': (0x3246C70, [(0x13E385D, 7)]),
}
STR_ED26 = {'': 0x1BB7AB0, 'BOOL': 0x1BB8278, 'INDEX': 0x1BB87BC, 'FLOAT': 0x1BCDB5C, 'DecapitatorGripMode': 0x22FE8E8, 'min': 0x1BE67BC, 'max': 0x1BE67C4, '0': 0x1BE26F4, '2': 0x1BB83EC, 'void': 0x1BBAB40, 'Code name': 0x1BEA630, '0.5': 0x20AB7E4, '5.0': 0x1DBF918}
CV_GM19 = {
    'hud_bShowGeometryInfo': (0x1E14804, [(0x0B83C73, 7)]),
    'scr_bUnsecureScripting': (0x1DCB238, [(0x0CEC636, 7)]),
    'prj_bUnlockAutoShotgunScope': (0x1D87F48, [(0x02513D1, 6)]),
    'men_bMenuFrame': (0x1DA0140, [(0x06D8A6F, 7)]),
    'fxd_bShowDebug': (0x1DFB3A0, [(0x0A09F2F, 7)]),
    'fil_bReportFileOpen': (0x1E6CF28, [(0x0DC7ADE, 7)]),
    'md_bReportReadStats': (0x1EEDBB0, [(0x0DF3EBF, 7)]),
    'ren_bFreezeVisibility': (0x1E3BD20, [(0x0C91370, 7)]),
    'vis_bDebugReclassifiedRenderables': (0x1E008CC, [(0x09FB228, 10)]),
    'sim_bForceSubStepping': (0x1DF51B0, [(0x09FB108, 7)]),
    'sim_fSubStepSize': (0x1CC9D00, [(0x09FAD2A, 8)]),
    'sim_fSyncRate': (0x1DF51B4, [(0x0311D96, 8)]),
    'sim_fJogForward': (0x1DF51B8, [(0x0075C5D, 8)]),
    'prf_bRecordFPSData': (0x1D8D548, [(0x01CE6E7, 7)]),
    'prf_fDataSavingFrequency': (0x1D8D54C, [(0x01F073C, 7)]),
    'hud_bShowCopyright': (0x1D87F7C, [(0x0242EC4, 7)]),
    'prj_bDisableInGameMenu': (0x1D87F88, [(0x04986F8, 6)]),
    'prj_bDisableConsole': (0x1D87F8C, [(0x00681F7, 7)]),
    'prj_bFreezeInfiniteViewBug': (0x1D87F90, [(0x02A9605, 7)]),
    'prj_bFixInfiniteViewBug': (0x1C9BBB4, [(0x02A95FC, 7)]),
    'inp_bDebugTouchHUD': (0x1D9FCE0, [(0x06BE04D, 7)]),
    'prj_bDebugNotifications': (0x1DA3F88, [(0x081700F, 7)]),
    'crm_fReportCachingTime': (0x1DB1478, [(0x0952D2A, 8)]),
    'crm_iPreviewTileBoxes': (0x1DB147C, [(0x094AF5D, 6)]),
    'shb_bShowOccludees': (0x1DF6310, [(0x09E052F, 7)]),
    'shb_bFastSort': (0x1DF6318, [(0x0BA6F6E, 7)]),
    'men_fNetricsaOverlayGain': (0x1CAB620, [(0x07AAB5B, 8)]),
    'men_fNetricsaOverlaySpeed': (0x1CAB624, [(0x07AAFAE, 8)]),
    'inp_fCutSceneHoldToSkipDuration': (0x1C9F0E4, [(0x023B2AE, 8)]),
    'inp_fFingerRadiusMM': (0x1C9F0E0, [(0x0670A11, 8)]),
    'sim_fStepMin': (0x1CC9CF8, [(0x09F7914, 7)]),
    'sim_fStepMax': (0x1CC9CFC, [(0x09FABA2, 8)]),
    'sim_fRealTimeFactor': (0x1CC9D08, [(0x01DDB62, 8)]),
    'efx_bShowEV': (0x1DB22D4, [(0x0964390, 7)]),
    'plr_bPrintPlayerKillStats': (0x1D8A16C, [(0x0103269, 7)]),
    'prj_dgmDecapitatorGripMode': (0x1CA1FDC, [(0x040868B, 7)]),
    'tex_bForbidLoading': (0x1DD40DC, [(0x0B92DBC, 6)]),
    'ren_bShowOccludees': (0x1DF6314, [(0x0A1911E, 7)]),
    'ren_iLogRenderQueue': (0x1DF6348, [(0x0A18404, 6)]),
    'dbg_bShowReferences': (0x1DF5BF8, [(0x0A0A8F6, 7)]),
    'md_bLoadTypesWithExtraMembers': (0x1EEDBBC, [(0x004F192, 6)]),
    'md_iReportUnusedObjects': (0x1EF21A0, [(0x0E491AF, 7)]),
    'res_bDebugResourceLoadingWaits': (0x1EEE48C, [(0x0E0AF3C, 6)]),
    'fil_bPreferZips': (0x1E6D1A0, [(0x0DDAD3A, 7)]),
    'men_bDemoRecording': (0x1D9FF98, [(0x070732E, 6)]),
    'men_bMenuReflection': (0x1CA932C, [(0x0075894, 7)]),
    'men_bShowWidgetRectangles': (0x1D9FF68, [(0x06E8346, 7)]),
    'men_bShowGlowRectangles': (0x1D9FF70, [(0x0797AFA, 7)]),
    'men_bAttractMode': (0x1D9FF84, [(0x0075DB9, 7)]),
    'men_fAttractDelay': (0x1CA8FBC, [(0x0075E17, 7)]),
    'prj_iShowAllLevels': (0x1D9FF90, [(0x06D17E8, 7)]),
    'prj_bTopShooter': (0x1D87EF8, [(0x024129E, 7)]),
    'ts_iAimingMode': (0x1C9BAC0, [(0x02412ED, 6)]),
    'ts_b8DirectionAiming': (0x1D87F00, [(0x028F193, 7)]),
    'ts_b8DirectionMoving': (0x1D87EFC, [(0x028F01B, 7)]),
    'men_fMenuHyperbolaAsymptoteA': (0x1CA9304, [(0x06DB0DE, 8)]),
    'men_fMenuHyperbolaAsymptoteB': (0x1CA9308, [(0x00762AD, 8)]),
    'men_fMenuWobbleOffsetAmplitudeY': (0x1CA930C, [(0x06DB7CE, 8)]),
    'men_fMenuWobbleOffsetAmplitudeX': (0x1CA9310, [(0x06DB7E3, 8)]),
    'men_fMenuReflectionPlane': (0x1CA9330, [(0x06DA38A, 8)]),
    'men_fMenuReflectionScale': (0x1CA933C, [(0x06DA34F, 8)]),
    'men_fMenuNormPos': (0x1CA9338, [(0x06D7644, 8)]),
    'men_fMenuScrollFrontOffset': (0x1CA9340, [(0x0075854, 8)]),
    'men_fMenuWobbleAngleFrequencyX': (0x1CA9320, [(0x06DB81C, 8)]),
    'cht_ctAddLives': (0x1DA2630, [(0x06E571D, 6)]),
    'men_fMenuHyperbolaNorthOpening': (0x1CA9300, [(0x06DB133, 7)]),
    'prf_bShowProfiler': (0x1EF1878, [(0x01ECA97, 10)]),
    'md_bPrecaching': (0x1EEDBB4, [(0x0E0A50F, 7)]),
    'fnt_fConsoleFontScale': (0x1CC719C, [(0x0255585, 8)]),
    'spwn_bEnableAutoDespawn': (0x1CA49C0, [(0x0526D3A, 7)]),
    'cht_bUnlimitedTimeInPast': (0x1DA25F4, [(0x0859C76, 7)]),
    'plr_fSpeedOverride': (0x1C9F7B4, [(0x02944E6, 8)]),
    'ren_bDebugRenderer': (0x1E031F0, [(0x0B1A3DC, 6)]),
    'shb_iDumpBuffer': (0x1E36E94, [(0x0A18DD4, 6)]),
    'shb_iBufferPreview': (0x1E36E98, [(0x0A18D9D, 6)]),
    'shb_pixPreviewSize': (0x1D2F430, [(0x0C584A6, 9)]),
    'ren_bLogScreenshot': (0x1DF634C, [(0x0A1841A, 6)]),
    'ren_bDumpFastLights': (0x1E1D1C0, [(0x0C40713, 7)]),
    'vis_iDumpScanBuffer': (0x1E382E0, [(0x0C7D788, 6)]),
    'vis_iDumpMirrorSpans': (0x1E382E4, [(0x0C7D7B6, 6)]),
    'men_fMenuScrollSpeedH': (0x1CA92E8, [(0x00762E9, 8)]),
    'men_fMenuScrollSpeedV': (0x1CA92EC, [(0x06DA2BD, 8)]),
    'men_fMenuScrollSpacingH': (0x1CA92F0, [(0x007628D, 8)]),
    'men_fMenuScrollSpacingV': (0x1CA92F4, [(0x07A11DB, 8)]),
    'men_fMenuScrollFadeout': (0x1CA92FC, [(0x06D7473, 8)]),
    'men_fMenuWobbleOffsetFrequencyX': (0x1CA9314, [(0x06DB733, 8)]),
    'men_fMenuWobbleOffsetFrequencyY': (0x1CA9318, [(0x06DB772, 8)]),
    'men_fMenuWobbleOffsetFrequencyZ': (0x1CA931C, [(0x06DB7A6, 8)]),
    'men_fMenuWobbleAngleFrequencyY': (0x1CA9324, [(0x06DB850, 8)]),
    'men_fMenuWobbleAngleFrequencyZ': (0x1CA9328, [(0x06DB881, 8)]),
    'men_fMenuGradient': (0x1CA9334, [(0x06DF768, 8)]),
    'pro_bIsMatch': (0x1EEE4E4, [(0x06E4DAD, 7)]),
}
STR_GM19 = {'': 0x12830B0, 'BOOL': 0x12836DC, 'INDEX': 0x129EB64, 'FLOAT': 0x12A06D4, 'DecapitatorGripMode': 0x14FB738, 'min': 0x12A5EE4, 'max': 0x12A5EEC, '0': 0x12A5EE8, '2': 0x129E654, 'void': 0x128364C, '0.5': 0x1438900, '5.0': 0x14DDC5C}
CV_GM26 = {
    'hud_bShowGeometryInfo': (0x1DAF408, [(0x0AEADE3, 7)]),
    'scr_bUnsecureScripting': (0x1D65EB8, [(0x0C52F46, 7)]),
    'prj_bUnlockAutoShotgunScope': (0x1D228EC, [(0x0250A71, 6)]),
    'men_bMenuFrame': (0x1D3AB10, [(0x06D81CF, 7)]),
    'fxd_bShowDebug': (0x1D96030, [(0x09710CF, 7)]),
    'fil_bReportFileOpen': (0x1E07BC8, [(0x0D2E38E, 7)]),
    'md_bReportReadStats': (0x1E88830, [(0x0D5929F, 7)]),
    'ren_bFreezeVisibility': (0x1DD69C0, [(0x0BF7BA0, 7)]),
    'vis_bDebugReclassifiedRenderables': (0x1D9B55C, [(0x09624E6, 10)]),
    'sim_bForceSubStepping': (0x1D8FE40, [(0x0962463, 7)]),
    'sim_fSubStepSize': (0x1C6EE00, [(0x09622E8, 8)]),
    'sim_fSyncRate': (0x1D8FE44, [(0x0311A96, 8)]),
    'sim_fJogForward': (0x1D8FE48, [(0x00758BD, 8)]),
    'prf_bRecordFPSData': (0x1D27EE0, [(0x01CE697, 7)]),
    'prf_fDataSavingFrequency': (0x1D27EE4, [(0x01F018C, 7)]),
    'hud_bShowCopyright': (0x1D22920, [(0x02423B4, 7)]),
    'prj_bDisableInGameMenu': (0x1D2292C, [(0x0498068, 6)]),
    'prj_bDisableConsole': (0x1D22930, [(0x0067F97, 7)]),
    'prj_bFreezeInfiniteViewBug': (0x1D22934, [(0x02A96C5, 7)]),
    'prj_bFixInfiniteViewBug': (0x1C42BF4, [(0x02A96BC, 7)]),
    'inp_bDebugTouchHUD': (0x1D3A6B8, [(0x06BD67D, 7)]),
    'prj_bDebugNotifications': (0x1D3EA90, [(0x081A94F, 7)]),
    'crm_fReportCachingTime': (0x1D4B928, [(0x08BA59A, 8)]),
    'crm_iPreviewTileBoxes': (0x1D4B92C, [(0x08B287D, 6)]),
    'shb_bShowOccludees': (0x1D90FB0, [(0x0947B3F, 7)]),
    'shb_bFastSort': (0x1D90FB8, [(0x0B0F32E, 7)]),
    'men_fNetricsaOverlayGain': (0x1C527E4, [(0x07AEF6B, 8)]),
    'men_fNetricsaOverlaySpeed': (0x1C527E8, [(0x07AF3BE, 8)]),
    'inp_fCutSceneHoldToSkipDuration': (0x1C460C4, [(0x023AB59, 8)]),
    'inp_fFingerRadiusMM': (0x1C460C0, [(0x0670571, 8)]),
    'sim_fStepMin': (0x1C6EDF8, [(0x095F0C4, 7)]),
    'sim_fStepMax': (0x1C6EDFC, [(0x0962291, 8)]),
    'sim_fRealTimeFactor': (0x1C6EE08, [(0x01DCFC2, 8)]),
    'efx_bShowEV': (0x1D4C920, [(0x08CBC30, 7)]),
    'plr_bPrintPlayerKillStats': (0x1D24614, [(0x0102A39, 7)]),
    'prj_dgmDecapitatorGripMode': (0x1C48FBC, [(0x040858B, 7)]),
    'tex_bForbidLoading': (0x1D6ED6C, [(0x0AFB16C, 6)]),
    'ren_bShowOccludees': (0x1D90FB4, [(0x098051E, 7)]),
    'ren_iLogRenderQueue': (0x1D90FD8, [(0x097F804, 6)]),
    'dbg_bShowReferences': (0x1D90888, [(0x0971A96, 7)]),
    'md_bLoadTypesWithExtraMembers': (0x1E8883C, [(0x004F0C7, 6)]),
    'md_iReportUnusedObjects': (0x1E8CDA0, [(0x0DABC8F, 7)]),
    'res_bDebugResourceLoadingWaits': (0x1E8910C, [(0x0D701EC, 6)]),
    'fil_bPreferZips': (0x1E07E30, [(0x0D405FA, 7)]),
    'men_bDemoRecording': (0x1D3A958, [(0x0706CEE, 6)]),
    'men_bMenuReflection': (0x1C5030C, [(0x00754F4, 7)]),
    'men_bShowWidgetRectangles': (0x1D3A928, [(0x06E7C56, 7)]),
    'men_bShowGlowRectangles': (0x1D3A930, [(0x079BC0A, 7)]),
    'men_bAttractMode': (0x1D3A944, [(0x0075A19, 7)]),
    'men_fAttractDelay': (0x1C4FF94, [(0x0075A77, 7)]),
    'men_bTestLobby': (0x1D3BAB8, [(0x073B23B, 7)]),
    'men_bTestLobbyClient': (0x1D3BC9C, [(0x0743363, 6)]),
    'men_bTestLobbyPlayers': (0x1D3BC98, [(0x0743BFB, 7)]),
    'prj_iShowAllLevels': (0x1D3A950, [(0x06D0F38, 7)]),
    'prj_bTopShooter': (0x1D22898, [(0x0240A9B, 7)]),
    'ts_iAimingMode': (0x1C42B00, [(0x0240AEA, 6)]),
    'ts_b8DirectionAiming': (0x1D228A0, [(0x028EDE3, 7)]),
    'ts_b8DirectionMoving': (0x1D2289C, [(0x028EC6B, 7)]),
    'men_fMenuHyperbolaAsymptoteA': (0x1C502E4, [(0x06DA83E, 8)]),
    'men_fMenuHyperbolaAsymptoteB': (0x1C502E8, [(0x0075F0D, 8)]),
    'men_fMenuWobbleOffsetAmplitudeY': (0x1C502EC, [(0x06DAF2E, 8)]),
    'men_fMenuWobbleOffsetAmplitudeX': (0x1C502F0, [(0x06DAF43, 8)]),
    'men_fMenuReflectionPlane': (0x1C50310, [(0x06D9AEA, 8)]),
    'men_fMenuReflectionScale': (0x1C5031C, [(0x06D9AAF, 8)]),
    'men_fMenuNormPos': (0x1C50318, [(0x06D6D94, 8)]),
    'men_fMenuScrollFrontOffset': (0x1C50320, [(0x00754B4, 8)]),
    'men_fMenuWobbleAngleFrequencyX': (0x1C50300, [(0x06DAF7C, 8)]),
    'cht_ctAddLives': (0x1D3D168, [(0x06E4F0D, 6)]),
    'men_fMenuHyperbolaNorthOpening': (0x1C502E0, [(0x06DA893, 7)]),
    'md_bPrecaching': (0x1E88834, [(0x0D6F7BF, 7)]),
    'fnt_fConsoleFontScale': (0x1C6C298, [(0x0254CD5, 8)]),
    'spwn_bEnableAutoDespawn': (0x1C4B9A0, [(0x052618A, 7)]),
    'cht_bUnlimitedTimeInPast': (0x1D3D12C, [(0x085D336, 7)]),
    'plr_fSpeedOverride': (0x1C466CC, [(0x0294A76, 8)]),
    'ren_bDebugRenderer': (0x1D9DE80, [(0x0A817BC, 6)]),
    'shb_iDumpBuffer': (0x1DD1B34, [(0x09801D4, 6)]),
    'shb_iBufferPreview': (0x1DD1B38, [(0x098019D, 6)]),
    'shb_pixPreviewSize': (0x1CD44A0, [(0x0BBF106, 9)]),
    'ren_bLogScreenshot': (0x1D90FDC, [(0x097F81A, 6)]),
    'ren_bDumpFastLights': (0x1DB7E60, [(0x0BA7923, 7)]),
    'vis_iDumpScanBuffer': (0x1DD2F80, [(0x0BE42C8, 6)]),
    'vis_iDumpMirrorSpans': (0x1DD2F84, [(0x0BE42F6, 6)]),
    'men_fMenuScrollSpeedH': (0x1C502C8, [(0x0075F49, 8)]),
    'men_fMenuScrollSpeedV': (0x1C502CC, [(0x06D9A1D, 8)]),
    'men_fMenuScrollSpacingH': (0x1C502D0, [(0x0075EED, 8)]),
    'men_fMenuScrollSpacingV': (0x1C502D4, [(0x07A539B, 8)]),
    'men_fMenuScrollFadeout': (0x1C502DC, [(0x06D6BB3, 8)]),
    'men_fMenuWobbleOffsetFrequencyX': (0x1C502F4, [(0x06DAE93, 8)]),
    'men_fMenuWobbleOffsetFrequencyY': (0x1C502F8, [(0x06DAED2, 8)]),
    'men_fMenuWobbleOffsetFrequencyZ': (0x1C502FC, [(0x06DAF06, 8)]),
    'men_fMenuWobbleAngleFrequencyY': (0x1C50304, [(0x06DAFB0, 8)]),
    'men_fMenuWobbleAngleFrequencyZ': (0x1C50308, [(0x06DAFE1, 8)]),
    'men_fMenuGradient': (0x1C50314, [(0x06DEEC8, 8)]),
    'pro_bIsMatch': (0x1E89164, [(0x06E459D, 7)]),
}
STR_GM26 = {'': 0x1219040, 'BOOL': 0x121966C, 'INDEX': 0x1234A94, 'FLOAT': 0x1236604, 'DecapitatorGripMode': 0x1492088, 'min': 0x123BF1C, 'max': 0x123BF24, '0': 0x123BF20, '2': 0x1234584, 'void': 0x12195DC, '0.5': 0x13CFEF0, '5.0': 0x1476EC4}
# 27 November 2026: the same code and data as 19 November 2026, at other addresses (matched function by function)
CV_ED27 = {
    'hud_bShowGeometryInfo': (0x2B1BCA8, [(0x0648EC3, 7)]),
    'res_bSaveInTextFormat': (0x1F3D198, [(0x0BD91A6, 6), (0x15B6962, 6)]),
    'scr_bUnsecureScripting': (0x2AD5488, [(0x054AC90, 7)]),
    'prj_bUnlockAutoShotgunScope': (0x32DB35C, [(0x0EC69A1, 6)]),
    'men_bMenuFrame': (0x32EBBB4, [(0x13D7A3F, 7)]),
    'prj_bAllowLevelChangeInEditor': (0x32DAFBC, [(0x0FB2EB6, 7)]),
    'fxd_bShowDebug': (0x2B28120, [(0x05441EF, 7)]),
    'fil_bReportFileOpen': (0x3240988, [(0x0B5AB2E, 7)]),
    'md_bReportReadStats': (0x3240E20, [(0x0B6BB57, 7)]),
    'ren_bFreezeVisibility': (0x2B4A2B0, [(0x07883D0, 7)]),
    'vis_bDebugReclassifiedRenderables': (0x2B0C70C, [(0x056B4B9, 7)]),
    'sim_bForceSubStepping': (0x2B0CAE0, [(0x05759CC, 7)]),
    'sim_fSubStepSize': (0x2918280, [(0x057584E, 8)]),
    'sim_fSyncRate': (0x2B0CAE4, [(0x05726B7, 8)]),
    'sim_fJogForward': (0x2B0CAE8, [(0x057269C, 8)]),
    'prf_bRecordFPSData': (0x32D3D58, [(0x0D8A98E, 6)]),
    'prf_fDataSavingFrequency': (0x32D3D5C, [(0x0D8CE0C, 7)]),
    'hud_bShowCopyright': (0x32DB390, [(0x10CD5A4, 7)]),
    'prj_bDisableInGameMenu': (0x32DB39C, [(0x124E498, 6)]),
    'prj_bDisableConsole': (0x32DB3A0, [(0x0FB57B7, 7)]),
    'prj_bFreezeInfiniteViewBug': (0x32DB3A4, [(0x0E279C4, 7)]),
    'prj_bFixInfiniteViewBug': (0x29E87A4, [(0x0E279BB, 7)]),
    'inp_bDebugTouchHUD': (0x32EB758, [(0x13BD1AD, 7)]),
    'prj_bDebugNotifications': (0x32EF638, [(0x15026FF, 7)]),
    'crm_fReportCachingTime': (0x2AC24E8, [(0x0446CEA, 8)]),
    'crm_iPreviewTileBoxes': (0x2AC24EC, [(0x043ECFD, 6)]),
    'shb_bShowOccludees': (0x2AE5600, [(0x04DF24F, 7)]),
    'shb_bFastSort': (0x2AE5608, [(0x05EB83E, 7)]),
    'men_fNetricsaOverlayGain': (0x29F4F14, [(0x14AD0BB, 8)]),
    'men_fNetricsaOverlaySpeed': (0x29F4F18, [(0x14AD50E, 8)]),
    'inp_fCutSceneHoldToSkipDuration': (0x29EAE44, [(0x10C5BB8, 8)]),
    'inp_fFingerRadiusMM': (0x29EAE40, [(0x13712B1, 8)]),
    'sim_fStepMin': (0x2918278, [(0x05726A4, 7)]),
    'sim_fStepMax': (0x291827C, [(0x05757F7, 8)]),
    'sim_fRealTimeFactor': (0x2918288, [(0x0359C90, 8)]),
    'efx_bShowEV': (0x2ABF2F0, [(0x04295A0, 7)]),
    'plr_bPrintPlayerKillStats': (0x32D97C4, [(0x0F4B279, 7)]),
    'prj_dgmDecapitatorGripMode': (0x29ED09C, [(0x11CC87B, 7)]),
    'tex_bForbidLoading': (0x2AE6B9C, [(0x05624FC, 6)]),
    'ren_bShowOccludees': (0x2AE5604, [(0x051245E, 7)]),
    'ren_iLogRenderQueue': (0x2AE5628, [(0x05116A4, 6)]),
    'dbg_bShowReferences': (0x2B09C58, [(0x0544BB6, 7)]),
    'md_bLoadTypesWithExtraMembers': (0x3240E2C, [(0x016036B, 6)]),
    'md_iReportUnusedObjects': (0x3247A78, [(0x0BB612F, 7)]),
    'res_bDebugResourceLoadingWaits': (0x32441CC, [(0x0B7F33C, 6)]),
    'fil_bPreferZips': (0x3240A50, [(0x0B6071A, 7)]),
    'men_bDemoRecording': (0x32EB9F8, [(0x1405F7E, 6)]),
    'men_bMenuReflection': (0x29F2A3C, [(0x0FC28A4, 7)]),
    'men_bShowWidgetRectangles': (0x32EB9C8, [(0x13E72D6, 7)]),
    'men_bShowGlowRectangles': (0x32EB9D0, [(0x1499EBA, 7)]),
    'men_bAttractMode': (0x32EB9E4, [(0x0FC2DC9, 7)]),
    'men_fAttractDelay': (0x29F26CC, [(0x0FC2E27, 7)]),
    'men_bTestLobby': (0x32ECB48, [(0x1439CB9, 7)]),
    'men_bTestLobbyClient': (0x32ECD2C, [(0x1441B63, 6)]),
    'men_bTestLobbyPlayers': (0x32ECD28, [(0x14423FB, 7)]),
    'prj_iShowAllLevels': (0x32EB9F0, [(0x13D08C8, 7)]),
    'prj_bTopShooter': (0x32DB308, [(0x0E02047, 6)]),
    'ts_iAimingMode': (0x29E86B0, [(0x10CBCDA, 6)]),
    'ts_b8DirectionAiming': (0x32DB310, [(0x0E0C743, 7)]),
    'ts_b8DirectionMoving': (0x32DB30C, [(0x0E0C5CB, 7)]),
    'men_fMenuHyperbolaAsymptoteA': (0x29F2A14, [(0x13DA0AE, 8)]),
    'men_fMenuHyperbolaAsymptoteB': (0x29F2A18, [(0x0FC32BD, 8)]),
    'men_fMenuWobbleOffsetAmplitudeY': (0x29F2A1C, [(0x13DA79E, 8)]),
    'men_fMenuWobbleOffsetAmplitudeX': (0x29F2A20, [(0x13DA7B3, 8)]),
    'men_fMenuReflectionPlane': (0x29F2A40, [(0x13D935A, 8)]),
    'men_fMenuReflectionScale': (0x29F2A4C, [(0x13D931F, 8)]),
    'men_fMenuNormPos': (0x29F2A48, [(0x13D6624, 8)]),
    'men_fMenuScrollFrontOffset': (0x29F2A50, [(0x0FC2864, 8)]),
    'men_fMenuWobbleAngleFrequencyX': (0x29F2A30, [(0x13DA7EC, 8)]),
    'cht_ctAddLives': (0x32D6DA8, [(0x0E964DC, 6)]),
    'men_fMenuHyperbolaNorthOpening': (0x29F2A10, [(0x13DA103, 7)]),
    'md_bPrecaching': (0x3240E24, [(0x0B7E913, 7)]),
    'fnt_fConsoleFontScale': (0x2903FA0, [(0x0ECAC05, 8)]),
    'spwn_bEnableAutoDespawn': (0x29E6640, [(0x0F098BA, 7)]),
    'cht_bUnlimitedTimeInPast': (0x32D6D6C, [(0x153CAC6, 7)]),
    'plr_fSpeedOverride': (0x29E4F8C, [(0x0E12756, 8)]),
    'ren_bDebugRenderer': (0x2B1AF30, [(0x06317CC, 6)]),
    'shb_iDumpBuffer': (0x2B47AD4, [(0x0512114, 6)]),
    'shb_iBufferPreview': (0x2B47AD8, [(0x05120DD, 6)]),
    'shb_pixPreviewSize': (0x296D6C0, [(0x0759F56, 9)]),
    'ren_bLogScreenshot': (0x2AE562C, [(0x05116BA, 6)]),
    'ren_bDumpFastLights': (0x2B287A0, [(0x072EE13, 7)]),
    'vis_iDumpScanBuffer': (0x2B49380, [(0x077E018, 6)]),
    'vis_iDumpMirrorSpans': (0x2B49384, [(0x077E046, 6)]),
    'men_fMenuScrollSpeedH': (0x29F29F8, [(0x0FC32F9, 8)]),
    'men_fMenuScrollSpeedV': (0x29F29FC, [(0x13D928D, 8)]),
    'men_fMenuScrollSpacingH': (0x29F2A00, [(0x0FC329D, 8)]),
    'men_fMenuScrollSpacingV': (0x29F2A04, [(0x14A352B, 8)]),
    'men_fMenuScrollFadeout': (0x29F2A0C, [(0x13D6443, 8)]),
    'men_fMenuWobbleOffsetFrequencyX': (0x29F2A24, [(0x13DA703, 8)]),
    'men_fMenuWobbleOffsetFrequencyY': (0x29F2A28, [(0x13DA742, 8)]),
    'men_fMenuWobbleOffsetFrequencyZ': (0x29F2A2C, [(0x13DA776, 8)]),
    'men_fMenuWobbleAngleFrequencyY': (0x29F2A34, [(0x13DA820, 8)]),
    'men_fMenuWobbleAngleFrequencyZ': (0x29F2A38, [(0x13DA851, 8)]),
    'men_fMenuGradient': (0x29F2A44, [(0x13DE738, 8)]),
    'pro_bIsMatch': (0x3247C70, [(0x13E3D4D, 7)]),
}
STR_ED27 = {'': 0x1BB8AB0, 'BOOL': 0x1BB9278, 'INDEX': 0x1BB97BC, 'FLOAT': 0x1BCEB7C, 'DecapitatorGripMode': 0x22FF8C8, 'min': 0x1BE77BC, 'max': 0x1BE77C4, '0': 0x1BE36F4, '2': 0x1BB93EC, 'void': 0x1BBBB60, 'Code name': 0x1BEB630, '0.5': 0x20AC7C4, '5.0': 0x1DC0858}
CV_GM27 = {
    'hud_bShowGeometryInfo': (0x1DB0408, [(0x0AEB353, 7)]),
    'scr_bUnsecureScripting': (0x1D66EB8, [(0x0C534E6, 7)]),
    'prj_bUnlockAutoShotgunScope': (0x1D238EC, [(0x0250D91, 6)]),
    'men_bMenuFrame': (0x1D3BB24, [(0x06D871F, 7)]),
    'fxd_bShowDebug': (0x1D97030, [(0x097154F, 7)]),
    'fil_bReportFileOpen': (0x1E08BC8, [(0x0D2E7EE, 7)]),
    'md_bReportReadStats': (0x1E89830, [(0x0D596BF, 7)]),
    'ren_bFreezeVisibility': (0x1DD79C0, [(0x0BF8190, 7)]),
    'vis_bDebugReclassifiedRenderables': (0x1D9C55C, [(0x0962956, 10)]),
    'sim_bForceSubStepping': (0x1D90E40, [(0x09628D3, 7)]),
    'sim_fSubStepSize': (0x1C6FE00, [(0x0962758, 8)]),
    'sim_fSyncRate': (0x1D90E44, [(0x0311E06, 8)]),
    'sim_fJogForward': (0x1D90E48, [(0x00758DD, 8)]),
    'prf_bRecordFPSData': (0x1D28EE0, [(0x01CE327, 7)]),
    'prf_fDataSavingFrequency': (0x1D28EE4, [(0x01F004C, 7)]),
    'hud_bShowCopyright': (0x1D23920, [(0x02427B4, 7)]),
    'prj_bDisableInGameMenu': (0x1D2392C, [(0x0497F18, 6)]),
    'prj_bDisableConsole': (0x1D23930, [(0x0067FE7, 7)]),
    'prj_bFreezeInfiniteViewBug': (0x1D23934, [(0x02A9B25, 7)]),
    'prj_bFixInfiniteViewBug': (0x1C43BF4, [(0x02A9B1C, 7)]),
    'inp_bDebugTouchHUD': (0x1D3B6B8, [(0x06BDAAD, 7)]),
    'prj_bDebugNotifications': (0x1D3FA90, [(0x081AE7F, 7)]),
    'crm_fReportCachingTime': (0x1D4C928, [(0x08BAACA, 8)]),
    'crm_iPreviewTileBoxes': (0x1D4C92C, [(0x08B2DAD, 6)]),
    'shb_bShowOccludees': (0x1D91FB0, [(0x0947FCF, 7)]),
    'shb_bFastSort': (0x1D91FB8, [(0x0B0F6BE, 7)]),
    'men_fNetricsaOverlayGain': (0x1C537E4, [(0x07AF1DB, 8)]),
    'men_fNetricsaOverlaySpeed': (0x1C537E8, [(0x07AF62E, 8)]),
    'inp_fCutSceneHoldToSkipDuration': (0x1C470C4, [(0x023AF59, 8)]),
    'inp_fFingerRadiusMM': (0x1C470C0, [(0x0670BC1, 8)]),
    'sim_fStepMin': (0x1C6FDF8, [(0x095F534, 7)]),
    'sim_fStepMax': (0x1C6FDFC, [(0x0962701, 8)]),
    'sim_fRealTimeFactor': (0x1C6FE08, [(0x01DCF42, 8)]),
    'efx_bShowEV': (0x1D4D920, [(0x08CC150, 7)]),
    'plr_bPrintPlayerKillStats': (0x1D2561C, [(0x0102E59, 7)]),
    'prj_dgmDecapitatorGripMode': (0x1C49FBC, [(0x040848B, 7)]),
    'tex_bForbidLoading': (0x1D6FD6C, [(0x0AFB54C, 6)]),
    'ren_bShowOccludees': (0x1D91FB4, [(0x09807BE, 7)]),
    'ren_iLogRenderQueue': (0x1D91FD8, [(0x097FAA4, 6)]),
    'dbg_bShowReferences': (0x1D91888, [(0x0971F16, 7)]),
    'md_bLoadTypesWithExtraMembers': (0x1E8983C, [(0x004F0C7, 6)]),
    'md_iReportUnusedObjects': (0x1E8DDA0, [(0x0DAC07F, 7)]),
    'res_bDebugResourceLoadingWaits': (0x1E8A10C, [(0x0D706DC, 6)]),
    'fil_bPreferZips': (0x1E08E30, [(0x0D40ADA, 7)]),
    'men_bDemoRecording': (0x1D3B958, [(0x070733E, 6)]),
    'men_bMenuReflection': (0x1C5130C, [(0x0075514, 7)]),
    'men_bShowWidgetRectangles': (0x1D3B928, [(0x06E8136, 7)]),
    'men_bShowGlowRectangles': (0x1D3B930, [(0x079BCDA, 7)]),
    'men_bAttractMode': (0x1D3B944, [(0x0075A39, 7)]),
    'men_fAttractDelay': (0x1C50F9C, [(0x0075A97, 7)]),
    'men_bTestLobby': (0x1D3CAB8, [(0x073B55B, 7)]),
    'men_bTestLobbyClient': (0x1D3CC9C, [(0x07435F3, 6)]),
    'men_bTestLobbyPlayers': (0x1D3CC98, [(0x0743E8B, 7)]),
    'prj_iShowAllLevels': (0x1D3B950, [(0x06D1388, 7)]),
    'prj_bTopShooter': (0x1D23898, [(0x0240E9B, 7)]),
    'ts_iAimingMode': (0x1C43B00, [(0x0240EEA, 6)]),
    'ts_b8DirectionAiming': (0x1D238A0, [(0x028F213, 7)]),
    'ts_b8DirectionMoving': (0x1D2389C, [(0x028F09B, 7)]),
    'men_fMenuHyperbolaAsymptoteA': (0x1C512E4, [(0x06DAD8E, 8)]),
    'men_fMenuHyperbolaAsymptoteB': (0x1C512E8, [(0x0075F2D, 8)]),
    'men_fMenuWobbleOffsetAmplitudeY': (0x1C512EC, [(0x06DB47E, 8)]),
    'men_fMenuWobbleOffsetAmplitudeX': (0x1C512F0, [(0x06DB493, 8)]),
    'men_fMenuReflectionPlane': (0x1C51310, [(0x06DA03A, 8)]),
    'men_fMenuReflectionScale': (0x1C5131C, [(0x06D9FFF, 8)]),
    'men_fMenuNormPos': (0x1C51318, [(0x06D72A4, 8)]),
    'men_fMenuScrollFrontOffset': (0x1C51320, [(0x00754D4, 8)]),
    'men_fMenuWobbleAngleFrequencyX': (0x1C51300, [(0x06DB4CC, 8)]),
    'cht_ctAddLives': (0x1D3E168, [(0x06E53CD, 6)]),
    'men_fMenuHyperbolaNorthOpening': (0x1C512E0, [(0x06DADE3, 7)]),
    'md_bPrecaching': (0x1E89834, [(0x0D6FCAF, 7)]),
    'fnt_fConsoleFontScale': (0x1C6D298, [(0x0254F45, 8)]),
    'spwn_bEnableAutoDespawn': (0x1C4C9A0, [(0x05266CA, 7)]),
    'cht_bUnlimitedTimeInPast': (0x1D3E12C, [(0x085D996, 7)]),
    'plr_fSpeedOverride': (0x1C476CC, [(0x0294EA6, 8)]),
    'ren_bDebugRenderer': (0x1D9EE80, [(0x0A81D6C, 6)]),
    'shb_iDumpBuffer': (0x1DD2B34, [(0x0980474, 6)]),
    'shb_iBufferPreview': (0x1DD2B38, [(0x098043D, 6)]),
    'shb_pixPreviewSize': (0x1CD54A0, [(0x0BBF596, 9)]),
    'ren_bLogScreenshot': (0x1D91FDC, [(0x097FABA, 6)]),
    'ren_bDumpFastLights': (0x1DB8E60, [(0x0BA7D93, 7)]),
    'vis_iDumpScanBuffer': (0x1DD3F80, [(0x0BE48D8, 6)]),
    'vis_iDumpMirrorSpans': (0x1DD3F84, [(0x0BE4906, 6)]),
    'men_fMenuScrollSpeedH': (0x1C512C8, [(0x0075F69, 8)]),
    'men_fMenuScrollSpeedV': (0x1C512CC, [(0x06D9F6D, 8)]),
    'men_fMenuScrollSpacingH': (0x1C512D0, [(0x0075F0D, 8)]),
    'men_fMenuScrollSpacingV': (0x1C512D4, [(0x07A53EB, 8)]),
    'men_fMenuScrollFadeout': (0x1C512DC, [(0x06D70C3, 8)]),
    'men_fMenuWobbleOffsetFrequencyX': (0x1C512F4, [(0x06DB3E3, 8)]),
    'men_fMenuWobbleOffsetFrequencyY': (0x1C512F8, [(0x06DB422, 8)]),
    'men_fMenuWobbleOffsetFrequencyZ': (0x1C512FC, [(0x06DB456, 8)]),
    'men_fMenuWobbleAngleFrequencyY': (0x1C51304, [(0x06DB500, 8)]),
    'men_fMenuWobbleAngleFrequencyZ': (0x1C51308, [(0x06DB531, 8)]),
    'men_fMenuGradient': (0x1C51314, [(0x06DF418, 8)]),
    'pro_bIsMatch': (0x1E8A164, [(0x06E4A5D, 7)]),
}
STR_GM27 = {'': 0x121A040, 'BOOL': 0x121A66C, 'INDEX': 0x1235F34, 'FLOAT': 0x1237AA4, 'DecapitatorGripMode': 0x14935B8, 'min': 0x123D3CC, 'max': 0x123D3D4, '0': 0x123D3D0, '2': 0x1235A24, 'void': 0x121A5DC, '0.5': 0x13D1390, '5.0': 0x1478404}

BUILDS = [
    ('7 June 2019', EDITOR, dict(
        # code the plugin redirects
        CORE_DECLARATIONS=0x0B6A72B, EDITOR_COMMANDS=0x0160B48, DGM_DECLARATIONS=0x11929C3,
        DEVFLAG=[0x16E6A19, 0x1743BFA, 0x1750D6F, 0x17CB68F, 0x17CB9DF, 0x17CC11B, 0x17CC564], REN_MENU=0x160882A,
        TEST_DECLARATIONS=0x0BA0817, FindSymbol=0x0B91680, SdbDebugBreak=0x05AF310,
        TEXT_SAVE=0x0BDD058,
        SEARCH_SECTION=0x1723F24, SEARCH_RESULTS=0x1724023, FILTER_MATCH=0x16B6BB1, LOCAL_CHILDREN=0x166FE42,
        FIND_NODE=0x16B7740, CHILD_NAME=0x1680F78, SEARCH_NAME=0x1724B81,
        # engine (and editor) functions and data
        SECURITY_COOKIE=0x2A32688, RegisterDeclarations=0x0B2E3E0, DeclParser=0x0B2CC10, ConsoleInfo=0x0B1FFD0,
        CvarSave=0x0B572E0, GetGlobalCmdHandler=0x1611F00, GetGlobalCmdHandlerBody=0x16740D0,
        RegisterCommand=0x1610600, RegisterShortcut=0x1610430,
        MemberNameGetter=0x0B730F0, CodeNameGetter=0x0B730E0, IdToString=0x0B2A9F0, MemberSearch=0x1724B52,
        DevFlagGetter=0x1656450, DevFlag=0x32A97A4,
        SearchSection=0x1724880, SearchResults=0x1724510, Search=0x1724AE0, ChildList=0x1680180, ChildEnum=0x1680EA0,
        FilterMatch=0x16BAF90, LocalChildren=0x16712A0, FindNode=0x16BBB40,
        DumpAtlas=0x0684D90, DumpAtlasCall=0x068634E, AtlasClearAll=0x0685750, AtlasArray=0x28DA978,
        AtlasMutex=0x2AC9508, MutexLock=0x0B96870, MutexUnlock=0x0B968F0, ThreadId=0x0B751E0,
        strings=STR_ED19, cvars=CV_ED19,
        SIG=[0x0BBC2D5, 0x0BDB7B7, 0x0BDBD27])),
    ('19 November 2026', EDITOR, dict(
        CORE_DECLARATIONS=0x0B6A8DB, EDITOR_COMMANDS=0x0160FE8, DGM_DECLARATIONS=0x11CC453,
        DEVFLAG=[0x1726A79, 0x1783FBA, 0x179133F, 0x180B85F, 0x180BBAF, 0x180C2EB, 0x180C734], REN_MENU=0x16483CA,
        TEST_DECLARATIONS=0x0BA0727, FindSymbol=0x0B91590, SdbDebugBreak=0x05AF530,
        TEXT_SAVE=0x0BDCEA8,
        SEARCH_SECTION=0x1764124, SEARCH_RESULTS=0x1764223, FILTER_MATCH=0x16F6CA1, LOCAL_CHILDREN=0x16AFDC2,
        FIND_NODE=0x16F7830, CHILD_NAME=0x16C0FF8, SEARCH_NAME=0x1764D81,
        SECURITY_COOKIE=0x2A93348, RegisterDeclarations=0x0B2E0F0, DeclParser=0x0B2C920, ConsoleInfo=0x0B1FCE0,
        CvarSave=0x0B57300, GetGlobalCmdHandler=0x1651AC0, GetGlobalCmdHandlerBody=0x16B4350,
        RegisterCommand=0x16501C0, RegisterShortcut=0x164FFF0,
        MemberNameGetter=0x0B732E0, CodeNameGetter=0x0B732D0, IdToString=0x0B2A700, MemberSearch=0x1764D52,
        DevFlagGetter=0x1695FF0, DevFlag=0x330AA74,
        SearchSection=0x1764A80, SearchResults=0x1764710, Search=0x1764CE0, ChildList=0x16C0200, ChildEnum=0x16C0F20,
        FilterMatch=0x16FAF80, LocalChildren=0x16B1320, FindNode=0x16FBB30,
        DumpAtlas=0x0684B10, DumpAtlasCall=0x06860CE, AtlasClearAll=0x06854D0, AtlasArray=0x2943908,
        AtlasMutex=0x2B2A9C8, MutexLock=0x0B96770, MutexUnlock=0x0B967F0, ThreadId=0x0B753D0,
        strings=STR_ED26, cvars=CV_ED26,
        SIG=[0x0BBC115, 0x0BDB5E7, 0x0BDBB57])),
    ('27 November 2026', EDITOR, dict(
        CORE_DECLARATIONS=0x0B6ACBB, EDITOR_COMMANDS=0x0161018, DGM_DECLARATIONS=0x11CCAD3,
        DEVFLAG=[0x1726929, 0x1783D4A, 0x179102F, 0x180BA1F, 0x180BD6F, 0x180C4AB, 0x180C8F4], REN_MENU=0x16485CA,
        TEST_DECLARATIONS=0x0BA0DE7, FindSymbol=0x0B91B90, SdbDebugBreak=0x05AFDB0, TEXT_SAVE=0x0BDD638,
        SEARCH_SECTION=0x1764064, SEARCH_RESULTS=0x1764163, FILTER_MATCH=0x16F6B71, LOCAL_CHILDREN=0x16AFEC2,
        FIND_NODE=0x16F7760, CHILD_NAME=0x16C0FC8, SEARCH_NAME=0x1764CC1, SECURITY_COOKIE=0x2A94348,
        RegisterDeclarations=0x0B2E8D0, DeclParser=0x0B2D100, ConsoleInfo=0x0B204C0, CvarSave=0x0B57870,
        GetGlobalCmdHandler=0x1651CA0, GetGlobalCmdHandlerBody=0x16B4340, RegisterCommand=0x16503A0,
        RegisterShortcut=0x16501D0, MemberNameGetter=0x0B73660, CodeNameGetter=0x0B73650, IdToString=0x0B2AEE0,
        MemberSearch=0x1764C92, DevFlagGetter=0x1696570, DevFlag=0x330BA74, SearchSection=0x17649C0,
        SearchResults=0x1764650, Search=0x1764C20, ChildList=0x16C01D0, ChildEnum=0x16C0EF0, FilterMatch=0x16FAEB0,
        LocalChildren=0x16B1320, FindNode=0x16FBA60, DumpAtlas=0x06851B0, DumpAtlasCall=0x068676E,
        AtlasClearAll=0x0685B70, AtlasArray=0x2944908, AtlasMutex=0x2B2B9C8, MutexLock=0x0B96D80,
        MutexUnlock=0x0B96E00, ThreadId=0x0B75750, strings=STR_ED27, cvars=CV_ED27,
        SIG=[0x0BBC8C5, 0x0BDBD97, 0x0BDC307])),
    ('7 June 2019', GAME, dict(
        CORE_DECLARATIONS=0x0DF315B, EDITOR_COMMANDS=None, DGM_DECLARATIONS=0x04088E3, DEVFLAG=None, TEXT_SAVE=None,
        REN_MENU=None, TEST_DECLARATIONS=0x0DED137, FindSymbol=0x0E0E190, SdbDebugBreak=0x0A1B520,
        SEARCH_SECTION=None, SEARCH_RESULTS=None, FILTER_MATCH=None, LOCAL_CHILDREN=None, FIND_NODE=None,
        CHILD_NAME=None, SEARCH_NAME=None,
        SECURITY_COOKIE=0x1D70458, RegisterDeclarations=0x0DC4D30, DeclParser=0x0DC3560, ConsoleInfo=0x0DAFA60,
        CvarSave=0x0DC0520, GetGlobalCmdHandler=None, GetGlobalCmdHandlerBody=None,
        RegisterCommand=None, RegisterShortcut=None,
        MemberNameGetter=None, CodeNameGetter=None, IdToString=None, MemberSearch=None,
        DevFlagGetter=None, DevFlag=None,
        SearchSection=None, SearchResults=None, Search=None, ChildList=None, ChildEnum=None,
        FilterMatch=None, LocalChildren=None, FindNode=None,
        DumpAtlas=0x0B984E0, DumpAtlasCall=0x0B99A8D, AtlasClearAll=0x0B98EA0, AtlasArray=0x1D14618,
        AtlasMutex=0x1E20808, MutexLock=0x0DF9D20, MutexUnlock=0x0DF9DA0, ThreadId=0x0DFA330,
        strings=STR_GM19, cvars=CV_GM19)),
    ('19 November 2026', GAME, dict(
        CORE_DECLARATIONS=0x0D5853B, EDITOR_COMMANDS=None, DGM_DECLARATIONS=0x04087E3, DEVFLAG=None, TEXT_SAVE=None,
        REN_MENU=None, TEST_DECLARATIONS=0x0D527D7, FindSymbol=0x0D73300, SdbDebugBreak=0x0982900,
        SEARCH_SECTION=None, SEARCH_RESULTS=None, FILTER_MATCH=None, LOCAL_CHILDREN=None, FIND_NODE=None,
        CHILD_NAME=None, SEARCH_NAME=None,
        SECURITY_COOKIE=0x1D0ADE8, RegisterDeclarations=0x0D2B640, DeclParser=0x0D29E70, ConsoleInfo=0x0D16300,
        CvarSave=0x0D26E40, GetGlobalCmdHandler=None, GetGlobalCmdHandlerBody=None,
        RegisterCommand=None, RegisterShortcut=None,
        MemberNameGetter=None, CodeNameGetter=None, IdToString=None, MemberSearch=None,
        DevFlagGetter=None, DevFlag=None,
        SearchSection=None, SearchResults=None, Search=None, ChildList=None, ChildEnum=None,
        FilterMatch=None, LocalChildren=None, FindNode=None,
        DumpAtlas=0x0B00890, DumpAtlasCall=0x0B01E3D, AtlasClearAll=0x0B01250, AtlasArray=0x1CB9688,
        AtlasMutex=0x1DBB4A8, MutexLock=0x0D5F100, MutexUnlock=0x0D5F180, ThreadId=0x0D5F710,
        strings=STR_GM26, cvars=CV_GM26)),
    ('27 November 2026', GAME, dict(
        CORE_DECLARATIONS=0x0D5895B, EDITOR_COMMANDS=None, DGM_DECLARATIONS=0x04086E3, DEVFLAG=None, TEXT_SAVE=None,
        REN_MENU=None, TEST_DECLARATIONS=0x0D52C57, FindSymbol=0x0D737F0, SdbDebugBreak=0x0982BA0,
        SEARCH_SECTION=None, SEARCH_RESULTS=None, FILTER_MATCH=None, LOCAL_CHILDREN=None, FIND_NODE=None,
        CHILD_NAME=None, SEARCH_NAME=None, SECURITY_COOKIE=0x1D0BDE8, RegisterDeclarations=0x0D2BA90,
        DeclParser=0x0D2A2C0, ConsoleInfo=0x0D16830, CvarSave=0x0D27290, GetGlobalCmdHandler=None,
        GetGlobalCmdHandlerBody=None, RegisterCommand=None, RegisterShortcut=None, MemberNameGetter=None,
        CodeNameGetter=None, IdToString=None, MemberSearch=None, DevFlagGetter=None, DevFlag=None,
        SearchSection=None, SearchResults=None, Search=None, ChildList=None, ChildEnum=None, FilterMatch=None,
        LocalChildren=None, FindNode=None, DumpAtlas=0x0B00C70, DumpAtlasCall=0x0B0221D, AtlasClearAll=0x0B01630,
        AtlasArray=0x1CBA688, AtlasMutex=0x1DBC4A8, MutexLock=0x0D5F520, MutexUnlock=0x0D5F5A0, ThreadId=0x0D5FB30,
        strings=STR_GM27, cvars=CV_GM27)),
]
NUM_DEVFLAG = 7
SITES = (['CORE_DECLARATIONS', 'EDITOR_COMMANDS'] + ['DEVFLAG_%d' % (i + 1) for i in range(NUM_DEVFLAG)] +
         ['REN_MENU', 'DGM_DECLARATIONS', 'TEST_DECLARATIONS'] +
         ['SEARCH_SECTION', 'SEARCH_RESULTS', 'FILTER_MATCH', 'LOCAL_CHILDREN', 'FIND_NODE'])
# the calls that start a walk of a whole object tree through the child lists (the plugin counts them)
WALK_SITES = ('SEARCH_SECTION', 'SEARCH_RESULTS', 'FILTER_MATCH', 'LOCAL_CHILDREN', 'FIND_NODE')
SITE_TARGET = dict(CORE_DECLARATIONS='RegisterDeclarations', EDITOR_COMMANDS='GetGlobalCmdHandler',
                   DGM_DECLARATIONS='RegisterDeclarations', TEST_DECLARATIONS='RegisterDeclarations', REN_MENU='DevFlagGetter',
                   SEARCH_SECTION='SearchSection', SEARCH_RESULTS='SearchResults', FILTER_MATCH='FilterMatch',
                   LOCAL_CHILDREN='LocalChildren', FIND_NODE='FindNode',
                   **{'DEVFLAG_%d' % (i + 1): 'DevFlagGetter' for i in range(NUM_DEVFLAG)})
SITE_WHAT = dict(CORE_DECLARATIONS='call RegisterDeclarations in the Core module initializer',
                 DGM_DECLARATIONS='call RegisterDeclarations of the game declarations that declare the type DecapitatorGripMode',
                 TEST_DECLARATIONS='call RegisterDeclarations of the testing functions (tstStartTesting...)',
                 REN_MENU='call of the developer-flag getter that chooses the Rendering menu\'s labels: cvar names or labels',
                 EDITOR_COMMANDS='call GetGlobalCommandHandler before the editor registers its tool commands',
                 SEARCH_SECTION='call of the search of one section by the search box of the preferences dialog',
                 SEARCH_RESULTS='call that builds the tree under each result of the search box of the preferences dialog',
                 FILTER_MATCH='call of the property tree filter: does anything under this row match?',
                 LOCAL_CHILDREN='call that lists the resources a file holds (file browser)',
                 FIND_NODE='call that looks for the row of a value in a property tree (Message.PleaseShowNode)',
                 **{'DEVFLAG_%d' % (i + 1): 'call of the developer-flag getter that selects code names of enum/flags values (%d of 7)' % (i + 1)
                    for i in range(NUM_DEVFLAG)})
# 'test edi,edi ; je +28h ; lea rdx,[rsp+30h]' in the world saving: the je skips the world-specific saver (".wld")
TEXT_SAVE_ORIG = bytes.fromhex('85ff7428488d542430')
# RVAs in struct ExeBuild, in this order (0 = not in that program)
FIELDS = ('SECURITY_COOKIE', 'RegisterDeclarations', 'GetGlobalCmdHandler', 'RegisterCommand', 'RegisterShortcut',
          'DevFlag', 'IdToString', 'ChildEnum', 'DumpAtlas', 'AtlasArray', 'AtlasMutex', 'MutexLock',
          'MutexUnlock', 'ThreadId', 'TEXT_SAVE', 'TextSaveSkip', 'MemberNameGetter', 'SearchSection',
          'SearchResults', 'FilterMatch', 'LocalChildren', 'FindNode', 'FindSymbol', 'TstTable', 'SdbDebugBreak')
# the testing functions the program declares without the console flag, in the order of its table
TST_NAMES = ('tstStartTesting', 'tstStopTesting', 'tstReportSuccess', 'tstReportFailure')
# the display-name getter "mov rcx,[rcx+18h] ; jmp IdToString" (9 bytes): the plugin makes it jump to its own getter
NAME_GETTER_LEN = 9
CVAR_NAMES = [c[0] for c in CVARS]


class Exe:
    def __init__(self, path):
        d = self.d = open(path, 'rb').read()
        e = struct.unpack_from('<I', d, 0x3c)[0]
        nsec = struct.unpack_from('<H', d, e + 6)[0]
        self.ts = struct.unpack_from('<I', d, e + 8)[0]
        opt = e + 24
        osz = struct.unpack_from('<H', d, e + 20)[0]
        self.image_base = struct.unpack_from('<Q', d, opt + 24)[0]
        self.size_of_image = struct.unpack_from('<I', d, opt + 56)[0]
        self.checksum = struct.unpack_from('<I', d, opt + 64)[0]
        self.load_config = struct.unpack_from('<I', d, opt + 112 + 8 * 10)[0]
        self.secs = []
        for i in range(nsec):
            o = opt + osz + 40 * i
            vsz, va, rsz, raw = struct.unpack_from('<IIII', d, o + 8)
            name = d[o:o + 8].rstrip(b'\0').decode()
            self.secs.append((va, vsz, raw, rsz, name))

    def read(self, rva, n):
        for va, vsz, raw, rsz, name in self.secs:
            if va <= rva and rva + n <= va + rsz:
                return self.d[raw + rva - va: raw + rva - va + n]
        raise ValueError('rva %#x not in file data' % rva)

    def section(self, rva):
        for va, vsz, raw, rsz, name in self.secs:
            if va <= rva < va + max(vsz, rsz):
                return name
        return None

    def section_data(self, name):
        for va, vsz, raw, rsz, n in self.secs:
            if n == name:
                return va, self.d[raw:raw + rsz]
        raise KeyError(name)


def fnv1a64(b):
    h = 0xcbf29ce484222325
    for c in b:
        h ^= c
        h = (h * 0x100000001b3) & 0xffffffffffffffff
    return h


def match(x, rva, pattern, A, what):
    """Checks the code at rva against pattern: hex bytes, '?' (any byte), '{Name}' or '{Name+off}' (a rel32/disp32 whose
    target is A[Name]+off, the instruction ending after it) or '{Name:k}' (k more bytes of the instruction follow).
    Returns the length matched."""
    pos = 0
    toks = re.findall(r'\{[^}]*\}|\?|[0-9a-fA-F]{2}|\S', pattern)
    for tok in toks:
        if tok == '?':
            pos += 1
            continue
        m = re.fullmatch(r'\{(\w+)([+-]0x[0-9a-fA-F]+|[+-]\d+)?(?::(\d+))?\}', tok)
        if m:
            name, off, k = m.group(1), int(m.group(2), 0) if m.group(2) else 0, int(m.group(3) or 0)
            d = struct.unpack('<i', x.read(rva + pos, 4))[0]
            t = rva + pos + 4 + k + d
            assert t == A[name] + off, '%s: at %#x the target is %#x, not %s%+#x (%#x)' % (what, rva + pos, t, name, off, A[name] + off)
            pos += 4
            continue
        b = bytes.fromhex(tok)
        got = x.read(rva + pos, len(b))
        assert got == b, '%s: at %#x %s, expected %s' % (what, rva + pos, got.hex(), b.hex())
        pos += len(b)
    return pos


def analyse(x, A):
    B = x.image_base
    rel = lambda rva: rva + 5 + struct.unpack('<i', x.read(rva + 1, 4))[0]
    editor = A['GetGlobalCmdHandler'] is not None
    # the security cookie of the load configuration, still at the compiler's default value in the file
    assert struct.unpack('<Q', x.read(x.load_config + 0x58, 8))[0] == B + A['SECURITY_COOKIE'], 'security cookie'
    assert struct.unpack('<Q', x.read(A['SECURITY_COOKIE'], 8))[0] == 0x00002B992DDFA232, 'cookie default'
    for i in range(NUM_DEVFLAG):
        A['DEVFLAG_%d' % (i + 1)] = A['DEVFLAG'][i] if A['DEVFLAG'] else None
    # the strings the declarations point at
    S = A['strings']
    for key, s in STRINGS:
        if key in EDITOR_ONLY_STRINGS and not editor:
            assert s not in S
            continue
        assert x.read(S[s], len(s) + 1) == s.encode() + b'\0', 'string %r' % s
        assert x.section(S[s]) == '.rdata', 'string %r not in .rdata' % s
        A['STR_' + key] = S[s]
    # the game declarations whose table starts with the type DecapitatorGripMode (an enum: 1, 1, 0, name, 0, size 4):
    # prj_dgmDecapitatorGripMode is declared right after them, when its type exists
    g = A['DGM_DECLARATIONS']
    match(x, g - 0xB, '4883ec28 488d0d{DgmTable} e8{RegisterDeclarations} 4883c428 c3',
          dict(A, DgmTable=g + struct.unpack('<i', x.read(g - 4, 4))[0]), 'DecapitatorGripMode declarations')
    A['DgmTable'] = g + struct.unpack('<i', x.read(g - 4, 4))[0]
    rec = struct.unpack('<6Q', x.read(A['DgmTable'], 48))
    assert rec == (1, 1, 0, B + A['STR_DGM'], 0, 4), 'the table does not start with the type DecapitatorGripMode: %r' % (rec,)
    assert 'prj_dgmDecapitatorGripMode' in A['cvars']
    # the redirected calls (None: the program has no such call)
    patches = []
    for name in SITES:
        rva = A[name]
        if rva is None:
            patches.append(None)
            continue
        b = x.read(rva, 5)
        assert b[0] == 0xE8, 'site %#x is not a call' % rva
        assert rel(rva) == A[SITE_TARGET[name]], 'site %#x does not call %#x' % (rva, A[SITE_TARGET[name]])
        patches.append((rva, name, A[SITE_TARGET[name]], SITE_WHAT[name], b))
    regions = []
    def R(key, off, n, what):
        if A[key] is not None:
            regions.append((A[key] + off, n, what))
    R('RegisterDeclarations', 0, 0x12C, 'RegisterDeclarations(table): parses kind-1/2 records and registers them')
    R('DgmTable', 0, 48, 'the game declarations: the type DecapitatorGripMode (enum, 4 bytes)')
    R('DeclParser', 0, 0x123, 'variable declaration record parser (record layout the plugin produces)')
    R('CvarSave', 0, 0x15B, 'cvar saving: only cvars with the saved flag (0x4) are written to the INI')
    # The testing functions (tstStartTesting...): the program declares them in a table of their own, registered by
    # "sub rsp,28h ; lea rcx,[table] ; call RegisterDeclarations ; add rsp,28h ; ret", with the flags 0: not
    # console functions. Their function types first (kind 1: 1, 9, index, name, 0 x4, 1, "", 1, "void", count of
    # parameters, {1, type, name, 0} each, type slot), then their symbols (kind 2: 2, name, "", function, 2, type index,
    # flags, 0 attributes), then -1 (tstStartTesting and tstStopTesting are thunks "jmp body"). The plugin finds each symbol by the name in
    # its record (FindSymbol) once the program has registered the table, and gives it the console flags 0x10002.
    t = A['TEST_DECLARATIONS']
    A['TstTable'] = t + struct.unpack('<i', x.read(t - 4, 4))[0]
    match(x, t - 0xB, '4883ec28 488d0d{TstTable} e8{RegisterDeclarations} 4883c428 c3', A, 'testing declarations')
    assert x.section(A['TstTable']) == '.rdata'
    q = lambda i: struct.unpack('<Q', x.read(A['TstTable'] + 8 * i, 8))[0]
    def cs(va):
        b = x.read(va - B, 64)
        return b[:b.index(b'\0')].decode()
    i = 0
    for k, name in enumerate(TST_NAMES):
        npar = 2 if name == 'tstReportFailure' else 0
        assert (q(i), q(i + 1), q(i + 2)) == (1, 9, k) and cs(q(i + 3)) == name, 'testing type record %d' % k
        assert [q(i + j) for j in range(4, 9)] == [0, 0, 0, 0, 1] and q(i + 9) == B + A['STR_EMPTY'], name
        assert q(i + 10) == 1 and cs(q(i + 11)) == 'void' and q(i + 12) == npar, name
        for j in range(npar):
            assert q(i + 13 + 4 * j) == 1 and cs(q(i + 14 + 4 * j)) == 'CString' and q(i + 16 + 4 * j) == 0, name
        assert x.section(q(i + 13 + 4 * npar) - B) == '.data', name
        i += 14 + 4 * npar
    A['TstNames'], A['TstBodies'] = [], []
    for k, name in enumerate(TST_NAMES):
        assert q(i) == 2 and cs(q(i + 1)) == name and q(i + 2) == B + A['STR_EMPTY'], 'testing symbol %d' % k
        assert (q(i + 4), q(i + 5), q(i + 6), q(i + 7)) == (2, k, 0, 0), '%s: not a function of flags 0' % name
        fn = q(i + 3) - B
        assert x.section(fn) == '.text', name
        A['TstNames'].append(i + 1)
        A['TstBodies'].append((fn, rel(fn) if x.read(fn, 1) == b'\xe9' else None))
        i += 8
    assert q(i) == 0xFFFFFFFFFFFFFFFF, 'testing table end'
    regions.append((A['TstTable'], 8 * (i + 1), 'the testing functions\' declarations: types, symbols with the flags 0'))
    for k, (fn, body) in enumerate(A['TstBodies']):
        if body is not None:
            regions.append((fn, 5, '%s: jmp to its body at 0x%X' % (TST_NAMES[k], B + body)))
        regions.append((body if body is not None else fn, 0x10, '%s: the start of its body' % TST_NAMES[k]))
    # FindSymbol(name): the symbol of that name, or NULL (the name's id, then the symbol table's hash lookup)
    match(x, A['FindSymbol'], '4053 4883ec20 488bd9 4885c9 7441 e8 ? ? ? ? 85c0 7438 488bd3 488d4c2438 e8 ? ? ? ? 488bd8 '
          'e8 ? ? ? ? 488bc8 4c8d442430 488bd3 e8 ? ? ? ? 33c9 85c0 480f454c2430 488bc1 4883c420 5b c3', A, 'FindSymbol')
    R('FindSymbol', 0, 0x57, 'FindSymbol(name): the symbol of that name, or NULL')
    # The script debugger's break, which the program calls from its debug hooks but does not declare (the plugin
    # declares it as the script function sdbDebugBreak()): on the script debugging thread it waits for the debugger,
    # then logs "Script debug continuing with action: %1" and returns the action (1 continue, 2 step over, 3 step
    # out, 4 step into); on any other thread it logs that it failed and returns 0. No parameters.
    va, rdata = x.section_data('.rdata')
    for key, text in (('SdbFailed', b'sdbDebugBreak failed: not called from script debugging thread!\n\0'),
                      ('SdbContinuing', b'Script debug continuing with action: %1\n\0')):
        k = rdata.find(text)
        assert k >= 0 and rdata.find(text, k + 1) < 0, key
        A[key] = va + k
    n = match(x, A['SdbDebugBreak'], '4883ec28 48833d ? ? ? ? 00 0f84 ? ? ? ? e8{ThreadId} 488b0d ? ? ? ? 394170 75 ? '
              '48895c2420 e8 ? ? ? ? 8b1d ? ? ? ? 8bcb c705 ? ? ? ? 00000000 83e901 74 ? 83e901 74 ? 83e901 74 ? 83f901 '
              '74 ? 4c8d05 ? ? ? ? eb ? 4c8d05 ? ? ? ? eb ? 4c8d05 ? ? ? ? eb ? 4c8d05 ? ? ? ? eb ? 4c8d05 ? ? ? ? '
              'ba0900cdab 488d0d{SdbContinuing} e8 ? ? ? ? 8bc3 488b5c2420 4883c428 c3 '
              '488d0d{SdbFailed} e8 ? ? ? ? 33c0 4883c428 c3', A, 'the script debugger\'s break')
    R('SdbDebugBreak', 0, n, 'the script debugger\'s break: waits on the script debugging thread, returns the action')
    if editor:
        # GetGlobalCommandHandler: jmp to  mov rax,[CommandHandler.Global] ; ret
        assert x.read(A['GetGlobalCmdHandler'], 1) == b'\xe9' and rel(A['GetGlobalCmdHandler']) == A['GetGlobalCmdHandlerBody']
        gb = x.read(A['GetGlobalCmdHandlerBody'], 8)
        assert gb[:3] == b'\x48\x8b\x05' and gb[7] == 0xc3
        R('GetGlobalCmdHandler', 0, 0x005, 'GetGlobalCommandHandler: jmp')
        R('GetGlobalCmdHandlerBody', 0, 0x008, 'GetGlobalCommandHandler: mov rax,[CommandHandler.Global] ; ret')
        R('RegisterCommand', 0, 0x0B9, 'RegisterCommand(handler, id, tooltip, execute, update, extra)')
        R('RegisterShortcut', 0, 0x13C, 'RegisterShortcut(handler, command id, shortcut id, key, event, extra)')
        # metadata members: name getters (display name id at +18h, code name id at +20h), ids are the name strings,
        # NULL or the program's empty string meaning none
        match(x, A['MemberNameGetter'], '488b4918 e9{IdToString}', A, 'display name getter')
        match(x, A['CodeNameGetter'], '488b4920 e9{IdToString}', A, 'code name getter')
        match(x, A['IdToString'], '488d05{STR_EMPTY} 483bc8 7408 4885c9 7403 488bc1 c3', A, 'IdToString')
        R('CodeNameGetter', 0, 9, 'member code name getter: mov rcx,[rcx+20h] ; jmp IdToString')
        R('IdToString', 0, 0x15, 'IdToString: NULL and the empty string are no name')
        # the property search of the editor: class types (kind 5) have <count at +80h> members of 68h bytes at +88h
        match(x, A['MemberSearch'], '83780805 0f85 ? ? ? ? 33db 399e80000000 0f8e ? ? ? ? 660f1f440000 4863c3 486bf868 '
              '4803be88000000 488bcf e8{MemberNameGetter}', A, 'property search')
        R('MemberSearch', 0, 0x34, 'property search: members of a class type (kind 5), the name call it matches')
        # Walks of whole object trees through the child lists, with no depth limit and no check for objects already
        # visited: the search box of the preferences dialog (its Message.TextChanged handler calls the search of each
        # section - the section's name, then the property search of its object - then builds the tree under each
        # result), the property tree filter (for each row, a walk of everything under it until something matches), the
        # file browser's list of the resources a file holds, and the search for the row of a value (PleaseShowNode). A
        # class member is a child when all members are asked for, by the developer flag, or when its display name is not
        # empty: the plugin redirects that name call and the one the property search matches, and the calls that start
        # each walk, so that during a walk the members the program hides stay hidden.
        assert A['SEARCH_NAME'] == A['MemberSearch'] + 0x2F and A['MemberSearch'] == A['Search'] + 0x72
        match(x, A['SEARCH_SECTION'] - 0x14, '498b4618 488b9424e8000000 488b4820 488b0c19 e8{SearchSection} 498b4618 '
              '488d5b08 ffc7 3b7828 7cd8', A, 'search box: the loop over the sections')
        match(x, A['SEARCH_RESULTS'] - 0x23, '488b15 ? ? ? ? 4533c9 4863c3 4c8bc6 488b143a 488d0c40 488b05 ? ? ? ? 488d0cc8 '
              'e8{SearchResults} ffc3 488d7f08 3b1d ? ? ? ? 7cca', A, 'search box: the loop over the results')
        match(x, A['SearchSection'] + 0x208, '4c8d442420 488bd5 488bce e8{Search}', A, 'search of a section: the property search')
        match(x, A['Search'] + 0x3A3, '488b4d77 488d55b7 33db c745c710000000 4533c0 48895db7 48895dbf c745cf01000000 '
              'e8{ChildList} 8bfb 395dbf 7e2f 0f1f4000 66660f1f840000000000 4c8b45b7 488bce 488b556f 4e8b0403 e8{Search}',
              A, 'property search: into each child')
        match(x, A['SearchResults'] + 0x84, '33db c745f710000000 4533c0 48895de7 488d55e7 48895def 488bce c745ff01000000 '
              'e8{ChildList}', A, 'result tree: the children of a node')
        match(x, A['SearchResults'] + 0x220, '488b4de7 4c8bce 4c8b4577 488b556f 488b0c0b e8{SearchResults}', A,
              'result tree: into each child')
        match(x, A['ChildList'] + 0x3D, '488d542420 4c8bc6 488bcf 480f45c3 4533c9 4889442420 e8{ChildEnum}', A,
              'child list: the child enumeration, not all members')
        match(x, A['ChildEnum'], '48895c2418 44894c2420 4889542410 48894c2408 55 56 57 488d6c24b9 4881eca0000000 488bfa '
              '498bf0 488b12 8b4208 488b5a10 83f805 0f85', A, 'child enumeration: class types')
        match(x, A['CHILD_NAME'] - 0x12, '837d7f00 7518 e8{DevFlagGetter} 85c0 750f 488bcb e8{MemberNameGetter} 803800 8bc7 '
              '7405 b801000000', A, 'child enumeration: which members are children')
        match(x, A['FILTER_MATCH'] - 0x0F, '488b97a0010000 44383a 7414 488bce e8{FilterMatch} 85c0 0f84', A,
              'property tree: a row only when the filter is empty or something under it matches')
        match(x, A['FilterMatch'] + 0x25A, '4533c0 488d55c7 488bcf e8{ChildList}', A,
              'property tree filter: the children of each node go to the end of the list it works through')
        match(x, A['LOCAL_CHILDREN'] - 0x22, '4c8b4c2478 488d442440 4889442428 4c8d45f0 488b45c0 498bd4 488bcf 4889442420 '
              'e8{LocalChildren}', A, 'file browser: the resources a file holds')
        match(x, A['LocalChildren'] + 0x52, '33f6 c7450710000000 4533c0 488975f7 488d55f7 488975ff 488bcb c7450f01000000 '
              'e8{ChildList}', A, 'resources a file holds: the children of a node')
        match(x, A['LocalChildren'] + 0x2A3, '8b4dd7 85c9 742c 488b457f 4885f6 4c8b4d6f 4c8bc3 480f44755f 488bcf 4889442428 '
              '488bd6 488b4577 4889442420 e8{LocalChildren}', A, 'resources a file holds: into each child')
        match(x, A['FIND_NODE'] - 0x0B, '488bd3 4889742440 488bc8 e8{FindNode} 488bf0 4885c0 0f84', A,
              'PleaseShowNode: the row of a value')
        match(x, A['FindNode'] + 0x91, '33c0 4889b42480000000 4533c0 488945e0 488d55e0 488945e8 488bcb 8945f8 c745f010000000 '
              'e8{ChildList}', A, 'row of a value: the children of a node')
        match(x, A['FindNode'] + 0xD0, '488b45e0 488bd7 488b0cd8 e8{FindNode}', A, 'row of a value: into each child')
        regions.append((A['SEARCH_SECTION'] - 0x14, 0x15, 'search box: the loop over the sections, up to the redirected call'))
        regions.append((A['SEARCH_RESULTS'] - 0x23, 0x24, 'search box: the loop over the results, up to the redirected call'))
        R('SearchSection', 0x208, 0x10, 'search of a section: the call of the property search')
        R('Search', 0x3A3, 0x51, 'property search: the child list of the node, the search of each child')
        R('SearchResults', 0x84, 0x27, 'result tree: the child list of each node')
        R('SearchResults', 0x220, 0x18, 'result tree: the call for each child')
        R('ChildList', 0x3D, 0x1C, 'child list: the child enumeration with includeAll 0')
        regions.append((A['ChildEnum'], A['CHILD_NAME'] + 5 - A['ChildEnum'],
                        'child enumeration: class members are children when all are asked for, by the developer flag, '
                        'or when the display name is not empty (the display-name getter\'s call)'))
        regions.append((A['FILTER_MATCH'] - 0x0F, 0x10, 'property tree: the filter check of a row, up to the redirected call'))
        R('FilterMatch', 0x25A, 0x0F, 'property tree filter: the children of each node appended to its work list')
        regions.append((A['LOCAL_CHILDREN'] - 0x22, 0x23, 'file browser: the resources a file holds, up to the redirected call'))
        R('LocalChildren', 0x52, 0x27, 'resources a file holds: the child list of a node')
        R('LocalChildren', 0x2A3, 0x33, 'resources a file holds: the call for each child')
        regions.append((A['FIND_NODE'] - 0x0B, 0x0C, 'PleaseShowNode: the row of a value, up to the redirected call'))
        R('FindNode', 0x91, 0x2B, 'row of a value: the child list of a node')
        R('FindNode', 0xD0, 0x10, 'row of a value: the call for each child')
        # the developer flag that makes enum and flags lists show code names
        match(x, A['DevFlagGetter'], '8b05{DevFlag} c3', A, 'developer flag getter')
        R('DevFlagGetter', 0, 7, 'developer flag getter: mov eax,[flag] ; ret')
        # The Rendering menu of the views lists the cvars that have the attribute "renoption"; each label is the
        # cvar's name when the developer flag is set, else its label (cvars without a label only then)
        rm = A['REN_MENU']
        n = match(x, rm, 'e8{DevFlagGetter} 488b0d ? ? ? ? 488d7e08 48390f 7509 85c0 7509 e9 ? ? ? ? 85c0 7403 488bfe '
                  '488b3f', A, 'Rendering menu: the label of a cvar')
        regions.append((rm + 5, n - 5, 'Rendering menu: label = developer flag ? the cvar\'s name : its label'))
        ren = None
        for off in range(0x20, 0x100):
            b = x.read(rm - off, 7)
            if b[:3] == b'\x48\x8d\x15' and x.read(rm - off + 7 + struct.unpack('<i', b[3:])[0], 10) == b'renoption\0':
                ren = rm - off
                break
        assert ren, 'Rendering menu: the attribute "renoption"'
        regions.append((ren, 7, 'Rendering menu: the cvars with the attribute "renoption"'))
    # the dynamic texture atlases: {CDynamicTextureAtlas **data, count at +8} under {owner, count, CRITICAL_SECTION *}
    match(x, A['AtlasClearAll'] + 2, '4883ec40 488d0d{AtlasMutex} 48897c2460 e8{MutexLock} 85c0 7511 e8{ThreadId} '
          'ff05{AtlasMutex-4} 8905{AtlasMutex-8} 8b05{AtlasArray+8}', A, 'atlas clear-all')
    match(x, A['AtlasClearAll'] + 0x60, '488b0d{AtlasArray} 488d542420 488b0c0b', A, 'atlas clear-all loop')
    R('AtlasClearAll', 0, 0x70, 'atlas clear-all: the atlas lock and the list of atlases')
    match(x, A['DumpAtlasCall'], 'ba03000000 488bce e8{DumpAtlas}', A, 'the engine dumping an atlas')
    R('DumpAtlasCall', 0, 13, 'the engine dumping an atlas: DumpAtlas(atlas, 3)')
    match(x, A['DumpAtlas'], '4885c9 0f84', A, 'DumpAtlas(NULL) returns')
    R('DumpAtlas', 0, 0x40, 'DumpAtlas(atlas, flags)')
    match(x, A['MutexLock'], '4883ec28 488b09 ff15 ? ? ? ? 33c0 4883c428 c3', A, 'MutexLock')
    match(x, A['MutexUnlock'], '4883ec28 488b09 ff15 ? ? ? ? 33c0 4883c428 c3', A, 'MutexUnlock')
    match(x, A['ThreadId'], '833d ? ? ? ? ff 7504 83c8ff c3 48ff25', A, 'ThreadId')
    R('MutexLock', 0, 0x14, 'mutex lock: EnterCriticalSection(*p)')
    R('MutexUnlock', 0, 0x14, 'mutex unlock: LeaveCriticalSection(*p)')
    R('ThreadId', 0, 0x13, 'current thread id')
    # the world saving (editor): with res_bSaveInTextFormat on, the plugin's code takes the je (the general saver)
    if A['TEXT_SAVE'] is not None:
        assert 'res_bSaveInTextFormat' in A['cvars']
        s = A['TEXT_SAVE']
        assert x.read(s, 9) == TEXT_SAVE_ORIG, 'text save site'
        A['TextSaveSkip'] = s + 4 + 0x28
        assert x.read(A['TextSaveSkip'], 5) == bytes.fromhex('488d542430'), 'text save: the je target uses no flags'
        match(x, s - 0x18, '488d15 ? ? ? ? e8 ? ? ? ? 488d4c2478 8bf8 e8', A, 'text save: edi = file name has ".wld"')
        assert x.read(s - 0x11 + struct.unpack('<i', x.read(s - 0x15, 4))[0], 5) == b'.wld\0', 'text save: ".wld"'
        regions.append((s - 0x18, 0x18, 'world saving: edi = the file name has the extension ".wld"'))
        regions.append((s + 9, 0x2B, 'world saving: the world saver and the general saver after the je'))
    else:
        A['TextSaveSkip'] = None
    # every variable: in .data/.rdata, read by the expected instruction (RIP-relative, it addresses that variable),
    # not declared by the program itself
    seen = {}
    secs = [x.section_data('.rdata'), x.section_data('.data')]
    for name, (cv, rds) in A['cvars'].items():
        assert name in CVAR_NAMES, name
        assert x.section(cv) in ('.data', '.rdata'), (name, x.section(cv))
        assert cv not in seen, (name, seen.get(cv))
        seen[cv] = name
        for rva, n in rds:
            ins = x.read(rva, n)
            ok = False
            for k in (n - 4, n - 5, n - 8):
                if k >= 2 and rva + n + struct.unpack('<i', ins[k:k + 4])[0] == cv and (ins[k - 1] & 0xC7) == 0x05:
                    ok = True
            assert ok, 'reader %#x of %s' % (rva, name)
            regions.append((rva, n, 'reader of %s (0x%X)' % (name, B + cv)))
        # not declared by the program, under this name or at this address
        assert not declared_name(x, name, secs), '%s is declared by the program itself' % name
        assert not declared_addr(x, B + cv, secs), '%s: the program declares a variable at 0x%X' % (name, B + cv)
    # ren_bFreezeVisibility: "if (v == 1) { v = 2; console 'Visibility is now frozen!' }" right at its reader
    fz = A['cvars']['ren_bFreezeVisibility'][1][0][0]
    code = x.read(fz, 0x1A)
    assert code[:2] == b'\x83\x3d' and code[6] == 1 and code[7:9] == b'\x75\x16' and code[9:12] == b'\x48\x8d\x0d'
    msg = fz + 16 + struct.unpack('<i', code[12:16])[0]
    assert x.read(msg, 27) == b'Visibility is now frozen!\n\0'
    assert code[16:18] == b'\xc7\x05' and fz + 26 + struct.unpack('<i', code[18:22])[0] == A['cvars']['ren_bFreezeVisibility'][0]
    assert struct.unpack('<I', x.read(fz + 22, 4))[0] == 2 and x.read(fz + 26, 1) == b'\xe9' and rel(fz + 26) == A['ConsoleInfo']
    regions.append((fz + 7, 0x13, 'ren_bFreezeVisibility: v = 2 and the console message, after the reader'))
    # asi_ns_bSignatures (editor): the three places where the program writes the signature of a file it saves.
    # 1: the "SIGSTRM1" at the start, when the signed stream is opened for writing; 2: the jne to the "2GIS" header
    # (key name and signature), taken when the stream has its signer; 3: the block signature. 1 and 3 call the same
    # stream write. With the variable at 0 they become 90 90 90 90 90, 90 90 and 90 90 90 90 90.
    A['Sig'] = None
    if A.get('SIG'):
        s1, s2, s3 = A['SIG']
        wr = rel(s1)
        A['SigWrite'] = wr
        match(x, wr, '4883ec28 488b09 488b01 ff5018 4883c428 c3', A, 'stream write (the call of the signature places)')
        match(x, s1 - 0x17, '41b908000000 488bd6 498bce 85c0 74? 4c8b05', A, 'signature place 1: r9d = 8 bytes')
        g = s1 + struct.unpack('<i', x.read(s1 - 4, 4))[0]
        assert x.read(struct.unpack('<Q', x.read(g, 8))[0] - B, 9) == b'SIGSTRM1\0', 'signature place 1: "SIGSTRM1"'
        match(x, s1, 'e8{SigWrite} 48833e00 0f85', A, 'signature place 1: the write, then its error check')
        match(x, s2 - 10, '488b8988000000 4885c9 7537 380d', A, 'signature place 2: jne when the stream has its signer')
        t = s2 + 2 + 0x37
        match(x, t, '41b904000000 4c8d05', A, 'signature place 2: the jne target writes 4 bytes')
        assert x.read(t + 13 + struct.unpack('<i', x.read(t + 9, 4))[0], 4) == b'2GIS', 'signature place 2: "2GIS"'
        match(x, t + 13, 'e8{SigWrite}', A, 'signature place 2: the write of "2GIS"')
        match(x, s3 - 0x24, '488d0d', A, 'signature place 3: the message')
        msg = s3 - 0x1D + struct.unpack('<i', x.read(s3 - 0x21, 4))[0]
        assert x.read(msg, 37) == b'Block signature calculation failed!\n\0', 'signature place 3: message'
        match(x, s3 - 0x1D, 'e8 ? ? ? ? 448b8bb8000000 488bd7 4c8b83c0000000 488b8b88000000 e8{SigWrite}', A,
              'signature place 3: the block signature write')
        A['Sig'] = [(s1, x.read(s1, 5)), (s2, x.read(s2, 2)), (s3, x.read(s3, 5))]
        assert A['Sig'][1][1] == b'\x75\x37'
        # one place each in the program
        text_va, text = x.section_data('.text')
        for pat, what in ((rb'\x41\xB9\x08\x00\x00\x00\x48\x8B\xD6\x49\x8B\xCE\x85\xC0\x74.\x4C\x8B\x05', 1),
                          (rb'\x48\x8B\x89\x88\x00\x00\x00\x48\x85\xC9\x75\x37\x38\x0D', 2),
                          (rb'\x48\x8D\x0D....\xE8....\x44\x8B\x8B\xB8\x00\x00\x00\x48\x8B\xD7\x4C\x8B\x83\xC0\x00\x00\x00\x48\x8B\x8B\x88\x00\x00\x00\xE8', 3)):
            n = len(re.findall(pat, text, re.S))
            assert n == 1, 'signature place %d: %d matches' % (what, n)
        for rva, b in A['Sig']:
            regions.append((rva - 16, 16, 'code before the signature place at 0x%X' % (B + rva)))
            regions.append((rva + len(b), 16, 'code after the signature place at 0x%X' % (B + rva)))
    else:
        assert not editor or A.get('SIG') is None
    # the strings
    for key, s in STRINGS:
        if 'STR_' + key in A:
            regions.append((A['STR_' + key], len(s) + 1, 'the string "%s"' % s))
    # the 16 bytes before and after every redirected call must be the original too
    for p in patches:
        if p is None: continue
        rva, name, target, what, b = p
        regions.append((rva - 16, 16, 'code before the redirected call at 0x%X' % (B + rva)))
        regions.append((rva + 5, 16, 'code after the redirected call at 0x%X' % (B + rva)))
    # no verified byte may be one the plugin changes (or a second copy would not recognize the first)
    changed = set()
    for p in patches:
        if p is None: continue
        changed.update(range(p[0] + 1, p[0] + 5))
    if A['TEXT_SAVE'] is not None:
        changed.update(range(A['TEXT_SAVE'], A['TEXT_SAVE'] + 9))
    if A['MemberNameGetter'] is not None:
        changed.update(range(A['MemberNameGetter'], A['MemberNameGetter'] + NAME_GETTER_LEN))
    if A['Sig']:
        for rva, b in A['Sig']:
            changed.update(range(rva, rva + len(b)))
    for rva, n, what in regions:
        assert not changed.intersection(range(rva, rva + n)), 'region %#x+%#x (%s) overlaps a changed byte' % (rva, n, what)
    return patches, regions


def aligned_finds(sec, pat):
    i = sec.find(pat)
    while i >= 0:
        if i % 8 == 0:
            yield i
        i = sec.find(pat, i + 1)


def declared_name(x, name, secs):
    """a kind-2 record {2, name, ...} of the program whose name is this one"""
    B = x.image_base
    for sva, sec in secs:
        for m in re.finditer(re.escape(name.encode() + b'\0'), sec):
            q = struct.pack('<QQ', 2, B + sva + m.start())
            for sva2, sec2 in secs:
                for i in aligned_finds(sec2, q):
                    return True
    return False


def declared_addr(x, va, secs):
    """a kind-2 record {2, name, user name, va, ...} of the program for this address"""
    for sva, sec in secs:
        for i in aligned_finds(sec, struct.pack('<Q', va)):
            if i >= 16 and struct.unpack_from('<Q', sec, i - 16)[0] == 2 and struct.unpack_from('<Q', sec, i + 8)[0] in (1, 2):
                return True
    return False


def main():
    paths, out_path = sys.argv[1:-1], sys.argv[-1]
    assert len(paths) == len(BUILDS), __doc__
    L = ['/* Generated by gen_expect.py from Sam2017_SeriousEditor.exe and Sam2017_Unrestricted.exe of each supported',
         '   build - do not edit. An RVA of 0 is something that program does not have. */',
         'typedef struct VerifyRegion { unsigned int rva, len; unsigned long long hash; } VerifyRegion;',
         'typedef struct CallSite { unsigned int rva; unsigned char orig[5]; } CallSite;',
         '/* asi_ns_bSignatures: the places where the editor writes the signature of the files it saves (2 or 5 bytes) */',
         'typedef struct SigSite { unsigned int rva; unsigned char len, orig[5]; } SigSite;',
         '#define NUM_SIG_SITES 3',
         '#define NUM_SITES %d' % len(SITES)]
    for i, name in enumerate(SITES):
        L.append('#define SITE_%-18s %d' % (name, i))
    L.append('#define NUM_DEVFLAG_SITES %d' % NUM_DEVFLAG)
    L.append('#define NAME_GETTER_LEN %d   /* mov rcx,[rcx+18h] ; jmp IdToString */' % NAME_GETTER_LEN)
    L.append('#define NUM_TST_FUNCTIONS %d   /* %s */' % (len(TST_NAMES), ', '.join(TST_NAMES)))
    L.append('#define TEXT_SAVE_LEN %d' % len(TEXT_SAVE_ORIG))
    L.append('static const unsigned char k_textSaveOrig[TEXT_SAVE_LEN] = { %s };   /* test edi,edi ; je +28h ; lea rdx,[rsp+30h] */'
             % ', '.join('0x%02X' % c for c in TEXT_SAVE_ORIG))
    L.append('')
    L.append('/* the strings of the program the declarations point at */')
    L.append('#define NUM_STRINGS %d' % len(STRINGS))
    for i, (key, s) in enumerate(STRINGS):
        L.append('#define STR_%-10s %2d   /* "%s" */' % (key, i, s))
    L.append('#define STR_NONE       -1')
    L.append('')
    L.append('/* the console variables: name, type (one of the strings), declaration flags, "min"/"max" values or STR_NONE */')
    L.append('typedef struct CVarDef { const char *name; int type; unsigned int flags; int minValue, maxValue; } CVarDef;')
    L.append('#define NUM_CVARS_EXE %d' % len(CVARS))
    L.append('#define CVAR_DEFS \\')
    for name, ty, fl, mn, mx in CVARS:
        L.append('    { %-36s STR_%-6s 0x%05X, %s, %s }, \\' % ('"%s",' % name, STRING_KEY[ty] + ',', fl,
                 'STR_' + STRING_KEY[mn] if mn else 'STR_NONE', 'STR_' + STRING_KEY[mx] if mx else 'STR_NONE'))
    L.append('')
    L.append('')
    entries = []
    for (date, exe, A), path in zip(BUILDS, paths):
        x = Exe(path)
        patches, regions = analyse(x, A)
        tag = ('Editor' if exe == EDITOR else 'Game') + date.split()[-1]
        if any(e[2] == tag for e in entries):          # a second build of that year: Editor2026_27Nov
            tag += '_%s%s' % (date.split()[0], date.split()[1][:3])
        L.append('/* %s of %s */' % (exe, date))
        L.append('static const VerifyRegion g_verify%s[] = {' % tag)
        for rva, n, what in regions:
            L.append('    { 0x%07X, 0x%03X, 0x%016XULL }, /* %s */' % (rva, n, fnv1a64(x.read(rva, n)), what))
        L.append('};')
        L.append('static const CallSite g_sites%s[NUM_SITES] = {' % tag)
        for name, p in zip(SITES, patches):
            if p is None:
                L.append('    { 0, { 0 } },                                   /* %s: not in this program */' % SITE_WHAT[name])
                continue
            rva, name, target, what, b = p
            L.append('    { 0x%07X, { %s } }, /* %s */' % (rva, ', '.join('0x%02X' % c for c in b), what))
        L.append('};')
        if A['Sig']:
            L.append('static const SigSite g_sig%s[NUM_SIG_SITES] = {' % tag)
            for (rva, b), what in zip(A['Sig'], ('call: "SIGSTRM1" at the start of the file', 'jne: the "2GIS" header with the key name and signature',
                                                  'call: the block signature')):
                L.append('    { 0x%07X, %d, { %s } }, /* %s */' % (rva, len(b), ', '.join('0x%02X' % c for c in b), what))
            L.append('};')
        L.append('')
        entries.append((date, exe, tag, x, A, len(regions)))
    L.append('/* the supported programs and builds: identity, the tables above, the RVAs it uses (0: not in that program) */')
    L.append('typedef struct ExeBuild {')
    L.append('    const wchar_t *exeName, *date;')
    L.append('    unsigned int timeDateStamp, sizeOfImage, checkSum;')
    L.append('    unsigned long long imageBase;')
    L.append('    const VerifyRegion *verify; unsigned int numVerify;')
    L.append('    const CallSite *sites;')
    L.append('    const SigSite *sig;                          /* 0: the game (no asi_ns_bSignatures) */')
    for i in range(0, len(FIELDS), 6):
        L.append('    unsigned int %s;' % ', '.join('rva' + f for f in FIELDS[i:i + 6]))
    L.append('    unsigned short tstName[NUM_TST_FUNCTIONS];   /* qword index of the name in each testing symbol\'s record */')
    L.append('    unsigned int rvaStr[NUM_STRINGS];')
    L.append('    unsigned int rvaCvar[NUM_CVARS_EXE];')
    L.append('} ExeBuild;')
    L.append('static const ExeBuild g_builds[] = {')
    for date, exe, tag, x, A, nreg in entries:
        L.append('    { L"%s", L"%s", 0x%08Xu, 0x%08Xu, 0x%08Xu, 0x%XULL, g_verify%s, %d, g_sites%s, %s,' % (
            exe, date, x.ts, x.size_of_image, x.checksum, x.image_base, tag, nreg, tag, ('g_sig' + tag) if A['Sig'] else '0'))
        L.append('      ' + ', '.join('0x%07X' % (A[f] or 0) for f in FIELDS) + ',')
        L.append('      { ' + ', '.join('%d' % v for v in A['TstNames']) + ' },')
        L.append('      { ' + ', '.join('0x%07X' % (A.get('STR_' + k) or 0) for k, s in STRINGS) + ' },')
        cvs = [A['cvars'][n][0] if n in A['cvars'] else 0 for n in CVAR_NAMES]
        L.append('      { ' + ',\n        '.join(', '.join('0x%07X' % c for c in cvs[i:i + 8]) for i in range(0, len(cvs), 8)) + ' } },')
    L.append('};')
    L.append('#define NUM_BUILDS %d' % len(entries))
    open(out_path, 'w').write('\n'.join(L) + '\n')
    print('%d builds, %s regions' % (len(entries), '/'.join(str(e[5]) for e in entries)))


if __name__ == '__main__':
    main()
