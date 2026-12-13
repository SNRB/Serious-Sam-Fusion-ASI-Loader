# Sam2017_EditorToolsQOLpatches.asi

ASI plugin for Serious Editor of Serious Sam Fusion 2017 (`Sam2017_SeriousEditor.exe`) with quality-of-life changes
for the editor. It was made from the editors of 7 June 2019, 19 November 2026 and 27 November 2026, and it is not tied
to them: it finds what it uses in the editor it is loaded into (see "Checks" below). Two changes, each found, checked
and applied on its own:

1. **GUI border colours in Preferences.** The colours of the borders the editor draws its GUI with can be changed in
   Preferences, section **Skins > Custom > Borders**. This includes the light and dark lines around docked panels,
   tabs, buttons and menus. The colours are kept in their own file, `Sam2017_EditorToolsQOLpatches.prefs`, not in
   `EngineGUI.prefs`.
2. **Skeleton editor: Reparent with several bones selected.** **Reparent** (Shift+S) and **Reparent in place**
   (Shift+Alt+S) give the new parent to every selected bone, not only to the first one. You get one dialog and one undo
   step. No file format changes.

## Changes

**11 December 2026: not tied to the three builds**

The plugin no longer recognizes the exe by its date and checksum. Each change finds what it uses in the editor it is
loaded into: each place by a pattern of the code around it (the addresses that differ between builds, and the bytes
the plugins of the set change, left out), or read from code near a place found before (the two tools' factories and
vtables through the code that registers the tools; the GUI colours service, whose code is that of 42 other services,
by its string "Skins/Custom/Colors"). Then it checks every function the change calls, changes or relies on, as a
whole: it must be the same code as in one of the three builds (a hash of it with those addresses and bytes left
out). An update of the editor that leaves them as they were does not stop it; one that changes them stops that
change, with a message box: "This version of the editor is not compatible with it: ... The editor may have been
updated; the plugin needs an update for it." The other change is made if its own places and checks are found. In the
game it does nothing, as before. What it changes is the same as before.

**7 December 2026: the editor of 27 November 2026**

The plugin also works with the editor of 27 November 2026 (and still with those of 7 June 2019 and 19 November 2026);
it recognizes the build. The update moved the code the plugin uses without changing it: every address was found again
by matching the code of the two November builds function by function, and `src/gen_expect.py` checks all of it in the
new exe exactly as in the others. In that build the two slots are `0x142689480` and `0x1426895A0` (vtables
`0x142689390` and `0x1426894B0`), the editor's Reparent is `0x141A2F3B0`. Nothing else changed.

**28 November 2026**
- **GUI border colours** (new, see below).
- The two changes are checked and applied separately. If one cannot be applied, the other still is; the log file and
  one message box say which one was not applied and why.
- The reparent fix is unchanged.

**19 November 2026 build**

The plugin works with the editor of 19 November 2026 as well as the one of 7 June 2019; it recognizes the build and
uses its addresses. The editor's Reparent, the two tools and every editor function the plugin calls are the same code
in the new build, only at other addresses, so it behaves exactly the same. In the new build the two slots are
`0x1426883F0` and `0x142688510` (vtables `0x142688300` and `0x142688420`), the editor's Reparent is `0x141A2ED70`.
`src/gen_expect.py` now reads both exes and writes a table per build into `src/exe_expect.h`; the test harness runs
on both builds (see Tests).

## GUI border colours

The editor draws the borders of its GUI from lists of line colours that are fixed in its code. The light frame around
a docked panel, where the mouse is in your screenshot, is the border **`Borders.DocumentPanel`**: four lines on each
side. Unlike the GUI colours (Skins > Custom > Colors), these could not be changed until now.

### What you get

Open the Preferences and choose **Skins > Custom > Borders**, next to Colors. It works like Colors:

- **Groups.** Each border is a group named after the border, for example `Borders.DocumentPanel (16 colors)`. Both
  builds have the same 46 borders; those with lines get a group. Some of them:
  - `Borders.DocumentPanel`: the frame of docked panels and documents;
  - `Border.TabBar`, `Border.TabItem_Active`, `Border.TabItem_Inactive`: the tab bar of docked panels and its tabs;
  - `Border.MenuPanel`, `Border.MenuSeparator_Horizontal`, `Border.MenuSeparator_Vertical`: menus;
  - `Border.Button_*`, `Border.FlatButton_*`, `Border.Button2_*`, `Border.ScrollbarButton`: buttons;
  - `Border.ColumnBar*`: column headers;
  - `Border.Thin*`, `Border.S3D_*`, `Border.M3D_*`, `Border.Panel`, `Border.StatusBar`: frames used by many controls.
- **Colours.** Each line of a border is one colour, named `<border>.<side>.<n>`. The side is `Left`, `Top`, `Right`
  or `Bottom`, and `n` counts from the outside: 1 is the outermost line. For `Borders.DocumentPanel` the editor's
  colours are:

  | Side           | 1 (outermost) | 2      | 3      | 4      |
  |----------------|---------------|--------|--------|--------|
  | Left and Top   | D4D0C8        | FFFFFF | D4D0C8 | D4D0C8 |
  | Right and Bottom | 404040      | 808080 | D4D0C8 | D4D0C8 |

- **Changes show at once,** as with Colors: change a colour and the border is redrawn with it.
- **Default** (the button of the Preferences) gives this section the editor's colours back.
- **A colour with alpha 0 is not drawn.** The line keeps its place and whatever is behind it shows through. This is
  how the editor itself makes invisible lines (`Border.Thin_Invisible`).

### Where the colours are kept

The editor keeps its preferences in one file per module (`EngineGUI.prefs`, `EditingKit.prefs`, ...). The plugin's
section is in a module of its own, so the colours go to **`Sam2017_EditorToolsQOLpatches.prefs`, in the same folder
as `EngineGUI.prefs`**. The editor writes this file together with its own: when it closes, and when the Preferences are
closed with OK.

- The editor's own .prefs files never get anything of the plugin. An editor without the plugin opens them as always,
  and it never reads `Sam2017_EditorToolsQOLpatches.prefs`.
- To start over, close the editor and delete `Sam2017_EditorToolsQOLpatches.prefs`.
- A colour in the file for a line that the editor does not make in a session (another build, for instance) is listed
  with "[Unused]" after its name, as with the editor's own colours, and is kept.

### Needs the plugin loaded at startup

The plugin gives each line its colour when the editor makes the border, while its GUI starts. So this change needs the
plugin loaded before that, as the `msimg32.dll` loader does. If the plugin is loaded later, the border colours are not
added (the log file and a message box say so), and the reparent fix works all the same.

## Skeleton editor: Reparent with several bones selected

Select some bones in the skeleton editor and press Shift+S (the editor lists the command as **Set bone parent...**;
Shift+Alt+S is **Set bone parent in place...**). The dialog names them:

    Reparent bones
    Choose new parent for the 3 selected bones: 'ArmL', 'ArmR' and 'Head'

It starts with the first bone's current parent, like the editor's own dialog. Type or pick the new parent and press
OK. Every selected bone then gets that parent, the same way the editor reparents one bone: it keeps its place in the
model (its placement relative to the new parent is set so that it does not move), and so do the bones under it. The
console says what was done:

    Reparent bones: 'ArmL', 'ArmR' and 'Head' are now under 'Spine' (kept in place).

One Ctrl+Z undoes it for all of them.

- **One bone selected** (or none): the editor's own Reparent runs, unchanged.
- **The new parent is one of the selected bones:** it keeps its own parent, the others go under it.
- **A selected bone that the new parent hangs below** keeps its parent, because the change would make a loop. The
  console says which bones were left as they were, and why:

      Reparent bones: 'Prop' is now under 'Head' (kept in place). Not changed: 'Spine' (the new parent hangs below it, so that would make a loop).

  If that leaves nothing to change, nothing is done and the console shows a warning.
- **An empty name** makes the bones roots (no parent), as the editor does for one bone.
- **A name no bone has** is set as their parent name, as the editor does for one bone; they then have no parent bone.
  The console points this out, so a typo is easy to notice (and to undo).
- **Several LODs:** each bone gets the bone of that name in its own LOD, as the editor looks up parents.
- **Cancel** changes nothing.

In this build, **Reparent** and **Reparent in place** run the same code, which keeps the bone in place (the "in place"
argument the editor gives it is not used). The plugin keeps that behaviour for both, for any number of bones.

## Install

Put `Sam2017_EditorToolsQOLpatches.asi` in the `plugins` folder next to `Sam2017_SeriousEditor.exe`, together with the
`msimg32.dll` loader next to the exe (the same setup as the other Sam2017 plugins, and it works alongside them). It
replaces the previous version of the same name. In the game (`Sam2017_Unrestricted.exe`) it does nothing. What it did
is written to `Sam2017_SeriousEditor.asi.log` next to the exe:

    [Sam2017_EditorToolsQOLpatches.asi] applied to Sam2017_SeriousEditor.exe (vtable slots 0x1426883f0 and 0x142688510): Skeleton editor "Reparent" (Shift+S) and "Reparent in place" (Shift+Alt+S) give the new parent to every selected bone
    [Sam2017_EditorToolsQOLpatches.asi] applied to Sam2017_SeriousEditor.exe (the call at 0x1416be6f1 and the functions at 0x141695a90, 0x141695130, 0x141695290 and 0x1416bd9c0, stubs at 0x...): GUI border colours in Preferences, section "Skins/Custom/Borders", kept in Sam2017_EditorToolsQOLpatches.prefs
    [Sam2017_EditorToolsQOLpatches.asi] Preferences section "Skins/Custom/Borders" added, kept in Sam2017_EditorToolsQOLpatches.prefs: <n> saved colour(s) of <m> border(s) read

(the addresses of the editor of 19 November 2026). The last line comes when the editor starts its GUI; the first
time it says "no saved colours yet".

## How it works

The addresses in this section are those of the 2019 build; `tools/gen_expect.py` has those of all three builds
the plugin was made from (the plugin finds them in the running editor: `src/places.h`).

### GUI border colours

- **Borders.** A border is four lists of line colours (left, top, right, bottom; the first line of each is the
  outermost). `RegisterBorder` (`0x141655EF0`) makes them. `AddBorderColor` (`0x141655590`, one line on one side) or
  `AddBorderColor4` (`0x1416556F0`, one line on each side) fill them when the GUI starts. The border drawing
  (`0x1416558A0`) reads these lists each time it draws, and skips lines whose colour has alpha 0.
- **GUI colours and preferences.** The GUI colours are a `CGuiColorPreferences` object: groups of named colours, each
  with its value and its default. That object is the section "Skins/Custom/Colors" of the preference module
  "EngineGUI", registered by the GUI colours service (`RegisterPrefSection` `0x1416362E0`, called at `0x14167E671`).
  The editor keeps each module in "<folder><module>.prefs". It reads that file when the module's first section is
  registered, and writes it with the others.
- **The plugin's section.** Right after the editor registers "Skins/Custom/Colors", the plugin registers its section
  "Skins/Custom/Borders" in its own module "Sam2017_EditorToolsQOLpatches", with the editor's create function for
  the colours. So it is a `CGuiColorPreferences` too, read, shown, edited and written by the editor exactly like its
  colours.
- **Hooks.**
  - The first instruction of `RegisterBorder`, `AddBorderColor` and `AddBorderColor4` jumps to the plugin. Each line
    added gets an entry in the section, made the way the editor registers its colours (`RegisterColorInHolder`
    `0x14167E130`): group = the border's name, default = the editor's colour, and a saved value is kept. The line then
    gets the entry's colour.
  - `CGuiColorPreferences::mdPostChange` (`0x14167D940`) runs when a colour is changed in Preferences. Its first
    instruction jumps to the plugin, which runs it, then gives every line its entry's colour.
  - The section's object gets a copy of the colours' vtable whose "set defaults" (run by the Default button) calls
    the editor's, then does the same.
- **Locating things.** The plugin finds its section through the editor (`FindPrefSection` `0x141635B30`) and each
  border through the editor's lookup (`0x141655EB0`); a border is changed only while the editor still has it as it
  was made. Nothing else of the editor is changed: these five places (the call and four first instructions), each 5
  bytes, lead to the plugin through a block of stubs it reserves next to the program.

### Reparent

Both commands are skeleton editor tools, `Tool.SetBoneParent` and `Tool.SetBoneParentInPlace`. When the editor runs
a tool it calls slot 30 of the tool's vtable (`0x142621F70` and `0x142622090`). For these two tools that slot leads to
the same function, `0x1419EE000`. It:

- takes the first bone of the selection list (`0x1419D9DB0`, in the order of selecting);
- asks for the parent name (`0x141673DB0`, with the hint list `HintList.Bones`);
- in one undo step:
  - sets the bone's parent name (`0x1419D2780`);
  - gives the bone the placement relative to its new parent that keeps it where it is (`0x1419D27A0`), from the
    bone's placement in the model before and the parent's after (`0x1419F5630`);
- rebuilds the skeleton tree.

The plugin changes the two slots (8 bytes each, in the program's read-only data, made writable for the change and
read-only again) to its own function:

- With one bone selected or none, it calls `0x1419EE000` as before.
- With several, it shows one dialog. It then decides which bones change from the skeleton as it is: not the new
  parent itself, and not a bone the new parent hangs below.
- In one undo step ("Reparent bones") it does, for each bone, what the editor does for one: it uses the same editor
  functions, sets the same relative placement (inverse of the new parent's placement in the model, times the bone's)
  and rebuilds the skeleton tree.

The skeleton changes through the editor's own undoable functions, so the skeleton files are written as the editor
always writes them.

### Checks

The plugin runs in `Sam2017_SeriousEditor.exe` only (by the name of the file; the loader loads plugins into the editor
and the game only, and in the game the plugin does nothing). Before making a change, it:

- finds the places the change uses (`src/places.h`, a set for each change, made by `tools/gen_sigs.py`): each by a
  pattern of the code around it, found exactly once in the editor, or read from code near a place found before (a
  call, a jump or an address the code refers to);
- checks that what the change replaces still holds its original value (the two slots: the tools' own functions; the
  five places of the border colours: the call of `RegisterPrefSection` and the first instructions);
- checks the whole of every function the change calls, changes or relies on, and the data it relies on: FNV-1a hashes
  with the addresses that differ between builds, and the bytes the plugins of the set change, left out, which must
  be those of one of the builds it was made from:
  - for the reparent fix (37 checks): the editor's Reparent, the two tools' functions, factories and vtables, the
    function that registers the tools (ids, factories, shortcuts), the two commands, and every editor function it
    calls;
  - for the border colours (26 checks): the GUI colours service and its create and set functions, the
    `CGuiColorPreferences` type (constructor, destructor, vtable, set defaults, mdPostChange and its declaration),
    `RegisterColorInHolder` and its helpers, the preference functions, the border functions and the border drawing;
- for the border colours, that the GUI has not started yet.

A change whose places are not found or whose check fails is not made, and the log file and a message box say why;
the other change is made if its own places and checks are found. A second copy of the plugin in the same process sees
that the first one was applied and does nothing.

## Building

Run `src/build.sh`, which needs clang, lld-link and llvm-dlltool (no Windows SDK or C runtime).
`python3 tools/gen_sigs.py` (with `_PortTools/sigkit`; the exes in `SAM2017_EXES`, by default `/mnt/user-data/uploads`)
writes `src/places.h`, the places and checks of each change, from the three original editors: it runs the analysis of
`tools/gen_expect.py` on each, which asserts what the plugin assumes:

- about the two tools: their vtables and slot 30, their factories, ids and shortcuts, and the calls in the editor's
  Reparent;
- about the border colours: the code of each function and place it relies on, the layout of the borders and of the
  colours, and that no jump of the program lands inside the bytes it replaces.

## Tests

`harness/` (Linux x86-64) maps the real exe at `0x140000000`, loads the plugin with a fake kernel32 and calls its
`DllMain` the way the loader does. Then it runs the editor's own code.

**Reparent:**

- a skeleton (a `CEditSkeleton` with one LOD of 13 bones), made with the skeleton editor's own undoable functions
  (create bone, set name, parent and placement);
- the skeleton editor's own bone selection object and its select and deselect functions (the selection list keeps
  the order of selecting);
- the two tools made by their own factories and run through slot 30, with the editor's undo and redo.

Only the skeleton editor's window and the text dialog are faked; the dialog records what it is asked and gives the
test's answer. The tests check:

- with one bone, the editor's own Reparent runs (its dialog, the bone kept in place, undo);
- with three bones, one dialog that names them, and all three under the new parent;
- no bone moves in the model, children included;
- the first bone gets exactly the placement the editor's own Reparent gives it (to 6e-8);
- the console message, the skeleton tree rebuilt, one undo step that restores everything exactly, and redo;
- the new parent among the selection, a bone above the new parent (no loop is made), all of them above it (nothing
  done, a warning), an empty name, a name no bone has, Cancel, nothing selected (the editor's own message), and
  Reparent in place.

**Border colours:** the editor's preferences, its GUI colours service, its GUI classes and its borders service start
as the GUI starts them, then the editor makes its borders. This uses its own functions for the skin's 12 borders, the
tab bar and the tabs, and the document panels (`Borders.DocumentPanel`). Faked are only the posting of GUI messages,
the writing of a .prefs file (recorded: the file name and the object) and two of the GUI's type descriptions, which
are not registered in the harness. The tests check:

- the two sections: the editor's "Skins/Custom/Colors" in "EngineGUI", the plugin's "Skins/Custom/Borders" alone in
  "Sam2017_EditorToolsQOLpatches", a `CGuiColorPreferences` made by the editor's create function;
- one entry per line (83 lines of 16 borders), named and ordered as above, with the editor's colours as values and
  defaults, while the borders keep the editor's colours; none in the editor's colours;
- a colour changed and the editor's mdPostChange run: the border's line gets it (with alpha 0 too), the other lines
  do not, and a change of the editor's own colours works as before;
- Default: the lines and the entries back to the editor's colours;
- a border made again, as at the next start with colours read from the file: it gets them at once;
- the editor writing its preferences: `UserData/<profile>/Prefs/EngineGUI.prefs` has nothing of the plugin,
  `Sam2017_EditorToolsQOLpatches.prefs` has its section;
- borders made before the section exists (mode `order`) get their entries when it is registered.

The `baseline` mode runs the same code without the plugin: only the first bone gets the new parent, and the GUI has
the editor's section and colours only.

    harness/rebuild.sh
    harness/run_all.sh <editor of 7 June 2019> <editor of 19 November 2026> <editor of 27 November 2026> src/out/Sam2017_EditorToolsQOLpatches.asi
    # one mode: harness/harness <exe> <asi> full|baseline|order|late|twice|conflict|conflictb|relied|reliedb|noplace|game|wrongbuild

`harness26` is the same harness for the editor of 19 November 2026: `rebuild.sh` makes it from the same source with
the editor addresses replaced by those of `harness/addr_2026.txt` (`harness/apply_map.py`), and `harness26b` for the
editor of 27 November 2026 from `harness26.c` with those of `harness/addr_2026b.txt`. All 12 modes pass on all three
builds (`full`: 64 checks), so the editor's own code of each build was run with the plugin. The other modes cover: loaded
after the GUI started (`late`: the reparent fix only), a second copy, another mod's change in a slot (`conflict`) or
in a hooked place (`conflictb`), changed code each change relies on (`relied`, `reliedb`: that change is not made,
"not compatible", the other is), a place not found (`noplace`: the string of the GUI colours' section changed: the
border colours are not made, the reparent fix is), the game (nothing done), and another build with the same code
(`wrongbuild`: both changes made, at the same places).
