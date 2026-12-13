Sam2017_LoadUnsigned.asi  -  version 2.2
Load valid assets that are missing the editor signature (+ unshare)
Serious Sam Fusion 2017: Sam2017_SeriousEditor.exe and Sam2017_Unrestricted.exe

CHANGES
-------
2.2  Removed the asi_ns_bNoSignatures console variable added in 2.1 and the two
     internal vtable calls plus the branch between them that it controlled (they
     caused compatibility problems). This build touches none of those bytes and
     installs no engine hooks at all - it is back to the three build-agnostic
     signature patches: load unsigned (stream credential check + signature-
     context gate) and the licensed-resource gate (unshare). No cvar, no stubs,
     no per-build engine table, no help file.

2.1  (removed in 2.2) added the asi_ns_bNoSignatures console variable.

2.0  No longer tied to a specific build. Instead of recognising the exe by its
     TimeDateStamp/SizeOfImage and carrying a per-build address table, every
     site is now located at launch by scanning the module's .text for a byte
     signature that pins the exact instruction and wildcards the bytes that
     move between builds (call/jump targets, RIP displacements). A new game
     release normally needs no update to the plugin.

     If any in-scope site cannot be placed (zero matches, or - to stay safe -
     more than one) or cannot be written, NOTHING is changed: the plugin shows
     one message box naming the site(s) it could not place and leaves the
     program running unchanged - the same "do nothing and warn" behaviour the
     old checksum check had. Editor vs game is told apart by the exe file name
     (stable across releases), not by checksum.

     Added three editor-only changes (the game is untouched by them): two
     internal vtable calls and the conditional branch between them are erased
     (NOP). These were supplied as addresses in the Feb-2022 "_Internal" editor
     and located in the retail editor by matching the same code.

     Verified against the current retail editor+game, the previous retail
     editor, and the 2022 _Internal editor. Older builds are handled too wher-
     ever the same code is present, but were not on hand to test.

1.2  Extra patch, 19 November 2026 Sam2017_SeriousEditor.exe only: the
     conditional jump at 0x1417B9A12 is forced unconditional
     (je 0x1417B9A25 "74 11" -> jmp 0x1417B9A25 "EB 11"), so the editor always
     takes that branch and skips the adjacent "Cannot unshare licensed
     resource." path. Like every other site it is matched against its expected
     bytes (74 11) first and left alone if they differ, and it is independent
     of the two signature patches (it still applies even if another mod changed
     the signature code, and vice versa). The other three targets (both 7 June
     2019 exes and the 19 November 2026 game) are unchanged. The log now adds
     an "extra forced jump ... -> taken" line when it applies.

1.1  Works with the updated executables of 19 November 2026 (and still with
     the ones of 7 June 2019). The two checks are the same code in the new
     build, only at other addresses:
       editor  0x140BBC94E (stream credentials), 0x140D944E5 (second gate)
       game    0x140D98A5E (stream credentials), 0x1401F7A85 (second gate)
     The behaviour is unchanged.
==========================================================================

WHAT IT DOES
------------
By default the editor and the game refuse to load an asset that is not signed
with a sufficient (EDITOR) signature:

    '<file>' isn't signed with sufficient credentials (EDITOR)
    Stream is signed with insufficient credentials.

This plugin makes both programs load such assets anyway. The signature check
itself is left in place - the engine still reads the SIGSTRM header and still
verifies a signature that IS present (a present but broken signature still
fails, exactly as before). Only the final "this stream does not carry
sufficient credentials" decision is changed, so a missing or insufficient
signature no longer stops the asset from loading: the stream continues down
the same path a correctly signed one would.

So:
  - An unsigned but otherwise valid asset (e.g. Shield_nosig.mdl) loads.
  - A correctly signed asset (e.g. Shield_sig.mdl) loads as before.
  - A file that is damaged in some other way still fails for that reason.

INSTALL
-------
It uses the same msimg32.dll ASI loader as the other Sam2017 mods: msimg32.dll
next to the exe, plugins in the "plugins" folder next to the exe.

    Copy Sam2017_LoadUnsigned.asi into that plugins folder.

Both the editor and the game need it, so if they use different plugins
folders, put a copy in each. Unlike the other plugins it patches code only, so
it does not matter whether it loads before or after the engine starts.

At every start it writes Sam2017_LoadUnsigned.log next to itself, listing each
site it found and patched and ending with "applied: <exe>". If a site cannot be
located or written (a reworked build, or code already changed by another mod),
it shows one message box naming the site(s), writes the reason to the log, and
leaves the program untouched - no site is patched in that case.

NOTES
-----
  - This only removes the credentials requirement. It does not sign anything
    and does not change any files on disk - it is the opposite approach to
    sesigner.exe (which adds a signature to each file). Use whichever fits:
    this plugin if you just want unsigned content to load on your machine;
    sesigner if you want the files themselves to carry a signature (for
    example to share them with people who do not run this plugin).
  - Anyone who loads a level or mod that depends on unsigned assets needs this
    plugin too, or those assets must be signed with sesigner instead.
  - Works together with Sam2017_MultiPathMarker.asi, Sam2017_CellShaded.asi,
    Sam2017_MultiSpawnerOrder.asi and Sam2017_AutoPatrol.asi (none of them
    patch the same code).

HOW IT WORKS (all in memory, the exe files are not modified)
------------------------------------------------------------
At launch the plugin scans the running module's .text for each site's byte
signature. A site is patched only if its signature is found at exactly one
place; the fixed bytes of the signature (including the instruction's opcode)
are the "expected bytes" check. The sites, in both the editor and the game
unless noted:

  - Stream-stack credential check (editor + game): after the engine looks for a
    sufficient signature, the test that turns "none found" into the error is
    replaced by an unconditional jump to the success continuation (the jump's
    target is recomputed from the original branch, so it always lands where a
    correctly signed stream would).
  - Second signature-context gate (editor + game): its conditional "proceed"
    branch is made unconditional.
  - Licensed-resource gate (editor only): the "Cannot unshare licensed
    resource." branch is forced so that path is skipped (unshare).

If any in-scope site is missing or ambiguous, the plugin patches nothing and
reports that it is not compatible with this build (see INSTALL).

The source is in the "source" folder: src\ is the plugin (C, no runtime
library, built with clang + lld-link, see build.sh; the sites live in
patches.inc as signatures), tools\ verifies them (verify_patch.py scans each
exe, checks every signature is unique, applies the patches to a copy in memory
and disassembles the result; signatures.py mirrors patches.inc), test\ runs the
check (set SAM2017_BIN to a folder holding the editor and/or game exes).
