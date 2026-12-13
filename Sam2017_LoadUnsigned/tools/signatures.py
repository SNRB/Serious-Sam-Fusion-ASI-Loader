"""The patch sites of Sam2017_LoadUnsigned.asi, as byte signatures.
Mirror of src/patches.inc. WC = wildcard (any byte).

Each entry: name -> dict(sig, off, length, kind, scope).
  kind:  'main'  test r15d,r15d; jne rel32 -> jmp rel32 (same target) + NOPs
         'flip'  je/jbe rel8 (74/76 xx)    -> jmp rel8 (EB xx), same target
         'nop'   overwrite <length> bytes with 0x90
  scope: subset of {'editor','game'}
"""
WC = None

PATCHES = {
 "stream credential check": dict(
    sig=[0x41,0xBF,0x01,0x00,0x00,0x00, 0x44,0x39,0x67,0x38, 0x0F,0x84,WC,WC,WC,WC,
         0x45,0x85,0xFF, 0x0F,0x85,WC,WC,WC,WC, 0x44,0x39,0x67,0x70, 0x75],
    off=16, length=9, kind='main', scope={'editor','game'}),
 "signature-context gate": dict(
    sig=[0x83,0xC0,0xFE, 0x83,0xF8,0x02, 0x76,WC],
    off=6, length=2, kind='flip', scope={'editor','game'}),
 "licensed-resource gate": dict(
    sig=[0x85,0xC0, 0x74,0x11, 0x48,0x8D,0x0D,WC,WC,WC,WC, 0xE8,WC,WC,WC,WC, 0xE9,0x05,0x01,0x00,0x00],
    off=2, length=2, kind='flip', scope={'editor'}),
}

def scan(pe, sig):
    """Return list of VAs in .text where sig (list; None=wildcard) matches."""
    s = pe.sec('.text'); start, end = s[3], s[3] + s[4]; data = pe.data
    fixed = [(i, b) for i, b in enumerate(sig) if b is not None]
    f0, fb = fixed[0]; raw = bytes(data[start:end]); out = []
    j = raw.find(bytes([fb]))
    while j >= 0:
        pos = start + j - f0
        if start <= pos and pos + len(sig) <= end and all(data[pos + k] == b for k, b in fixed):
            out.append(pe.imagebase + pe.off2rva(pos))
        j = raw.find(bytes([fb]), j + 1)
    return out

def module_scope(exe_name):
    n = exe_name.lower()
    if 'seriouseditor' in n: return 'editor'
    if 'unrestricted'  in n: return 'game'
    return None
