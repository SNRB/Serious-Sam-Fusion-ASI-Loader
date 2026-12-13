#!/usr/bin/env python3
"""The analysis of the editors Sam2017_EditorToolsQOLpatches.asi was made from (Sam2017_SeriousEditor.exe of 7 June
2019, 19 November 2026 and 27 November 2026): the RVAs of the editor functions and data the plugin uses, the code and
data each of its two features relies on, the vtable slots the reparent fix changes (with their original values) and
the five places the border colours change (with their original bytes). The 2026 builds are the same code at other
addresses; every assertion below is checked for each. tools/gen_sigs.py runs this analysis and makes from it
src/places.h, with which the plugin finds all of that in the editor it is loaded into (it does not know builds). Run
directly, it writes those tables per build (the plugin's former exe_expect.h), for reference.
Usage: gen_expect.py <Sam2017_SeriousEditor.exe of 7 June 2019> <Sam2017_SeriousEditor.exe of 19 November 2026>
                     <Sam2017_SeriousEditor.exe of 27 November 2026> <out.h>"""
import sys, struct, re

# ---- the addresses (RVAs) of each build
BUILDS = [
    ('7 June 2019', dict(
        # skeleton editor: Reparent with several bones selected
        REPARENT=0x19EE000, THUNK_REPARENT=0x19EDFF0, THUNK_IN_PLACE=0x19EDFE0,
        VT_REPARENT=0x2621F70, VT_IN_PLACE=0x2622090,
        FACTORY_REPARENT=0x19EF2C0, FACTORY_IN_PLACE=0x19EF280,
        REG=0x19EEB47, REG_IN_PLACE=0x19EEC47, REG_IN_PLACE_FACTORY=0x19EEC69, KEY_REPARENT=0x19EEC33, KEY_IN_PLACE=0x19EED33,
        CMD_IN_PLACE=0x19EF3F0, CMD_REPARENT=0x19EF420,
        BoneSelection=0x19D9DB0, ListAddRef=0x15BF7C0, ListRelease=0x15BFE40, ListCount=0x15BFD00, ListItem=0x15BFD30,
        BoneName=0x19D2330, BoneLOD=0x19D23A0, BoneParentName=0x19D23F0, FindBone=0x19F5540, BonePlacement=0x19F5630,
        BoneParent=0x19F5730, SetBoneParent=0x19D2780, SetBoneRelPlacement=0x19D27A0, BoneFromHandle=0x19DC1E0,
        LODHandle=0x19DC2E0, AskText=0x1673DB0, CStringFrom=0x0B25C50, CStringFree=0x0B269A0,
        IdentFromString=0x0B2AB30, IdentText=0x0B2A9F0, UndoBegin=0x15C0510, UndoCommit=0x15C0680, UndoEnd=0x15C05B0,
        SkeletonTree=0x19EC460, SkeletonTreeReset=0x19EC2A0, ConsoleInfo=0x0B1FFD0, ConsoleWarning=0x0B20970,
        # GUI border colours: preferences, the GUI colours service, the borders
        RegisterPrefSection=0x16362E0, FindPrefSection=0x1635B30, PrefModules=0x32A7530,
        ColorsStart=0x167E630, ColorsCreate=0x167E7D0, ColorsSet=0x167E770, GuiColors=0x32AB660,
        ColorPrefsType=0x32AB680, ColorPrefsCtor=0x167DB10, ColorPrefsVtbl=0x2501168, ColorPrefsDtor=0x167DCC0,
        ColorPrefsGetType=0x167EA30, ColorPrefsSetDefaults=0x167DEA0, ColorPrefsPostChange=0x167D940,
        PostChangeDecl=0x2501108, RegisterColor=0x167E8C0, RegisterColorInHolder=0x167E130,
        HolderGroupsGrow=0x167E000, HolderColorsGrow=0x167DF00, HolderRemoveGroup=0x167E4C0,
        RegisterBorder=0x1655EF0, BorderCtor=0x1655300, AddBorderColor=0x1655590, AddBorderColor4=0x16556F0,
        GetBorderSides=0x1655EB0, BorderRegistry=0x32A9600, HandlePtr=0x0B2BE80, SkinFind=0x1715AD0,
        DrawBorder=0x16558A0)),
    ('19 November 2026', dict(
        REPARENT=0x1A2ED70, THUNK_REPARENT=0x1A2ED60, THUNK_IN_PLACE=0x1A2ED50,
        VT_REPARENT=0x2688300, VT_IN_PLACE=0x2688420,
        FACTORY_REPARENT=0x1A30030, FACTORY_IN_PLACE=0x1A2FFF0,
        REG=0x1A2F8B7, REG_IN_PLACE=0x1A2F9B7, REG_IN_PLACE_FACTORY=0x1A2F9D9, KEY_REPARENT=0x1A2F9A3, KEY_IN_PLACE=0x1A2FAA3,
        CMD_IN_PLACE=0x1A30160, CMD_REPARENT=0x1A30190,
        BoneSelection=0x1A1AAE0, ListAddRef=0x15FF420, ListRelease=0x15FFAA0, ListCount=0x15FF960, ListItem=0x15FF990,
        BoneName=0x1A130A0, BoneLOD=0x1A13110, BoneParentName=0x1A13160, FindBone=0x1A361A0, BonePlacement=0x1A36290,
        BoneParent=0x1A36390, SetBoneParent=0x1A134F0, SetBoneRelPlacement=0x1A13510, BoneFromHandle=0x1A1CF00,
        LODHandle=0x1A1D000, AskText=0x16B3E30, CStringFrom=0x0B25940, CStringFree=0x0B26690,
        IdentFromString=0x0B2A840, IdentText=0x0B2A700, UndoBegin=0x1600170, UndoCommit=0x16002E0, UndoEnd=0x1600210,
        SkeletonTree=0x1A2D1D0, SkeletonTreeReset=0x1A2D010, ConsoleInfo=0x0B1FCE0, ConsoleWarning=0x0B20680,
        RegisterPrefSection=0x1675FE0, FindPrefSection=0x1675830, PrefModules=0x3308800,
        ColorsStart=0x16BE6B0, ColorsCreate=0x16BE850, ColorsSet=0x16BE7F0, GuiColors=0x330C930,
        ColorPrefsType=0x330C950, ColorPrefsCtor=0x16BDB90, ColorPrefsVtbl=0x2567378, ColorPrefsDtor=0x16BDD40,
        ColorPrefsGetType=0x16BEAB0, ColorPrefsSetDefaults=0x16BDF20, ColorPrefsPostChange=0x16BD9C0,
        PostChangeDecl=0x2567318, RegisterColor=0x16BE940, RegisterColorInHolder=0x16BE1B0,
        HolderGroupsGrow=0x16BE080, HolderColorsGrow=0x16BDF80, HolderRemoveGroup=0x16BE540,
        RegisterBorder=0x1695A90, BorderCtor=0x1694EA0, AddBorderColor=0x1695130, AddBorderColor4=0x1695290,
        GetBorderSides=0x1695A50, BorderRegistry=0x330A8D0, HandlePtr=0x0B2BB90, SkinFind=0x1755BA0,
        DrawBorder=0x1695440)),
    # 27 November 2026: the same code and data as 19 November 2026, at other addresses (matched function by function)
    ('27 November 2026', dict(
        REPARENT=0x1A2F3B0, THUNK_REPARENT=0x1A2F3A0, THUNK_IN_PLACE=0x1A2F390, VT_REPARENT=0x2689390,
        VT_IN_PLACE=0x26894B0, FACTORY_REPARENT=0x1A30670, FACTORY_IN_PLACE=0x1A30630, REG=0x1A2FEF7,
        REG_IN_PLACE=0x1A2FFF7, REG_IN_PLACE_FACTORY=0x1A30019, KEY_REPARENT=0x1A2FFE3, KEY_IN_PLACE=0x1A300E3,
        CMD_IN_PLACE=0x1A307A0, CMD_REPARENT=0x1A307D0, BoneSelection=0x1A1B1D0, ListAddRef=0x15FF5A0,
        ListRelease=0x15FFC20, ListCount=0x15FFAE0, ListItem=0x15FFB10, BoneName=0x1A138E0, BoneLOD=0x1A13950,
        BoneParentName=0x1A139A0, FindBone=0x1A36860, BonePlacement=0x1A36950, BoneParent=0x1A36A50,
        SetBoneParent=0x1A13D30, SetBoneRelPlacement=0x1A13D50, BoneFromHandle=0x1A1D560, LODHandle=0x1A1D660,
        AskText=0x16B3E30, CStringFrom=0x0B26140, CStringFree=0x0B26320, IdentFromString=0x0B2B020,
        IdentText=0x0B2AEE0, UndoBegin=0x1600300, UndoCommit=0x1600470, UndoEnd=0x16003A0, SkeletonTree=0x1A2D810,
        SkeletonTreeReset=0x1A2D650, ConsoleInfo=0x0B204C0, ConsoleWarning=0x0B20E60, RegisterPrefSection=0x1676300,
        FindPrefSection=0x1675B50, PrefModules=0x3309800, ColorsStart=0x16BE6B0, ColorsCreate=0x16BE850,
        ColorsSet=0x16BE7F0, GuiColors=0x330D930, ColorPrefsType=0x330D950, ColorPrefsCtor=0x16BDB90,
        ColorPrefsVtbl=0x25684C8, ColorPrefsDtor=0x16BDD40, ColorPrefsGetType=0x16BEAB0,
        ColorPrefsSetDefaults=0x16BDF20, ColorPrefsPostChange=0x16BD9C0, PostChangeDecl=0x2568468,
        RegisterColor=0x16BE940, RegisterColorInHolder=0x16BE1B0, HolderGroupsGrow=0x16BE080,
        HolderColorsGrow=0x16BDF80, HolderRemoveGroup=0x16BE540, RegisterBorder=0x1696010, BorderCtor=0x1695420,
        AddBorderColor=0x16956B0, AddBorderColor4=0x1695810, GetBorderSides=0x1695FD0, BorderRegistry=0x330B8D0,
        HandlePtr=0x0B2C370, SkinFind=0x1755A60, DrawBorder=0x16959C0)),
]
# the editor functions and data the plugin uses, in the order of struct ExeBuild in the header
CALLED = ('REPARENT', 'BoneSelection', 'ListRelease', 'ListCount', 'ListItem', 'BoneName', 'BoneLOD', 'BoneParentName',
          'FindBone', 'BonePlacement', 'BoneParent', 'SetBoneParent', 'SetBoneRelPlacement', 'AskText', 'CStringFrom',
          'CStringFree', 'IdentFromString', 'IdentText', 'UndoBegin', 'UndoCommit', 'UndoEnd', 'SkeletonTree',
          'SkeletonTreeReset', 'ConsoleInfo', 'ConsoleWarning',
          'RegisterPrefSection', 'FindPrefSection', 'PrefModules', 'GuiColors', 'ColorPrefsVtbl', 'ColorPrefsSetDefaults',
          'RegisterColorInHolder', 'GetBorderSides', 'BorderRegistry')

# the places the border colours change: (name, address key, offset, original instruction)
HOOKS = [
    ('COLORS_SECTION', 'ColorsStart', 0x41, 'call RegisterPrefSection ("Skins/Custom/Colors", "EngineGUI")'),
    ('REGISTER_BORDER', 'RegisterBorder', 0, 'mov [rsp+8],rbx (first instruction)'),
    ('ADD_BORDER_COLOR', 'AddBorderColor', 0, 'mov [rsp+8],rbx (first instruction)'),
    ('ADD_BORDER_COLOR4', 'AddBorderColor4', 0, 'mov [rsp+8],rbx (first instruction)'),
    ('POST_CHANGE', 'ColorPrefsPostChange', 0, 'mov [rsp+10h],rdx (first instruction)'),
]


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
        self.secs = []
        for i in range(nsec):
            o = opt + osz + 40 * i
            name = d[o:o + 8].rstrip(b'\0').decode('latin1')
            vsz, va, rsz, raw = struct.unpack_from('<IIII', d, o + 8)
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

    def q(self, rva):
        return struct.unpack('<Q', self.read(rva, 8))[0]

    def u32(self, rva):
        return struct.unpack('<I', self.read(rva, 4))[0]

    def cstr(self, va):
        rva = va - self.image_base
        out = b''
        while self.read(rva, 1) != b'\0':
            out += self.read(rva, 1)
            rva += 1
        return out.decode('latin1')

    def rel_target(self, rva):
        """target of the call/jmp rel32 at rva (opcode e8/e9)"""
        assert self.read(rva, 1) in (b'\xe8', b'\xe9'), 'no call/jmp at %#x' % rva
        return rva + 5 + struct.unpack('<i', self.read(rva + 1, 4))[0]

    def lea_target(self, rva):
        """target of the rip-relative lea at rva (48/4c 8d xx disp32)"""
        b = self.read(rva, 7)
        assert b[0] in (0x48, 0x4c) and b[1] == 0x8d, 'no lea at %#x' % rva
        return rva + 7 + struct.unpack('<i', b[3:7])[0]


def fnv1a64(b):
    h = 0xcbf29ce484222325
    for c in b:
        h ^= c
        h = (h * 0x100000001b3) & 0xffffffffffffffff
    return h


def match(x, rva, pattern, A, what):
    """Checks the code at rva against pattern: hex bytes, '?' (any byte), '{Name}' or '{Name+off}' (a rel32/disp32 whose
    target is A[Name]+off, the instruction ending after it), '{Name:k}' (k more bytes of the instruction follow) or
    '{"text"}' (a disp32 that addresses that text). Returns the length matched."""
    pos = 0
    toks = re.findall(r'\{[^}]*\}|\?|[0-9a-fA-F]{2}|\S', pattern)
    for tok in toks:
        if tok == '?':
            pos += 1
            continue
        m = re.fullmatch(r'\{"([^"]*)"\}', tok)
        if m:
            d = struct.unpack('<i', x.read(rva + pos, 4))[0]
            t = rva + pos + 4 + d
            s = x.cstr(x.image_base + t)
            assert s == m.group(1), '%s: at %#x the text is %r, not %r' % (what, rva + pos, s, m.group(1))
            pos += 4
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


def no_branch_into(x, entry, length, what):
    """no rel8/rel32 jump or call in the function [entry, entry+length) lands on entry+1..entry+4 (the bytes a hook
    replaces); also scans the 128 bytes before it for rel8 jumps"""
    code = x.read(entry - 0x80, length + 0x80)
    for i in range(len(code) - 1):
        a = entry - 0x80 + i
        b = code[i]
        t = None
        if b == 0xEB or 0x70 <= b <= 0x7F:
            t = a + 2 + struct.unpack('<b', code[i + 1:i + 2])[0]
        elif b in (0xE8, 0xE9) and i + 5 <= len(code):
            t = a + 5 + struct.unpack('<i', code[i + 1:i + 5])[0]
        elif b == 0x0F and i + 6 <= len(code) and 0x80 <= code[i + 1] <= 0x8F:
            t = a + 6 + struct.unpack('<i', code[i + 2:i + 6])[0]
        assert t is None or not (entry < t < entry + 5), '%s: a branch at %#x lands inside the hooked bytes' % (what, a)


SLOT = 30                                # the slot the editor's tool activation runs (as for every CTool)


def analyse_reparent(x, A):
    """the assertions of what the plugin assumes about the two tools; returns (changes, regions)"""
    B = x.image_base
    REPARENT, THUNK_REPARENT, THUNK_IN_PLACE = A['REPARENT'], A['THUNK_REPARENT'], A['THUNK_IN_PLACE']
    VT_REPARENT, VT_IN_PLACE = A['VT_REPARENT'], A['VT_IN_PLACE']
    assert x.read(THUNK_REPARENT, 3) == b'\x33\xd2\xe9' and \
           x.rel_target(THUNK_REPARENT + 2) == REPARENT, 'Tool.SetBoneParent: xor edx,edx; jmp Reparent'
    assert x.read(THUNK_IN_PLACE, 5) == b'\xba\x01\x00\x00\x00' and x.rel_target(THUNK_IN_PLACE + 5) == REPARENT, \
           'Tool.SetBoneParentInPlace: mov edx,1; jmp Reparent'
    assert x.q(VT_REPARENT + 8 * SLOT) == B + THUNK_REPARENT and x.q(VT_IN_PLACE + 8 * SLOT) == B + THUNK_IN_PLACE
    # the factories registered for the two tools install those vtables
    FACTORY_REPARENT, FACTORY_IN_PLACE = A['FACTORY_REPARENT'], A['FACTORY_IN_PLACE']
    assert x.lea_target(FACTORY_REPARENT + 0x20) == VT_REPARENT and x.lea_target(FACTORY_IN_PLACE + 0x20) == VT_IN_PLACE
    # ...registered with these ids, and the shortcuts Shift+S and Shift+Alt+S (0x20000000 Shift, 0x40000000 Alt, 0x31 'S')
    REG = A['REG']
    assert x.cstr(B + x.lea_target(REG)) == 'Tool.SetBoneParent' and x.lea_target(REG + 0x22) == FACTORY_REPARENT
    assert x.cstr(B + x.lea_target(A['REG_IN_PLACE'])) == 'Tool.SetBoneParentInPlace' and \
           x.lea_target(A['REG_IN_PLACE_FACTORY']) == FACTORY_IN_PLACE
    assert A['REG_IN_PLACE'] - REG == 0x100 and A['REG_IN_PLACE_FACTORY'] - REG == 0x122
    assert x.u32(A['KEY_REPARENT']) == 0x20000031 and x.u32(A['KEY_IN_PLACE']) == 0x60000031
    # Reparent: the selection, the first bone only, the dialog, then "keep it in place" for that bone
    assert x.rel_target(REPARENT + 0x22) == A['BoneSelection'] and x.rel_target(REPARENT + 0x86) == A['ListItem']
    assert x.rel_target(REPARENT + 0x154) == A['AskText'] and x.rel_target(REPARENT + 0x191) == A['SetBoneParent']
    assert x.rel_target(REPARENT + 0x661) == A['SetBoneRelPlacement'] and x.rel_target(REPARENT + 0x677) == A['UndoCommit']

    changes = [(VT_REPARENT + 8 * SLOT, B + THUNK_REPARENT, 'Tool.SetBoneParent (Reparent, Shift+S): vtable slot 30'),
               (VT_IN_PLACE + 8 * SLOT, B + THUNK_IN_PLACE, 'Tool.SetBoneParentInPlace (Reparent in place, Shift+Alt+S): vtable slot 30')]
    assert len(set(c[0] >> 12 for c in changes)) == 1, 'both slots on one page'

    # (rva, length, what) - code and data the plugin relies on
    regions = [
        (REPARENT, 0x718, "the editor's Reparent (called for one selected bone, the model for several)"),
        (THUNK_IN_PLACE, 0x00A, 'Tool.SetBoneParentInPlace: Reparent(tool, 1)'),
        (THUNK_REPARENT, 0x007, 'Tool.SetBoneParent: Reparent(tool, 0)'),
        (FACTORY_IN_PLACE, 0x039, 'factory of Tool.SetBoneParentInPlace'),
        (FACTORY_REPARENT, 0x039, 'factory of Tool.SetBoneParent'),
        (REG, 0x200, 'registration of the two tools, their commands and shortcuts'),
        (A['CMD_IN_PLACE'], 0x024, 'command "Reparent in place": runs Tool.SetBoneParentInPlace'),
        (A['CMD_REPARENT'], 0x024, 'command "Reparent": runs Tool.SetBoneParent'),
        (A['BoneSelection'], 0x1C8, 'list of the selected bones (in the order of selecting)'),
        (A['ListAddRef'], 0x023, 'handle list: add reference'),
        (A['ListRelease'], 0x0FE, 'handle list: release'),
        (A['ListCount'], 0x029, 'handle list: count'),
        (A['ListItem'], 0x03A, 'handle list: item'),
        (A['BoneName'], 0x063, 'bone name'),
        (A['BoneLOD'], 0x04F, "bone's skeleton LOD"),
        (A['BoneParentName'], 0x064, "bone's parent name"),
        (A['FindBone'], 0x0EE, 'bone of a LOD by name'),
        (A['BonePlacement'], 0x0F6, "bone's placement in the model"),
        (A['BoneParent'], 0x0A8, "bone's parent bone"),
        (A['SetBoneParent'], 0x01E, 'set the parent name (undoable)'),
        (A['SetBoneRelPlacement'], 0x01E, 'set the placement relative to the parent (undoable)'),
        (A['BoneFromHandle'], 0x047, 'bone from its handle'),
        (A['LODHandle'], 0x02B, 'handle of a skeleton LOD'),
        (A['AskText'], 0x2E4, 'dialog asking for a text with hints'),
        (A['CStringFrom'], 0x01D, 'CString from text'),
        (A['CStringFree'], 0x022, 'CString destructor'),
        (A['IdentFromString'], 0x15C, 'IdentFromString'),
        (A['IdentText'], 0x015, 'text of an IDENT'),
        (A['UndoBegin'], 0x01A, 'undo scope begin'),
        (A['UndoCommit'], 0x10F, 'undo scope commit'),
        (A['UndoEnd'], 0x044, 'undo scope end'),
        (A['SkeletonTree'], 0x008, 'the skeleton tree view'),
        (A['SkeletonTreeReset'], 0x00A, 'the skeleton tree view: rebuild its list'),
        (A['ConsoleInfo'], 0x048, 'console message (info)'),
        (A['ConsoleWarning'], 0x048, 'console message (warning)'),
    ]
    # the two vtables, without the slots the plugin changes
    for vt, name in ((VT_REPARENT, 'Tool.SetBoneParent'), (VT_IN_PLACE, 'Tool.SetBoneParentInPlace')):
        regions.append((vt - 8, 8 + 8 * SLOT, 'vtable of %s (RTTI, slots 0..29)' % name))
        regions.append((vt + 8 * (SLOT + 1), 8 * 3, 'vtable of %s (slots 31..33)' % name))

    changed = set()
    for rva, orig, what in changes:
        changed.update(range(rva, rva + 8))
    for rva, n, what in regions:
        assert not changed.intersection(range(rva, rva + n)), 'region %#x+%#x overlaps a changed slot' % (rva, n)
    return changes, regions


def analyse_borders(x, A):
    """the assertions of what the plugin assumes about the preferences, the GUI colours and the borders;
    returns (hooks, regions)"""
    B = x.image_base
    # the GUI colours service registers its preference section: RegisterPrefSection(IDENT("Skins/Custom/Colors"),
    # "EngineGUI", create, set) - the plugin registers its own section right after, with the same create function
    S = A['ColorsStart']
    match(x, S, '4053 4883ec20 33d2 8d4a01 e8 ? ? ? ? 488bd8 4885c0 7445'
                '488d15 {"Skins/Custom/Colors"} 488d4c2430 e8 {IdentFromString}'
                '4c8d0d {ColorsSet} 4c8d05 {ColorsCreate} 488d15 {"EngineGUI"} 488b08 e8 {RegisterPrefSection}'
                '33d2 488bcb e8 ? ? ? ? 488bcb 4883c420 5b e9 ? ? ? ? 4883c420 5b c3', A, 'GUI colours service start')
    # create: a CGuiColorPreferences (0x20 bytes, the type at ColorPrefsType) by its constructor, which sets the vtable
    match(x, A['ColorsCreate'], '4883ec28 488b15 {ColorPrefsType} b920000000 e8 ? ? ? ? 4885c0 740c 488bc8 4883c428'
                                'e9 {ColorPrefsCtor} 4883c428 c3', A, 'GUI colours: create function')
    match(x, A['ColorPrefsCtor'], '4053 4883ec20 488bd9 e8 ? ? ? ? 488d05 {ColorPrefsVtbl} 488903'
                                  '48c7430800000000 48c7431000000000 c7431810000000', A, 'CGuiColorPreferences constructor')
    # set: the object becomes the GUI colours (GuiColors)
    match(x, A['ColorsSet'], '48895c2408 57 4883ec20 488b1d {GuiColors} 488bf9', A, 'GUI colours: set function')
    match(x, A['ColorsSet'] + 0x3F, '48893d {GuiColors}', A, 'GUI colours: set function stores the object')
    # the vtable: destructor, type, set defaults (no RTTI before it)
    vt = A['ColorPrefsVtbl']
    assert x.q(vt - 8) == 0xffffffffffffffff
    assert [x.q(vt + 8 * i) - B for i in range(3)] == [A['ColorPrefsDtor'], A['ColorPrefsGetType'], A['ColorPrefsSetDefaults']]
    match(x, A['ColorPrefsGetType'], '488b05 {ColorPrefsType} c3', A, 'CGuiColorPreferences: type')
    # set defaults: every colour gets its default (gc_colColor = gc_colDefault)
    match(x, A['ColorPrefsSetDefaults'], '48895c2408 4c635910 488bd9 4d85db 7e40', A, 'CGuiColorPreferences: set defaults')
    match(x, A['ColorPrefsSetDefaults'] + 0x39, '8b4c02f4 894c02f0', A, 'set defaults: colour = default')
    # mdPostChange: posts "Message.ColorShemeChanged"; it is the type's function 0x800 in its declaration
    P = A['ColorPrefsPostChange']
    match(x, P, '4889542410 4883ec28 488d15 {"Message.ColorShemeChanged"} 488d4c2438 e8 {IdentFromString}'
                '33c9 488b10 448d4101 e8 ? ? ? ? 4883c428 c3', A, 'CGuiColorPreferences::mdPostChange')
    assert x.q(A['PostChangeDecl']) == 0x800 and x.q(A['PostChangeDecl'] + 8) == B + P
    assert x.q(A['PostChangeDecl'] + 16) == B + A['ColorPrefsType']
    # RegisterColor(colour, group, value, version) runs RegisterColorInHolder(&GuiColors->holder, colour, group, value, version)
    match(x, A['RegisterColor'] + 0x7F, '4883c108 89742420 448bcd 4c8bc7 488bd3 e8 {RegisterColorInHolder}', A,
          'RegisterColor: the holder function')
    match(x, A['RegisterColor'] + 0x45, '488b0d {GuiColors} 4885c9', A, 'RegisterColor: the GUI colours')
    # RegisterColorInHolder: group 0 = "ColorGroup.Undefined"; a colour found in its group keeps its value (the default
    # is updated) unless its version is newer; a new one is added with value = default; active = 1
    H = A['RegisterColorInHolder']
    match(x, H + 0x29, '488d15 {"ColorGroup.Undefined"}', A, 'holder: group of colours without one')
    match(x, H + 0x150, '443b6918 7f06 4183fdff 7516', A, 'holder: version check')
    match(x, H + 0x15C, '8b8424a8000000 894110 894114 44896918 e9 ? ? ? ? 8b8424a8000000 894114', A,
          'holder: newer version sets the value, else only the default')
    match(x, H + 0x359, '48895908 44897110 44897914 44896918 c70101000000', A, 'holder: new colour (id, value, default, version, active)')
    assert x.rel_target(H + 0x26B) == A['HolderGroupsGrow'] and x.rel_target(H + 0x2F5) == A['HolderColorsGrow']
    assert x.rel_target(H + 0x20C) == A['HolderRemoveGroup']
    # the preferences: RegisterPrefSection loads the module "<folder><module>.prefs" when its first section is registered;
    # FindPrefSection(0, id) searches every module; the modules list is PrefModules
    R = A['RegisterPrefSection']
    match(x, R, '4053 55 4157 4883ec40 48833d {PrefModules:1} 00 498be9 4d8bf8 488bd9', A,
          'RegisterPrefSection(section, module, create, set): the modules list')
    F = A['FindPrefSection']
    match(x, F, '4053 4883ec20 488b05 {PrefModules} 488bda 4885c0 7534', A, 'FindPrefSection: start')
    match(x, F + 0x49, '48897c2438 4885c9 7440', A, 'FindPrefSection: module 0 = every module')
    # the borders: RegisterBorder(id) makes the border (four colour lists: left, top, right, bottom, 0x18 bytes each) and
    # returns them; AddBorderColor(sides, side, colour) and AddBorderColor4(sides, left, top, right, bottom) add lines
    match(x, A['RegisterBorder'], '48895c2408 57 4883ec20 488b15 ? ? ? ? 488bd9 b918000000 e8 ? ? ? ? 4885c0 740d 488bc8'
                                  'e8 {BorderCtor} 488bf8 eb02 33ff 48895f08 8b0d {BorderRegistry} e8 {HandlePtr}'
                                  '488bc8 488bd7 e8 ? ? ? ? 488b4710 488b5c2430 4883c420 5f c3', A, 'RegisterBorder')
    match(x, A['BorderCtor'] + 0x15, 'b960000000', A, 'border: the colour lists (0x60 bytes)')
    match(x, A['BorderCtor'] + 0x30, '488910 48895008 c7401010000000 48895018 48895020 c7402810000000 48895030 48895038'
                                     'c7404010000000 48895048 48895050 c7405810000000 48894310', A, 'border: four lists')
    match(x, A['AddBorderColor'], '48895c2408 57 4883ec20 418bf8 488bd9 4885c9 753b', A, 'AddBorderColor')
    match(x, A['AddBorderColor'] + 0x50, '85d2 753a 8b4108 8d4801 3b4b0c', A, 'AddBorderColor: side 0')
    match(x, A['AddBorderColor'] + 0x72, 'ff4308 8b4308 ffc8 4863c8 488b03 893c88', A, 'AddBorderColor: append')
    match(x, A['AddBorderColor4'], '48895c2408 48896c2410 4889742418 57 4883ec20 418be9 418bf0 8bfa 488bd9 4885c9 7535', A,
          'AddBorderColor4')
    match(x, A['GetBorderSides'], '4053 4883ec20 488bd9 8b0d {BorderRegistry} e8 {HandlePtr} 488bd3 488bc8 e8 {SkinFind}'
                                  '4885c0 740a 488b4010 4883c420 5b c3 4883c420 5b c3', A, 'GetBorderSides')
    match(x, A['SkinFind'], '4889542410 53 4883ec20 4885c9 744f', A, 'skin element by name: 0 handle -> code guard')
    # the border drawing reads the colour lists each time (lines with alpha 0 are skipped)
    match(x, A['DrawBorder'] + 0x25A, '4c636f08 4d85ed 0f8e', A, 'draw: lines of side 0')
    match(x, A['DrawBorder'] + 0x280, '488b07 448b0cb0 41f7c1000000ff 7665', A, 'draw: colour of a line, alpha 0 skipped')

    hooks = []
    for name, key, off, what in HOOKS:
        rva = A[key] + off
        orig = x.read(rva, 5)
        if off:
            assert orig[0] == 0xE8 and x.rel_target(rva) == A['RegisterPrefSection'], name
        else:
            assert orig in (bytes.fromhex('48895c2408'), bytes.fromhex('4889542410')), name
            no_branch_into(x, rva, 0x400, name)
        hooks.append((name, rva, orig, what))

    regions = [
        (S, 0x41, 'GUI colours service start (up to its section registration)'),
        (S + 0x46, 0x1D, 'GUI colours service start (after its section registration)'),
        (A['ColorsCreate'], 0x2B, 'GUI colours: create function (the editor creates the section object with it)'),
        (A['ColorsSet'], 0x51, 'GUI colours: set function (stores the object in GuiColors)'),
        (A['ColorPrefsCtor'], 0x7A, 'CGuiColorPreferences constructor (sets the vtable)'),
        (vt - 8, 0x20, 'CGuiColorPreferences vtable (destructor, type, set defaults)'),
        (A['ColorPrefsDtor'], 0x40, 'CGuiColorPreferences destructor'),
        (A['ColorPrefsGetType'], 0x08, 'CGuiColorPreferences type'),
        (A['ColorPrefsSetDefaults'], 0x57, 'CGuiColorPreferences: set defaults'),
        (P + 5, 0x28, 'CGuiColorPreferences::mdPostChange (after its first instruction)'),
        (A['PostChangeDecl'], 0x18, 'declaration of CGuiColorPreferences: its mdPostChange (0x800) and type'),
        (H, 0x384, 'RegisterColorInHolder'),
        (A['HolderGroupsGrow'], 0x121, 'colour holder: groups array grows'),
        (A['HolderColorsGrow'], 0xF1, 'colour holder: colours array grows'),
        (A['HolderRemoveGroup'], 0xD9, 'colour holder: removes a group'),
        (R, 0x248, 'RegisterPrefSection (loads "<folder><module>.prefs" for a new module)'),
        (F, 0xE7, 'FindPrefSection'),
        (A['RegisterBorder'] + 5, 0x56, 'RegisterBorder (after its first instruction)'),
        (A['BorderCtor'], 0x85, 'border constructor (its four colour lists)'),
        (A['AddBorderColor'] + 5, 0x14C, 'AddBorderColor (after its first instruction)'),
        (A['AddBorderColor4'] + 5, 0x12F, 'AddBorderColor4 (after its first instruction)'),
        (A['GetBorderSides'], 0x34, 'GetBorderSides'),
        (A['SkinFind'], 0x93, 'skin element by name'),
        (A['HandlePtr'], 0xCA, 'object of a handle'),
        (A['DrawBorder'], 0x52E, 'border drawing (reads the colour lists)'),
        (A['IdentFromString'], 0x15C, 'IdentFromString'),
        (A['IdentText'], 0x015, 'text of an IDENT'),
    ]
    changed = set()
    for name, rva, orig, what in hooks:
        changed.update(range(rva, rva + 5))
    for rva, n, what in regions:
        assert not changed.intersection(range(rva, rva + n)), 'region %#x+%#x overlaps a hooked place' % (rva, n)
    # data the plugin reads: in .data / .bss
    for key in ('PrefModules', 'GuiColors', 'BorderRegistry', 'ColorPrefsType'):
        assert x.section(A[key]) == '.data', '%s: %s' % (key, x.section(A[key]))
    return hooks, regions


def main():
    paths, out_path = sys.argv[1:-1], sys.argv[-1]
    assert len(paths) == len(BUILDS), 'one exe per build: %s' % ', '.join(b for b, a in BUILDS)
    lines = ['/* Generated by gen_expect.py from Sam2017_SeriousEditor.exe of each supported build - do not edit. */',
             'typedef struct VerifyRegion { unsigned int rva, len; unsigned long long hash; } VerifyRegion;',
             'typedef struct Slot { unsigned int rva; unsigned long long orig; } Slot;',
             'typedef struct Hook { unsigned int rva; unsigned char orig[5]; } Hook;',
             '#define NUM_SLOTS 2',
             '#define NUM_HOOKS %d' % len(HOOKS)]
    for i, (name, key, off, what) in enumerate(HOOKS):
        lines.append('#define HOOK_%s %d   /* %s+%#x: %s */' % (name, i, key, off, what))
    lines.append('')
    entries = []
    for k, ((date, A), path) in enumerate(zip(BUILDS, paths)):
        x = Exe(path)
        changes, regions = analyse_reparent(x, A)
        hooks, bregions = analyse_borders(x, A)
        tag = date.split()[-1]
        if any(e[1] == tag for e in entries):          # a second build of that year: 2026_27Nov
            tag += '_%s%s' % (date.split()[0], date.split()[1][:3])
        lines.append('/* build of %s (Sam2017_SeriousEditor.exe) */' % date)
        lines.append('/* skeleton editor Reparent: the code and data it relies on */')
        lines.append('static const VerifyRegion g_verify%s[] = {' % tag)
        for rva, n, what in regions:
            lines.append('    { 0x%07X, 0x%03X, 0x%016XULL }, /* %s */' % (rva, n, fnv1a64(x.read(rva, n)), what))
        lines.append('};')
        lines.append('/* the vtable slots it changes, with their original values */')
        lines.append('static const Slot g_slots%s[NUM_SLOTS] = {' % tag)
        for rva, orig, what in changes:
            lines.append('    { 0x%07X, 0x%XULL }, /* %s */' % (rva, orig, what))
        lines.append('};')
        lines.append('/* border colours: the code and data they rely on */')
        lines.append('static const VerifyRegion g_verifyBorders%s[] = {' % tag)
        for rva, n, what in bregions:
            lines.append('    { 0x%07X, 0x%03X, 0x%016XULL }, /* %s */' % (rva, n, fnv1a64(x.read(rva, n)), what))
        lines.append('};')
        lines.append('/* the places they change, with their original bytes */')
        lines.append('static const Hook g_hooks%s[NUM_HOOKS] = {' % tag)
        for name, rva, orig, what in hooks:
            lines.append('    { 0x%07X, { %s } }, /* %s: %s */' % (rva, ', '.join('0x%02X' % c for c in orig), name, what))
        lines.append('};')
        lines.append('')
        entries.append((date, tag, x, A, len(regions), len(bregions)))
    lines.append('/* the supported builds: identity, the tables above and the RVAs of the editor functions and data it uses */')
    lines.append('typedef struct ExeBuild {')
    lines.append('    const wchar_t *date;')
    lines.append('    unsigned int timeDateStamp, sizeOfImage, checkSum;')
    lines.append('    unsigned long long imageBase;')
    lines.append('    const VerifyRegion *verify; unsigned int numVerify;')
    lines.append('    const Slot *slots;')
    lines.append('    const VerifyRegion *verifyBorders; unsigned int numVerifyBorders;')
    lines.append('    const Hook *hooks;')
    names = ['rva%s' % ('Reparent' if c == 'REPARENT' else c) for c in CALLED]
    for i in range(0, len(names), 8):
        lines.append('    unsigned int %s;' % ', '.join(names[i:i + 8]))
    lines.append('} ExeBuild;')
    lines.append('static const ExeBuild g_builds[] = {')
    for date, tag, x, A, nreg, nbreg in entries:
        lines.append('    { L"%s", 0x%08Xu, 0x%08Xu, 0x%08Xu, 0x%XULL, g_verify%s, %d, g_slots%s, g_verifyBorders%s, %d, g_hooks%s,' % (
            date, x.ts, x.size_of_image, x.checksum, x.image_base, tag, nreg, tag, tag, nbreg, tag))
        rv = ['0x%07X' % A[c] for c in CALLED]
        for i in range(0, len(rv), 8):
            lines.append('      ' + ', '.join(rv[i:i + 8]) + (',' if i + 8 < len(rv) else ' },'))
    lines.append('};')
    lines.append('#define NUM_BUILDS %d' % len(entries))
    open(out_path, 'w').write('\n'.join(lines) + '\n')
    print('%d builds; reparent: %s regions, 2 slots; border colours: %s regions, %d hooks' % (
        len(entries), '/'.join(str(e[4]) for e in entries), '/'.join(str(e[5]) for e in entries), len(HOOKS)))


if __name__ == '__main__':
    main()
