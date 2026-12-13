/*
 * Test harness for Sam2017_EditorToolsQOLpatches.asi (Linux x86-64).
 *
 * Maps the real Sam2017_SeriousEditor.exe image at its fixed base 0x140000000, loads the plugin
 * DLL with a fake kernel32, calls its DllMain, then runs the editor's own code:
 *   - its static initializers, object IDs and the document's undo journal;
 *   - a skeleton (CEditSkeleton with a LOD) and its bones made with the skeleton editor's own
 *     undoable functions (create bone, set name, parent and placement) in one undo step;
 *   - the skeleton editor's own bone selection object (vtable 0x14261A2E8) and its select and
 *     deselect functions, at +0x3A0 of a stand-in skeleton editor;
 *   - the tools Tool.SetBoneParent and Tool.SetBoneParentInPlace, made by their own factories and
 *     run through vtable slot 30, as the editor's tool activation runs them: with one bone selected
 *     the editor's Reparent (0x1419EE000), with several the plugin's;
 *   - the editor's undo and redo.
 * The skeleton editor's window and its text dialog (0x141673DB0) are faked: the dialog records
 * what it was asked and answers with the test's text.
 *
 * GUI border colours (borders_part.c): the editor's preferences (0x1416360D0), its GUI colours
 * service (0x14167E630: the section "Skins/Custom/Colors", and with the plugin its own), its GUI
 * classes and its borders service (0x141690060, 0x1417161B0, 0x141655520), then the editor's own
 * border registrations (the skin's borders, the tab bar, the tabs, the document panels), the
 * colours' mdPostChange and "set defaults", and the writing of the preference modules
 * (0x1416366C0). Faked: posting GUI messages, writing a .prefs file (recorded) and two type
 * descriptions of the GUI classes (the meta types are not registered in this harness).
 */
#define _GNU_SOURCE
#include <math.h>
