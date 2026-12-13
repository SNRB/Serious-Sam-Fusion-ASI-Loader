#!/usr/bin/env python3
"""The analysis of the six programs Sam2017_SS4Vehicles.asi was made from: Sam2017_SeriousEditor.exe and
Sam2017_Unrestricted.exe of 7 June 2019, of 19 November 2026 and of 27 November 2026. tools/gen_sigs.py runs it and
makes from it src/places.h, with which the plugin finds all of this in the program it is loaded into (it does not know
builds); run directly, it writes test/exe_expect.h, what each build has, which the tests check the plugin against.

Everything the plugin uses of a program is found here in that program itself, starting from its metadata (the
declaration records of its classes: sizes, member offsets, the functions of each class) and following its code
from there, so the same rules give the addresses of all six builds:
  - engine functions (allocation, resources, Ptr<> references, type checks, handles, the simulation step, motion
    handlers), each found inside a known function of the vehicle or tank code and checked by the instructions
    around it;
  - the call the plugin redirects (the registration of the vehicle engine declarations, in the game module's
    registration of all its declarations);
  - the offsets of the members it reads or writes (by class and member name);
  - the interface the vehicle entity uses with its components (which virtual function of a behavior, a part, the
    propulsion and the steering it calls, and from where): every call the plugin's classes answer is checked in
    the entity's own code, so a build whose vehicle entity talks to its components differently is not supported;
  - hashes of the start of every engine function the plugin calls, checked again by the plugin when it starts.
The disassembly comes from llvm-objdump (LLVM 18).

Usage: gen_expect.py <editor 7 June 2019> <editor 19 November 2026> <editor 27 November 2026>
                     <game 7 June 2019> <game 19 November 2026> <game 27 November 2026> <out.h>
"""
import sys, struct, re, subprocess, functools

EDITOR, GAME = 'Sam2017_SeriousEditor.exe', 'Sam2017_Unrestricted.exe'
BUILDS = [('7 June 2019', EDITOR), ('19 November 2026', EDITOR), ('27 November 2026', EDITOR),
          ('7 June 2019', GAME), ('19 November 2026', GAME), ('27 November 2026', GAME)]
SECURITY_COOKIE_DEFAULT = 0x2B992DDFA232


# ----------------------------------------------------------------------------------------------------------------
# PE file
# ----------------------------------------------------------------------------------------------------------------

class Exe:
    def __init__(self, path):
        self.path = path
        d = self.d = open(path, 'rb').read()
        e = struct.unpack_from('<I', d, 0x3c)[0]
        nsec = struct.unpack_from('<H', d, e + 6)[0]
        self.ts = struct.unpack_from('<I', d, e + 8)[0]
        opt = e + 24
        osz = struct.unpack_from('<H', d, e + 20)[0]
        self.base = struct.unpack_from('<Q', d, opt + 24)[0]
        self.size_of_image = struct.unpack_from('<I', d, opt + 56)[0]
        self.checksum = struct.unpack_from('<I', d, opt + 64)[0]
        self.load_config = struct.unpack_from('<I', d, opt + 112 + 8 * 10)[0]
        self.secs = []
        for i in range(nsec):
            o = opt + osz + 40 * i
            vsz, va, rsz, raw = struct.unpack_from('<IIII', d, o + 8)
            name = d[o:o + 8].rstrip(b'\0').decode()
            self.secs.append((va, vsz, raw, rsz, name))

    def off(self, va):
        rva = va - self.base
        for sva, vsz, raw, rsz, name in self.secs:
            if sva <= rva < sva + rsz:
                return raw + rva - sva
        return None

    def section(self, va):
        rva = va - self.base
        for sva, vsz, raw, rsz, name in self.secs:
            if sva <= rva < sva + max(vsz, rsz):
                return name
        return None

    def read(self, va, n):
        o = self.off(va)
        if o is None:
            raise ValueError('%#x not in the file' % va)
        return self.d[o:o + n]

    def u32(self, va): return struct.unpack('<I', self.read(va, 4))[0]
    def u64(self, va): return struct.unpack('<Q', self.read(va, 8))[0]
    def f32(self, va): return struct.unpack('<f', self.read(va, 4))[0]

    def cstr(self, va, maxlen=256):
        o = self.off(va)
        if o is None:
            return None
        e = self.d.find(b'\0', o, o + maxlen)
        if e < 0:
            return None
        try:
            return self.d[o:e].decode('ascii')
        except UnicodeDecodeError:
            return None

    def sec_data(self, name):
        for va, vsz, raw, rsz, n in self.secs:
            if n == name:
                return self.base + va, self.d[raw:raw + rsz]
        raise KeyError(name)


def fnv1a64(b):
    h = 0xcbf29ce484222325
    for c in b:
        h ^= c
        h = (h * 0x100000001b3) & 0xffffffffffffffff
    return h


# ----------------------------------------------------------------------------------------------------------------
# Disassembly (llvm-objdump)
# ----------------------------------------------------------------------------------------------------------------

@functools.lru_cache(maxsize=None)
def _dis(path, start, stop):
    out = subprocess.run(['llvm-objdump', '-d', '-M', 'intel', '--no-show-raw-insn', '--start-address=%#x' % start,
                          '--stop-address=%#x' % stop, path], capture_output=True, text=True, check=True).stdout
    lines = []
    for l in out.split('\n'):
        m = re.match(r'\s*([0-9a-f]+):\s+(.*)$', l)
        if not m:
            continue
        t = re.sub(r'\s*<[^>]*>', '', m.group(2)).strip()
        t = re.sub(r'\s+', ' ', t)
        lines.append((int(m.group(1), 16), t))
    return tuple(lines)


def function(x, va, maxlen=0x1800):
    """The instructions of the function at va: up to the last ret / tail jmp before int3 padding, following no
    branch (enough for the plain functions used here)."""
    lines = _dis(x.path, va, va + maxlen)
    out = []
    for i, (a, t) in enumerate(lines):
        if t == 'int3' and out and (out[-1][1] == 'ret' or out[-1][1].startswith('jmp ')):
            break
        out.append((a, t))
    return out


def target(t):
    """branch target / rip-relative address of an instruction text (llvm-objdump gives it as '# 0x...' or directly)"""
    m = re.search(r'# 0x([0-9a-f]+)', t)
    if m:
        return int(m.group(1), 16)
    m = re.match(r'(?:call|jmp|j[a-z]+) 0x([0-9a-f]+)$', t)
    if m:
        return int(m.group(1), 16)
    return None


def find(lines, *pats, start=0, gap=40, what=''):
    """The positions of instructions matching pats in order, each within gap instructions of the previous one.
    A pattern is a regex for the instruction text. Returns the list of (index, match)."""
    for i in range(start, len(lines)):
        res = []
        j = i
        ok = True
        for k, p in enumerate(pats):
            limit = (j + 1) if k == 0 else min(len(lines), j + gap + 1)
            hit = None
            for jj in range(j, limit):
                m = re.search(p, lines[jj][1])
                if m:
                    hit = (jj, m)
                    break
            if hit is None:
                ok = False
                break
            res.append(hit)
            j = hit[0] + 1
        if ok:
            return res
    raise AssertionError('%s: pattern not found: %s' % (what, ' / '.join(pats)))


def calls(lines):
    return [target(t) for a, t in lines if t.startswith('call 0x')]


# ----------------------------------------------------------------------------------------------------------------
# Metadata: the declaration records
# ----------------------------------------------------------------------------------------------------------------

class Klass:
    pass


class Meta:
    """The class records (kind 5) of an exe by name; each with size, flags, base, members (code name -> offset,
    type name), metadata functions (flag -> address) and type slot."""
    def __init__(self, x):
        self.x = x
        self.classes = {}
        self.types = {}        # name -> list of (record address, kind)
        self.tables = []       # (first record address, [record addresses]) runs of one table
        self._scan()

    def _scan(self):
        x = self.x
        heads = []
        for name in ('.rdata', '.data'):
            base, data = x.sec_data(name)
            n = len(data) // 8
            q = struct.unpack_from('<%dQ' % n, data)
            for i in range(n - 4):
                if q[i] != 1 or not (1 <= q[i + 1] <= 14) or q[i + 2] > 100000:
                    continue
                s = x.cstr(q[i + 3], 200)
                if not s or not re.fullmatch(r'[A-Za-z_][A-Za-z0-9_<>:, *\[\]&]*', s):
                    continue
                heads.append((base + 8 * i, q[i + 1], q[i + 2], s))
        heads.sort()
        cur = None
        for at, kind, idx, name in heads:
            if cur is None or idx == 0 or idx <= cur[-1][2] or at - cur[-1][0] > 0x40000:
                cur = []
                self.tables.append(cur)
            cur.append((at, kind, idx, name))
            self.types.setdefault(name, []).append((at, kind))
        self.tab_of = {}
        for t in self.tables:
            for h in t:
                self.tab_of[h[0]] = t

    # record reader
    def _klass(self, at):
        x = self.x
        c = [at + 8]

        def q():
            v = x.u64(c[0]); c[0] += 8; return v

        def d():
            v = x.u32(c[0]); c[0] += 8; return v

        def s():
            v = q()
            return x.cstr(v) if v else None

        def tref():
            mode = d()
            if mode == 1:
                return ('name', s())
            return ('index', d())

        def attrs():
            return [(s(), s()) for i in range(d())]
        r = Klass()
        r.at = at
        r.kind = q(); r.idx = q(); r.name = s(); r.maxid = d(); r.size = d(); r.flags = d(); q()
        r.base = tref(); r.display = s(); r.desc = s()
        r.members = {}
        r.member_list = []
        for i in range(d()):
            ty = tref(); mid = d(); disp = s(); code = s(); s(); s(); off = d(); fl = d(); d(); d(); attrs()
            r.members[code] = (off, ty)
            r.member_list.append((code, off, ty, fl))
        [tref() for i in range(d())]
        r.attrs = attrs()
        r.funcs = {}
        for i in range(d()):
            f = d()
            r.funcs[f] = q()
        r.slot = q()
        return r

    def index_map(self, at):
        """index -> type name for the table of the record at 'at': the records before it back to the table's
        first record (index 0)"""
        import bisect
        if not hasattr(self, '_heads'):
            self._heads = sorted(h for t in self.tables for h in t)
            self._addrs = [h[0] for h in self._heads]
        i = bisect.bisect_left(self._addrs, at)
        imap = {}
        j = i
        while j >= 0:
            a, k, idx, n = self._heads[j]
            imap.setdefault(idx, n)
            if idx == 0:
                break
            j -= 1
        return imap

    def klass(self, name):
        if name in self.classes:
            return self.classes[name]
        for at, kind in self.types.get(name, []):
            if kind == 5:
                r = self._klass(at)
                imap = self.index_map(at)
                r.basename = r.base[1] if r.base[0] == 'name' else imap.get(r.base[1])
                for code, (off, ty) in list(r.members.items()):
                    tn = ty[1] if ty[0] == 'name' else imap.get(ty[1], '#%d' % ty[1])
                    r.members[code] = (off, tn)
                self.classes[name] = r
                return r
        raise KeyError('class %s not declared' % name)

    def off(self, cls, member):
        """offset of member in cls, looking through the base classes"""
        c = cls
        while c:
            r = self.klass(c)
            if member in r.members:
                return r.members[member][0]
            c = r.basename
        raise KeyError('%s::%s' % (cls, member))

    def mtype(self, cls, member):
        c = cls
        while c:
            r = self.klass(c)
            if member in r.members:
                return r.members[member][1]
            c = r.basename
        raise KeyError('%s::%s' % (cls, member))

    def table_start(self, cls):
        at = [a for a, k in self.types[cls] if k == 5][0]
        return self.tab_of[at][0][0]

    def symbol(self, name):
        """the value of the symbol record {2, name, ...} for name"""
        x = self.x
        refs = []
        for secname in ('.rdata', '.data'):
            base, data = x.sec_data(secname)
            n = len(data) // 8
            q = struct.unpack_from('<%dQ' % n, data)
            for i in range(n - 4):
                if q[i] == 2 and x.section(q[i + 1]) == '.rdata' and x.cstr(q[i + 1]) == name:
                    refs.append(q[i + 3])
        assert len(refs) == 1, 'symbol %s: %d records' % (name, len(refs))
        return refs[0]


# ----------------------------------------------------------------------------------------------------------------
# Finding things in the code
# ----------------------------------------------------------------------------------------------------------------

def construct_body(x, M, cls):
    """the function that constructs cls in place: the metadata construct function, or the constructor it jumps to"""
    c = M.klass(cls).funcs[0x200000]
    L = function(x, c, 0x60)
    if re.fullmatch(r'mov rcx, qword ptr \[rcx \+ 0x8\]', L[0][1]) and L[1][1] == 'test rcx, rcx' and L[2][1].startswith('jne '):
        return target(L[2][1])
    return c


def vtable_of(x, M, cls):
    """the vtable the constructor of cls stores (the first one after its base class constructor call)"""
    f = construct_body(x, M, cls)
    L = function(x, f, 0x200)
    seen_call = False
    first = None
    for i, (a, t) in enumerate(L):
        if t.startswith('call 0x'):
            seen_call = True
        m = re.fullmatch(r'lea (r\w+), \[rip \+ 0x[0-9a-f]+\] # 0x([0-9a-f]+)', t)
        if m and x.section(int(m.group(2), 16)) == '.rdata':
            # stored into the object right after
            for a2, t2 in L[i + 1:i + 4]:
                if re.fullmatch(r'mov qword ptr \[r\w+\], %s' % m.group(1), t2):
                    v = int(m.group(2), 16)
                    if seen_call:
                        return v
                    if first is None:
                        first = v
    assert first is not None, 'vtable of %s' % cls
    return first


def enum_values(M, name):
    """the values of an enumeration record {1, 1, index, name, 0, 4, 0, 0, flags?, count, (value, name, display)*}"""
    x = M.x
    for at, kind in M.types.get(name, []):
        if kind == 1:
            n = x.u64(at + 8 * 9)
            return {x.cstr(x.u64(at + 8 * (10 + 3 * i + 1))): x.u64(at + 8 * (10 + 3 * i)) for i in range(n)}
    raise KeyError(name)


def vslot(x, vt, i):
    return x.u64(vt + 8 * i)


def init_of_table(x, table, what):
    """the static registration function 'sub rsp,28h; lea rcx,[table]; call RegisterDeclarations; add rsp,28h; ret'
    of a declaration table: (its address, RegisterDeclarations)"""
    base, text = x.sec_data('.text')
    hits = []
    for m in re.finditer(rb'\x48\x83\xec\x28\x48\x8d\x0d(....)\xe8(....)\x48\x83\xc4\x28\xc3', text, re.S):
        at = base + m.start()
        lea_end = at + 11
        if lea_end + struct.unpack('<i', m.group(1))[0] == table:
            call_end = at + 16
            hits.append((at, call_end + struct.unpack('<i', m.group(2))[0]))
    assert len(hits) == 1, '%s: %d registration functions' % (what, len(hits))
    return hits[0]


def call_sites(x, fn):
    """every 'call rel32' to fn in .text"""
    base, text = x.sec_data('.text')
    out = []
    i = text.find(b'\xe8')
    while i >= 0:
        if i + 5 <= len(text):
            rel = struct.unpack_from('<i', text, i + 1)[0]
            if base + i + 5 + rel == fn:
                out.append(base + i)
        i = text.find(b'\xe8', i + 1)
    return out


def static_array_layout(x):
    """CStaticArray<T> is {count, then the elements' pointer at +8}: the program's own reader of binary metadata
    ('STAR' "StaticArray") adds +8 of the array to get an element's address."""
    base, rdata = x.sec_data('.rdata')
    o = rdata.find(b'StaticArray\0')
    while o >= 0 and rdata[o - 1:o] not in (b'\0',):
        o = rdata.find(b'StaticArray\0', o + 1)
    assert o > 0, 'StaticArray name'
    sva = base + o
    tbase, text = x.sec_data('.text')
    sites = []
    for m in re.finditer(rb'[\x48\x4c]\x8d[\x05\x0d\x15\x1d\x25\x2d\x35\x3d]', text):
        i = m.start()
        if tbase + i + 7 + struct.unpack_from('<i', text, i + 3)[0] == sva:
            sites.append(tbase + i)
    ok = 0
    for a in sites:
        L = _dis(x.path, a, a + 0x200)
        for va, t in L[:90]:
            if re.fullmatch(r'add r\w+, qword ptr \[r\w+ \+ 0x8\]', t):
                ok += 1
                break
    assert ok >= 1, 'CStaticArray layout: no reader of StaticArray adds +8 (%d sites)' % len(sites)


def analyse(x, M, editor):
    A = {}
    B = x.base
    # identity: the /GS cookie of the load configuration still has its default in the file
    cookie = x.u64(B + x.load_config + 0x58)
    assert x.u64(cookie) == SECURITY_COOKIE_DEFAULT, 'security cookie'
    A['SECURITY_COOKIE'] = cookie

    # --- registration of the declarations ---
    t_ent = M.table_start('CVehicleEntity')
    init_ent, rd = init_of_table(x, t_ent, 'vehicle entity table')
    A['RegisterDeclarations'] = rd
    t_eng = M.table_start('CVehicleEngineProperties')
    init_eng, rd2 = init_of_table(x, t_eng, 'vehicle engine table')
    assert rd2 == rd
    sites = call_sites(x, init_eng)
    assert len(sites) == 1, 'calls of the engine table registration: %d' % len(sites)
    A['SITE_DECLARATIONS'] = sites[0]
    A['SITE_DECLARATIONS_TARGET'] = init_eng
    # the site is in the game module's registration of all its declarations: it also registers the entity table
    assert len(call_sites(x, init_ent)) == 1

    # --- memory, from the tank behavior params (a vehicle behavior params class) ---
    tp = M.klass('CTankBehaviorParams')
    L = function(x, tp.funcs[1], 0x100)
    (i1, m1), (i2, m2) = find(L, r'^mov ecx, 0x%x$' % tp.size, r'^call 0x', what='tank params new')
    A['Alloc'] = target(L[i2][1])
    ctor = construct_body(x, M, 'CTankBehaviorParams')
    L = function(x, ctor, 0x100)
    A['ResourceCtor'] = calls(L)[0]
    # array new: the call in the count >= 0 path of new
    L = function(x, tp.funcs[1], 0x100)
    arr = [target(t) for a, t in L if t.startswith('call 0x')]
    # [Alloc, ctor, (valueref), arraynew, (valueref)] in some order: the array function is the one that is not Alloc,
    # not the ctor and allocates with three arguments
    A['AllocArray'] = None
    for f in arr:
        if f in (A['Alloc'], ctor):
            continue
        F = function(x, f, 0x200)
        if any(re.fullmatch(r'call 0x%x' % A['ResourceCtor'], t) for a, t in F):
            A['AllocArray'] = calls(F)[0]
            break
    assert A['AllocArray'], 'array allocation'
    # free / untrack / array count: the delete of a plain struct (CGearInfo)
    gd = M.klass('CGearInfo').funcs[2]
    L = function(x, gd, 0x80)
    (a1, _), (a2, _), (a3, _), (a4, _) = find(L, r'^call 0x', r'^jmp 0x', r'^call 0x', r'^jmp 0x', what='CGearInfo delete')
    A['Untrack'], A['Free'], A['ArrayCount'] = target(L[a1][1]), target(L[a2][1]), target(L[a3][1])
    assert target(L[a4][1]) == A['Free']
    # resource destructor, vtable, Ptr<> release: the tank params destructor (vtable slot 1)
    vt_tp = vtable_of(x, M, 'CTankBehaviorParams')
    A['VT_TankParams'] = vt_tp
    L = function(x, vslot(x, vt_tp, 1), 0x100)
    (r1, _), (r2, mv), (r3, _) = find(L, r'^call 0x', r'^lea rax, \[rip \+ 0x[0-9a-f]+\] # 0x([0-9a-f]+)$', r'^call 0x',
                                     what='tank params dtor')
    A['PtrRelease'] = target(L[r1][1])
    A['ResourceDtor'] = target(L[r3][1])
    # CResource's own vtable and the empty IDENT: from its constructor
    L = function(x, A['ResourceCtor'], 0x80)
    (c1, _), (c2, mv), (c3, _), (c4, mi) = find(L, r'^call 0x', r'^lea rax, \[rip \+ 0x[0-9a-f]+\] # 0x([0-9a-f]+)$',
                                               r'^mov qword ptr \[rbx\], rax$',
                                               r'^mov rax, qword ptr \[rip \+ 0x[0-9a-f]+\] # 0x([0-9a-f]+)$',
                                               what='resource ctor')
    A['ResourceVtbl'] = int(mv.group(1), 16)
    A['IdentEmpty'] = int(mi.group(1), 16)
    assert x.section(A['IdentEmpty']) in ('.rdata', '.data')
    # the resource destructor sets that vtable again
    L = function(x, A['ResourceDtor'], 0x80)
    find(L, r'^lea rax, \[rip \+ 0x[0-9a-f]+\] # 0x%x$' % A['ResourceVtbl'], what='resource dtor')
    # CResource has 19 virtual functions (0..18): the tank params keep slots 2..18 (it adds the factory, slot 19)
    for i in range(2, 19):
        assert vslot(x, vt_tp, i) == vslot(x, A['ResourceVtbl'], i), 'tank params slot %d is not CResource\'s' % i

    # --- the vehicle entity and the interface it uses with its components ---
    vt_ve = vtable_of(x, M, 'CVehicleEntity')
    A['VT_VehicleEntity'] = vt_ve
    offs = {k: M.off('CVehicleEntity', m) for k, m in (('parts', 'en_apvpParts'), ('propulsion', 'en_pvpPropulsion'),
                                                       ('steering', 'en_pvsSteering'), ('behaviors', 'en_avbBehaviors'))}
    for slot, sig in ENTITY_PROTOCOL.items():
        got = component_calls(x, vslot(x, vt_ve, slot), offs)
        assert got[:len(sig)] == sig, 'vehicle entity slot %d calls %s, expected %s' % (slot, got, sig)
    # helpers called from the entity: the speed multiplier (behaviors slot 15, from slot 352) and the parts check
    # (parts slot 12, from the step, slot 61)
    A['EntityHelpers'] = {}
    for slot, sig in ENTITY_HELPERS.items():
        L = function(x, vslot(x, vt_ve, slot), 0x400)
        found = False
        for f in calls(L):
            if f and x.section(f) == '.text' and component_calls(x, f, offs) == sig:
                found = True
                A['EntityHelpers'][slot] = f
        assert found, 'vehicle entity slot %d: no helper calling %s' % (slot, sig)
    # the initialization (slot 33): parts created by their properties (props vt 2), owner at +8, part vt 2 with the
    # properties; propulsion, steering and each behavior created by their params (params vt 19), owner at +8,
    # params at +0x10 (a Ptr<> reference), then vt 2
    L = function(x, vslot(x, vt_ve, 33), 0x600)
    pp = M.off('CVehicleParams', 'vp_apvppVehicleParts')
    find(L, r'^mov rax, qword ptr \[r13 \+ 0x%x\]$' % pp, r'^call qword ptr \[rax \+ 0x10\]$',
         r'^mov qword ptr \[r14 \+ 0x8\], rbx$', r'^call qword ptr \[rax \+ 0x10\]$', what='parts setup')
    (h1, _), (h2, _), (h3, _), (h4, _), (h5, _) = find(
        L, r'^mov rsi, qword ptr \[r13 \+ 0x%x\]$' % M.off('CVehicleParams', 'vp_pvppPropulsionParams'),
        r'^call qword ptr \[rax \+ 0x98\]$', r'^mov qword ptr \[rax \+ 0x8\], rbx$', r'^call 0x', r'^call 0x',
        what='propulsion setup')
    A['PtrAddRef'] = target(L[h4][1])
    assert target(L[h5][1]) == A['PtrRelease']
    find(L, r'^mov rsi, qword ptr \[r13 \+ 0x%x\]$' % M.off('CVehicleParams', 'vp_pvspSteeringParams'),
         r'^call qword ptr \[rax \+ 0x98\]$', r'^mov qword ptr \[rax \+ 0x8\], rbx$', r'^call 0x%x$' % A['PtrAddRef'],
         r'^mov qword ptr \[rdi \+ 0x10\], rsi$', r'^call 0x%x$' % A['PtrRelease'], r'^call qword ptr \[rax \+ 0x10\]$',
         what='steering setup')
    find(L, r'^movsxd r12, dword ptr \[r13 \+ 0x%x\]$' % (M.off('CVehicleParams', 'vp_apvbpVehicleBehaviorsParams') + 8),
         r'^call qword ptr \[rax \+ 0x98\]$', r'^mov qword ptr \[r15 \+ 0x8\], rbx$', r'^call 0x%x$' % A['PtrAddRef'],
         r'^mov qword ptr \[r15 \+ 0x10\], r14$', r'^call qword ptr \[rax \+ 0x10\]$', what='behaviors setup')
    # deletion of components (slot 37): GetType (vt 0), Untrack, vt 1 (flag 0), Free
    L = function(x, vslot(x, vt_ve, 37), 0x400)
    find(L, r'^call qword ptr \[rax\]$', r'^call 0x%x$' % A['Untrack'], r'^xor edx, edx$',
         r'^call qword ptr \[rax \+ 0x8\]$', r'^call 0x%x$' % A['Free'], what='component deletion')
    # the step delta (slot 388, the steering update) and the turned-on flag (TurnOn sets it, TurnOff clears it)
    L = function(x, vslot(x, vt_ve, 388), 0x400)
    (s1, _), (s2, _) = find(L, r'^call qword ptr \[rax \+ 0x88\]$', r'^call 0x', what='steering update')
    A['GetStepDelta'] = target(L[s2][1])
    on = M.symbol('CVehicleEntity::TurnOn')
    off = M.symbol('CVehicleEntity::TurnOff')
    for sym, slot in ((on, 221), (off, 222)):
        L = function(x, sym, 0x80)
        (k, _), = find(L, r'^call qword ptr \[rax \+ 0x%x\]$' % (8 * slot), what='TurnOn/TurnOff thunk')
    A['SLOT_TurnOff'] = 222
    L = function(x, vslot(x, vt_ve, 221), 0x200)
    (k, mo), = find(L, r'^mov dword ptr \[rdi \+ 0x([0-9a-f]+)\], 0x1$', what='TurnOn')
    A['OFF_TurnedOn'] = int(mo.group(1), 16)
    A['TurnedOnStore'] = L[k][0]                         # (the instruction: the plugin reads the offset there)
    L = function(x, vslot(x, vt_ve, 220), 0x20)
    assert L[0][1] == 'mov eax, dword ptr [rcx + 0x%x]' % A['OFF_TurnedOn'] and L[1][1] == 'ret', 'IsTurnedOn'
    # the model renderable getter (slot 25) returns en_pre
    L = function(x, vslot(x, vt_ve, 25), 0x20)
    assert L[0][1] == 'mov rax, qword ptr [rcx + 0x%x]' % M.off('CPuppetEntity', 'en_pre') and L[1][1] == 'ret', 'renderable'

    # --- motion handlers: the tank behavior attaches its turret adjuster (slot 4) and detaches it (slot 3) ---
    vt_tb = vtable_of(x, M, 'CTankBehavior')
    A['VT_TankBehavior'] = vt_tb
    L = function(x, vslot(x, vt_tb, 4), 0x80)
    (a1, _), (a2, _), (a3, _) = find(L, r'^call qword ptr \[rax \+ 0xc8\]$', r'^xor r8d, r8d$', r'^jmp 0x', what='attach')
    A['AttachMotionHandler'] = target(L[a3][1])
    L = function(x, vslot(x, vt_tb, 3), 0x80)
    (d1, _), (d2, _) = find(L, r'^mov rcx, qword ptr \[rcx \+ 0x%x\]$' % M.off('CPuppetEntity', 'en_pre'), r'^call 0x',
                           what='detach')
    A['DetachMotionHandler'] = target(L[d2][1])
    # both use the model instance of the renderable: [renderable + MI]
    L = function(x, A['AttachMotionHandler'], 0x60)
    (m1, mm), = find(L, r'^mov rcx, qword ptr \[rcx \+ 0x([0-9a-f]+)\]$', what='attach body')
    A['OFF_RenderableModelInstance'] = int(mm.group(1), 16)

    # --- type checks and handles: the hovercraft finds its main joint (its slot 388) ---
    vt_hv = vtable_of(x, M, 'CHovercraftPuppetEntity')
    L = function(x, vslot(x, vt_hv, 388), 0x200)
    (j1, _), (j2, _), (j3, mj), (j4, _), (j5, _), (j6, _) = find(
        L, r'^mov rcx, qword ptr \[rsi \+ 0x%x\]$' % M.off('CPuppetEntity', 'en_pmch'), r'^call 0x',
        r'^mov rdx, qword ptr \[rip \+ 0x[0-9a-f]+\] # 0x([0-9a-f]+)$', r'^call 0x', r'^call 0x', r'^call 0x',
        what='hovercraft joint')
    assert int(mj.group(1), 16) == M.klass('CHovercraftJoint').slot
    A['IsDerivedFrom'] = target(L[j4][1])
    A['HandleToPtr'] = target(L[j6][1])
    # its move type MT_DRIVE_STEER_LOOK (Fusion's vehicle control): the desired tempo's x steers (to the right) and its
    # z drives (backward); the plugin reads them so in that move type
    mt = enum_values(M, 'EMoveType')
    assert (mt['MT_NONE'], mt['MT_GOAL_POINT'], mt['MT_DESIRED_TEMPO_LOOK'], mt['MT_DRIVE_STEER_LOOK']) == (0, 1, 2, 3), 'EMoveType'
    tempo = M.off('CPuppetEntity', 'en_vDesiredTempoAbs')
    L = function(x, vslot(x, vt_hv, 388), 0x400)
    find(L, r'^mov eax, dword ptr \[rsi \+ 0x%x\]$' % M.off('CPuppetEntity', 'en_mtMoveType'), r'^cmp eax, 0x3$', r'^jne 0x',
         r'^movss xmm0, dword ptr \[rsi \+ 0x%x\]$' % (tempo + 8), gap=12, what='hovercraft drive and steer')
    find(L, r'^movss xmm1, dword ptr \[rsi \+ 0x%x\]$' % tempo, r'^xorps xmm1, xmm\d+$', gap=4, what='hovercraft steer')

    # --- graphs: CValueGraph's value function (value x stretch Y) is its vtable slot SLOT_GraphValue ---
    vt_vg = vtable_of(x, M, 'CValueGraph')
    A['VT_ValueGraph'] = vt_vg
    L = function(x, vslot(x, vt_vg, 10), 0x20)
    assert re.fullmatch(r'movss xmm0, dword ptr \[rcx \+ 0x[0-9a-f]+\]', L[0][1]) and \
        L[1][1] == 'mulss xmm0, dword ptr [rcx + 0x%x]' % M.off('CGraph', 'gr_fStretchY') and L[2][1] == 'ret', 'graph value'
    A['SLOT_GraphValue'] = 10

    # --- the raycast vehicle joint: its wheels' engine force and brake are read by its friction step, its
    # steering by its wheel transforms ---
    vt_rj = vtable_of(x, M, 'CRaycastVehicleJoint')
    reach = set()
    todo = [vslot(x, vt_rj, i) for i in range(21)]
    while todo:
        f = todo.pop()
        if f in reach or x.section(f) != '.text' or len(reach) > 60:
            continue
        reach.add(f)
        todo += [c for c in calls(function(x, f, 0x1800)) if c and abs(c - vt_rj_code(x, vt_rj)) < 0x10000]
    text = '\n'.join(t for f in reach for a, t in function(x, f, 0x1800))
    for m in ('wi_fEngineForce', 'wi_fBrakingForce', 'wi_fSteering'):
        o = M.off('CWheelInfo', m)
        assert re.search(r'dword ptr \[r\w+ \+ r\w+ \+ 0x%x\]|dword ptr \[r\w+ \+ 0x%x\]' % (o, o), text), m

    # --- the raycast vehicle joint balances a two-wheeler by itself: with exactly 2 wheels its step calls its leaning
    # function, which turns the chassis body (jo_pboSrc) about its back axis so that its banking (the B of its
    # placement's Euler angles) approaches jo_fDesiredLeaningAngle, at most at jo_fLeaningVelocity: it gets the body's
    # angular velocity (body vtable SLOT_BodyGetAngVel), replaces the part about the back axis, sets it (SLOT_BodySetAngVel).
    # The plugin's two-wheeled classes steer that lean; for a vehicle without the joint they set the body's angular
    # velocity the same way ---
    lv = M.off('CRaycastVehicleJoint', 'jo_fLeaningVelocity')
    dl = M.off('CRaycastVehicleJoint', 'jo_fDesiredLeaningAngle')
    nw = M.off('CRaycastVehicleJoint', 'jo_awiWheelInfo') + 8
    src = M.off('CJoint', 'jo_pboSrc')
    lean = []
    for f in reach:
        F = function(x, f, 0x1800)
        t = '\n'.join(tt for a, tt in F)
        if re.search(r'movss xmm\d+, dword ptr \[r\w+ \+ 0x%x\]' % lv, t) and \
           re.search(r'movss xmm\d+, dword ptr \[r\w+ \+ 0x%x\]' % dl, t):
            lean.append((f, F))
    assert len(lean) == 1, 'raycast joint leaning function: %d candidates' % len(lean)
    f_lean, F = lean[0]
    A['LeanFunction'] = f_lean
    (e1, _), (e2, _), (e3, md), (e4, _), (e5, _), (e6, _), (e7, mg), (e8, _), (e9, ms) = find(
        F, r'^mov rax, qword ptr \[rcx \+ 0x%x\]$' % src,
        r'^movups xmm0, xmmword ptr \[rax \+ 0x%x\]$' % M.off('CAspect', 'as_qvAbsPlacement'),
        r'^call 0x([0-9a-f]+)$',
        r'^movss xmm(\d+), dword ptr \[rbx \+ 0x%x\]$' % lv,
        r'^movss xmm(\d+), dword ptr \[rbx \+ 0x%x\]$' % dl,
        r'^subss xmm\d+, dword ptr \[rsp \+ 0x38\]$',
        r'^call qword ptr \[rax \+ 0x([0-9a-f]+)\]$', r'^mov rcx, qword ptr \[rbx \+ 0x%x\]$' % src,
        r'^call qword ptr \[rax \+ 0x([0-9a-f]+)\]$', gap=120, what='raycast joint leaning')
    A['QuatToEuler'] = int(md.group(1), 16)
    A['SLOT_BodyGetAngVel'] = int(mg.group(1), 16) // 8
    A['SLOT_BodySetAngVel'] = int(ms.group(1), 16) // 8
    assert (A['SLOT_BodyGetAngVel'], A['SLOT_BodySetAngVel']) == (13, 26), 'body angular velocity slots'
    # --- the body's Activate: a dynamic body's SetVelocity (vtable slot 25, which the raycast joint calls to limit its
    # vehicle's velocity) stores the new velocity and tail-calls it. It sets ASF_ACTIVE in as_ulFlags (a body that went
    # to sleep is in the physics again) and adds the body to its world's active bodies; an active body it leaves ---
    vt_db = vtable_of(x, M, 'CDynamicBody')
    fl = M.off('CAspect', 'as_ulFlags')
    vel = M.off('CBody', 'bo_vVelocity')
    L = function(x, vslot(x, vt_db, 25), 0x80)
    (v1, _), (v2, _), (v3, ma) = find(L, r'^movss dword ptr \[rcx \+ 0x%x\], xmm3$' % vel,
                                      r'^mov dword ptr \[rcx \+ 0x%x\], eax$' % (vel + 8),
                                      r'^jmp qword ptr \[rax \+ 0x([0-9a-f]+)\]$', what='SetVelocity')
    A['SLOT_BodyActivate'] = int(ma.group(1), 16) // 8
    A['VT_DynamicBody'] = vt_db
    assert A['SLOT_BodyActivate'] == 14, 'body Activate slot'
    active = enum_values(M, 'AspectFlags')['ASF_ACTIVE']
    assert active == 2, 'ASF_ACTIVE'
    L = function(x, vslot(x, vt_db, 14), 0x60)
    find(L, r'^mov eax, dword ptr \[rcx \+ 0x%x\]$' % fl, r'^test al, 0x%x$' % active, r'^jne 0x',
         r'^or eax, 0x%x$' % active, r'^mov dword ptr \[rcx \+ 0x%x\], eax$' % fl, gap=4, what='body Activate')
    # the raycast joint calls SetVelocity through slot 25 (its velocity limit)
    assert re.search(r'call qword ptr \[rax \+ 0x%x\]' % (8 * 25), text), 'raycast joint SetVelocity'
    # the banking is clamped to +-jo_fLeaningVelocity per second: (desired - B) / dt, min with it, max with its negative
    find(F, r'^divss xmm\d+, xmm\d+$', r'^minss xmm\d+, xmm\d+$', r'^maxss xmm\d+, xmm\d+$', gap=30, what='leaning clamp')
    callers = []
    for f in reach:
        G = function(x, f, 0x1800)
        for i, (a, t) in enumerate(G):
            if t == 'call 0x%x' % f_lean:
                callers.append((f, G, i))
    assert len(callers) == 1, 'callers of the leaning function: %d' % len(callers)
    f, G, i = callers[0]
    A['LeanCaller'] = f
    (c1, mc), = find(G[max(0, i - 8):i], r'^cmp (r\w+)d, 0x2$', what='two wheels')
    reg = mc.group(1)
    assert any(t == 'movsxd %s, dword ptr [rcx + 0x%x]' % (reg, nw) for a, t in G), 'the wheel count in %s' % reg

    # --- the wheel adjuster: the wheel bone turns by the pitch wa_vAdjustAngle.y, the steering bone by the heading
    # wa_vAdjustAngle.x, the suspension bone moves by wa_vAdjustPosition.y (its apply function, vtable slot 4) ---
    vt_wa = vtable_of(x, M, 'CWheelAdjuster')
    A['VT_WheelAdjuster'] = vt_wa
    L = function(x, vslot(x, vt_wa, 4), 0x800)
    ang = M.off('CWheelAdjuster', 'wa_vAdjustAngle')
    pos = M.off('CWheelAdjuster', 'wa_vAdjustPosition')
    find(L, r'^cmp rbx, qword ptr \[rbp \+ 0x%x\]$' % M.off('CWheelAdjuster', 'wa_idSuspensionBone'),
         r'^movss xmm0, dword ptr \[rbp \+ 0x%x\]$' % (pos + 4), gap=100, what='suspension bone')
    find(L, r'^cmp rbx, qword ptr \[rbp \+ 0x%x\]$' % M.off('CWheelAdjuster', 'wa_idSteeringBone'),
         r'^movss xmm0, dword ptr \[rbp \+ 0x%x\]$' % ang, r'^movss dword ptr \[rsp \+ 0x20\], xmm0$',
         r'^mov qword ptr \[rsp \+ 0x24\], 0x0$', r'^call 0x', what='steering bone')
    find(L, r'^cmp rbx, qword ptr \[rbp \+ 0x%x\]$' % M.off('CWheelAdjuster', 'wa_idBone'),
         r'^movss xmm0, dword ptr \[rbp \+ 0x%x\]$' % (ang + 4), r'^movss dword ptr \[rsp \+ 0x30\], xmm0$',
         r'^mov dword ptr \[rsp \+ 0x2c\], 0x0$', r'^mov dword ptr \[rsp \+ 0x34\], 0x0$', r'^call 0x', what='wheel bone')
    # the steering wheel and speedometer needle adjuster: both bones turn by a heading
    vt_sa = vtable_of(x, M, 'CWheeledVehicleSkeletonAdjuster')
    A['VT_SkelAdjuster'] = vt_sa
    L = function(x, vslot(x, vt_sa, 4), 0x800)
    for b, a in (('mh_idSteeringWheelBone', 'mh_fSteeringWheelAngle'), ('mh_idSpeedometerNeedleBone', 'mh_fSpeedometerNeedleAngle')):
        find(L, r'^cmp rbx, qword ptr \[r15 \+ 0x%x\]$' % M.off('CWheeledVehicleSkeletonAdjuster', b),
             r'^movss xmm0, dword ptr \[r15 \+ 0x%x\]$' % M.off('CWheeledVehicleSkeletonAdjuster', a),
             r'^movss dword ptr \[rsp \+ 0x(20|2c)\], xmm0$', r'^mov qword ptr \[rsp \+ 0x(24|30)\], 0x0$', r'^call 0x',
             what='skeleton adjuster %s' % b)

    # --- metadata functions of the program's classes the plugin uses ---
    for cls, key in (('CWheelAdjuster', 'WheelAdjuster'), ('CWheeledVehicleSkeletonAdjuster', 'SkelAdjuster')):
        r = M.klass(cls)
        A[key + 'New'], A[key + 'Delete'] = r.funcs[1], r.funcs[2]
    A['PartPropsGetName'] = M.klass('CVehiclePartProperties').funcs[0x100000]
    A['BehaviorParamsGetName'] = M.klass('CVehicleBehaviorParams').funcs[0x100000]
    for cls, key in TYPE_SLOTS:
        A['TS_' + key] = M.klass(cls).slot
        assert x.section(A['TS_' + key]) == '.data'

    # --- the part params of a vehicle part: the program declares CVehiclePartProperties::vpp_pvppPartParams for files
    # only (flags 0x8), the vehicle's propulsion and steering params also for new ones in place (0xb); the plugin gives
    # the part params the flags 0xb once the program has declared the class: its table is registered before the
    # engine table (the call the plugin redirects), from the same function. The program keeps a declared class's
    # members in an array (count at +0x80 of the type, array at +0x88) of 0x68 bytes each, code name at +0x20 and
    # flags at +0x3c: so its class parser's member parser stores them ---
    flags = {c: fl for c, o, ty, fl in M.klass('CVehiclePartProperties').member_list}
    assert flags == {'vpp_idPartName': 0, 'vpp_pvppPartParams': 0x8}, 'part properties flags %s' % flags
    flags = {c: fl for c, o, ty, fl in M.klass('CVehicleParams').member_list}
    assert flags['vp_pvppPropulsionParams'] == 0xb and flags['vp_pvspSteeringParams'] == 0xb
    t_parts = M.table_start('CVehiclePartProperties')
    init_parts, rd3 = init_of_table(x, t_parts, 'vehicle parts table')
    assert rd3 == A['RegisterDeclarations']
    sp = call_sites(x, init_parts)
    assert len(sp) == 1 and 0 < A['SITE_DECLARATIONS'] - sp[0] < 0x400, 'the parts table is registered before the engine table'
    seen, todo, parser = set(), [(A['RegisterDeclarations'], 0)], []
    while todo:
        f, depth = todo.pop()
        if f in seen or depth > 3 or x.section(f) != '.text':
            continue
        seen.add(f)
        F = function(x, f, 0x800)
        t = '\n'.join(tt for a, tt in F)
        if re.search(r'mov dword ptr \[r\w+ \+ 0x80\], \w+', t) and re.search(r'imul \w+, \w+, 0x68', t) and \
           re.search(r'mov qword ptr \[r\w+ \+ 0x88\], r\w+', t) and re.search(r'mov qword ptr \[r\w+ \+ 0x20\], rcx', t) and \
           re.search(r'mov dword ptr \[r\w+ \+ 0x38\], ecx', t) and re.search(r'mov dword ptr \[r\w+ \+ 0x3c\], ecx', t):
            parser.append(f)
        # calls, and jumps out of the function (the record parser dispatches the kinds by a table of jumps)
        end = F[-1][0] if F else f
        todo += [(c, depth + 1) for c in calls(F) if c]
        todo += [(target(tt), depth + 1) for a, tt in F if re.fullmatch(r'jmp 0x[0-9a-f]+', tt) and
                 not f <= target(tt) <= end]
    assert len(parser) == 1, 'member parser: %d candidates' % len(parser)
    A['MemberParser'] = parser[0]
    F = function(x, parser[0], 0x800)
    # in the record order: ..., code name (+0x20), ..., offset (+0x38), flags (+0x3c)
    find(F, r'^mov qword ptr \[rsi \+ 0x18\], rcx$', r'^mov qword ptr \[rsi \+ 0x20\], rcx$', r'^mov qword ptr \[rsi \+ 0x28\], rcx$',
         r'^mov dword ptr \[rsi \+ 0x38\], ecx$', r'^mov dword ptr \[rsi \+ 0x3c\], ecx$', what='member record layout')
    find(F, r'^imul ecx, esi, 0x68$', r'^mov qword ptr \[rbp \+ 0x88\], r14$', r'^add r14, 0x68$', r'^cmp r15d, dword ptr \[rbp \+ 0x80\]$',
         gap=200, what='member array')

    # --- the classes the plugin derives from: sizes and members as the plugin's own classes expect ---
    for cls, size in BASE_SIZES.items():
        assert M.klass(cls).size == size, '%s size %#x' % (cls, M.klass(cls).size)
    for (cls, mem), off in BASE_MEMBERS.items():
        assert M.off(cls, mem) == off, '%s::%s at %#x' % (cls, mem, M.off(cls, mem))
    # --- member offsets of the program's classes ---
    for key, (cls, mem) in OFFSETS.items():
        A['OFF_' + key] = M.off(cls, mem)
    A['SIZE_MechanismPart'] = M.klass('CMechanismPart').size
    A['SIZE_WheelInfo'] = M.klass('CWheelInfo').size
    A['SIZE_SkeletonBone'] = M.klass('SkeletonBone').size
    A['OFF_OperatorSeat'] = M.off('CPuppetParams', 'pp_opOperatingParams') + M.off('COperatingParams', 'op_idOperatorSeat')
    # the model's bones, as the plugin reads them (the wheels' geometry from the model)
    assert M.mtype('CWheelInfo', 'wi_vWheelAxleRel') == 'Vector3f'
    assert M.mtype('CMechanismPart', 'mp_qvAspectOffset') == 'QuatVect'
    assert M.off('QuatVect', 'q') == 0 and M.off('QuatVect', 'v') == 0x10, 'QuatVect: q, then v'
    assert M.mtype('CMechanismPart', 'mp_pboBody') == 'CBody*' and M.mtype('CMechanismPart', 'mp_idPartName') == 'IDENT'
    assert M.mtype('CMechanism', 'mch_pmi') == 'CModelInstance*'
    assert M.mtype('CModelInstance', 'mi_vStretch') == 'Vector3f'
    assert M.mtype('CModelInstance', 'mi_pmcConfiguration') == 'Ptr<CModelConfiguration>'
    assert M.mtype('CModelConfiguration', 'mc_psklSkeleton') == 'Ptr<CSkeleton>'
    assert M.mtype('CSkeleton', 'skl_aslodSkeletonLODs') == 'CStaticArray<CSkeletonLOD>'
    assert M.mtype('CSkeletonLOD', 'slod_asbBones') == 'CStaticStackArray<SkeletonBone>'
    assert M.mtype('SkeletonBone', 'sb_idName') == 'IDENT'
    assert M.mtype('SkeletonBone', 'sb_mAbsPlacement') == 'Matrix34f'
    mx = [m[0] for m in M.klass('Matrix34f').member_list]
    assert mx == ['m%d%d' % (r, c) for r in range(3) for c in range(4)] and M.klass('Matrix34f').size == 0x30, 'Matrix34f %s' % mx
    assert M.mtype('CPuppetParams', 'pp_opOperatingParams') == 'COperatingParams'
    assert M.mtype('COperatingParams', 'op_idOperatorSeat') == 'IDENT'
    assert M.mtype('CPuppetParams', 'pp_csoSeats').startswith('CDynamicContainer<')
    static_array_layout(x)
    # the vehicle members the plugin reads the type of
    assert M.mtype('CPuppetEntity', 'en_henOperator').startswith('Handle<CPlayerActorPuppetEntity')
    assert M.mtype('CRaycastVehicleJoint', 'jo_awiWheelInfo') == 'CStaticStackArray<CWheelInfo>'
    assert M.mtype('CMechanism', 'mch_aptMechanismParts') == 'CStaticStackArray<CMechanismPart>'
    assert M.mtype('CRaycastVehicleJoint', 'jo_avForwardAbs') == 'CStaticStackArray<Vector3f>'
    assert M.mtype('CWheelJoint', 'jo_avAxes') == 'Vector3f[2]'
    assert M.mtype('CWheelInfo', 'wi_fMaxSuspensionForce') == 'FLOAT'
    assert M.mtype('CRaycastVehicleJoint', 'jo_fLeaningVelocity') == 'FLOAT'
    assert M.mtype('CRaycastVehicleJoint', 'jo_fDesiredLeaningAngle') == 'FLOAT'
    assert M.mtype('CPuppetEntity', 'en_tmLastDamage') == 'Time'
    assert M.mtype('CVehicleParams', 'vp_fSteeringOutDampingFactor') == 'FLOAT'
    assert M.mtype('CVehicleParams', 'vp_fSteeringInDampingFactor') == 'FLOAT'
    assert M.off('CJoint', 'jo_ulFlags') == 0x10 and M.mtype('CJoint', 'jo_ulFlags') == 'JointFlags'
    assert enum_values(M, 'JointFlags').get('JOF_ENABLED') == 1, 'JOF_ENABLED'

    # --- what the plugin checks again when it starts: the first bytes of every program function it calls,
    # the vtable entries of the vehicle entity that call its components ---
    A['verify'] = []
    for key in CALLED:
        A['verify'].append((A[key], 16, key))
    for slot in sorted(set(ENTITY_PROTOCOL) | set(ENTITY_HELPERS) | {25, 220, 221, 222}):
        A['verify'].append((vt_ve + 8 * slot, 8, 'vehicle entity vtable slot %d' % slot))
        A['verify'].append((vslot(x, vt_ve, slot), 16, 'vehicle entity slot %d function' % slot))
    for key in ('VT_TankParams',):
        A['verify'].append((A[key] + 8 * 2, 8 * 17, 'CResource virtual functions 2..18 (tank params vtable)'))
    A['verify'].append((A['ResourceVtbl'] + 8 * 2, 8 * 17, 'CResource vtable slots 2..18'))
    # the body functions it calls through the vtable of a dynamic body (the vehicle's chassis)
    for slot, what in ((A['SLOT_BodyGetAngVel'], 'GetAngularVelocity'), (A['SLOT_BodyActivate'], 'Activate'),
                       (A['SLOT_BodySetAngVel'], 'SetAngularVelocity')):
        A['verify'].append((A['VT_DynamicBody'] + 8 * slot, 8, 'CDynamicBody vtable slot %d (%s)' % (slot, what)))
        A['verify'].append((vslot(x, A['VT_DynamicBody'], slot), 16, 'CDynamicBody %s' % what))
    return A


TYPE_SLOTS = [('CRaycastVehicleJoint', 'RaycastVehicleJoint'), ('CWheelJoint', 'WheelJoint'),
              ('CWheelAdjuster', 'WheelAdjuster'), ('CWheeledVehicleSkeletonAdjuster', 'SkelAdjuster'),
              ('CPlayerActorPuppetEntity', 'PlayerActorPuppetEntity'), ('CVehicleEntity', 'VehicleEntity'),
              ('CBalanceJoint', 'BalanceJoint'), ('CVehiclePartProperties', 'VehiclePartProperties')]

# the sizes of the program's classes the plugin's classes derive from, and their members it uses at fixed offsets
BASE_SIZES = {'CResource': 0x58, 'CVehicleBehaviorParams': 0x58, 'CVehiclePartParams': 0x58,
              'CVehicleEngineParams': 0x58, 'CVehiclePropulsionParams': 0x60, 'CVehicleSteeringParams': 0x58,
              'CVehiclePartProperties': 0x18, 'CVehicleEngineProperties': 0x18, 'CVehicleBehavior': 0x18,
              'CVehiclePart': 0x20, 'CVehicleEngine': 0x28, 'CVehiclePropulsion': 0x30, 'CVehicleSteering': 0x18}
BASE_MEMBERS = {('CVehicleBehavior', 'vb_penOwner'): 0x8, ('CVehicleBehavior', 'vb_pvbpBehaviorParams'): 0x10,
                ('CVehiclePart', 'vp_penOwner'): 0x8, ('CVehiclePart', 've_pvppPartParams'): 0x10,
                ('CVehiclePart', 'vp_idPartName'): 0x18, ('CVehicleEngine', 'vp_pvpPropulsion'): 0x20,
                ('CVehiclePropulsion', 'vp_penOwner'): 0x8, ('CVehiclePropulsion', 'vp_pvppParams'): 0x10,
                ('CVehiclePropulsion', 'vp_pveEngine'): 0x18, ('CVehicleSteering', 'vs_penOwner'): 0x8,
                ('CVehicleSteering', 'vs_pvspParams'): 0x10, ('CVehiclePartProperties', 'vpp_idPartName'): 0x8,
                ('CVehiclePartProperties', 'vpp_pvppPartParams'): 0x10,
                ('CVehiclePropulsionParams', 'vpp_idEnginePart'): 0x58}
# offsets of the program's members the plugin reads or writes (may differ between builds)
OFFSETS = {
    'DesiredTempoAbs': ('CPuppetEntity', 'en_vDesiredTempoAbs'), 'DesiredLookDirEul': ('CPuppetEntity', 'en_vDesiredLookDirEul'),
    'Mechanism': ('CPuppetEntity', 'en_pmch'), 'Body': ('CPuppetEntity', 'en_pbo'), 'Renderable': ('CPuppetEntity', 'en_pre'),
    'Operator': ('CPuppetEntity', 'en_henOperator'), 'FluidRatio': ('CPuppetEntity', 'en_fFluidRatio'),
    'PuppetParams': ('CPuppetEntity', 'en_pppPuppetParams'),
    'Parts': ('CVehicleEntity', 'en_apvpParts'), 'Propulsion': ('CVehicleEntity', 'en_pvpPropulsion'),
    'Steering': ('CVehicleEntity', 'en_pvsSteering'), 'Behaviors': ('CVehicleEntity', 'en_avbBehaviors'),
    'MaxVelocity': ('CVehicleParams', 'vp_fMaxVelocity'),
    'Controls': ('CPlayerActorPuppetEntity', 'en_pci'), 'RelMove': ('CPlayerControlsInfo', 'pci_vOperatorRelMove'),
    'FireButtons': ('CPlayerControlsInfo', 'pci_ubFireButtonStates'),
    'AbsPlacement': ('CAspect', 'as_qvAbsPlacement'), 'BodyMass': ('CBody', 'bo_fMass'),
    'BodyVelocity': ('CBody', 'bo_vVelocity'), 'BodyGravity': ('CBody', 'bo_fGravityMultiplier'),
    'MechParts': ('CMechanism', 'mch_aptMechanismParts'), 'MechMass': ('CMechanism', 'mch_fMass'),
    'PartName': ('CMechanismPart', 'mp_idPartName'), 'PartJoint': ('CMechanismPart', 'mp_pjoJoint'),
    'PartBody': ('CMechanismPart', 'mp_pboBody'),
    'JointFlags': ('CJoint', 'jo_ulFlags'), 'JointSrc': ('CJoint', 'jo_pboSrc'), 'JointDst': ('CJoint', 'jo_pboDst'),
    'WheelInfos': ('CRaycastVehicleJoint', 'jo_awiWheelInfo'),
    'WiName': ('CWheelInfo', 'wi_idName'), 'WiRaycast': ('CWheelInfo', 'wi_wriRaycastInfo'),
    'WriSuspLength': ('CWheelRaycastInfo', 'wri_fSuspensionLength'), 'WriInContact': ('CWheelRaycastInfo', 'wri_bIsInContact'),
    'WiConnection': ('CWheelInfo', 'wi_vChassisConnectionPointRel'), 'WiDirection': ('CWheelInfo', 'wi_vWheelDirectionRel'),
    'WiRestLength': ('CWheelInfo', 'wi_fSuspensionRestLength'), 'WiMaxTravel': ('CWheelInfo', 'wi_fMaxSuspensionTravel'),
    'WiRadius': ('CWheelInfo', 'wi_fWheelsRadius'), 'WiWidth': ('CWheelInfo', 'wi_fWheelWidth'),
    'WiStiffness': ('CWheelInfo', 'wi_fSuspensionStiffness'), 'WiDampComp': ('CWheelInfo', 'wi_fWheelsDampingCompression'),
    'WiDampRelax': ('CWheelInfo', 'wi_fWheelsDampingRelaxation'), 'WiSteering': ('CWheelInfo', 'wi_fSteering'),
    'WiRotation': ('CWheelInfo', 'wi_fRotation'), 'WiEngineForce': ('CWheelInfo', 'wi_fEngineForce'),
    'WiBrakingForce': ('CWheelInfo', 'wi_fBrakingForce'), 'WiIsDriving': ('CWheelInfo', 'wi_bIsDriving'),
    'WiIsSteering': ('CWheelInfo', 'wi_bIsSteering'), 'WiMaxSuspForce': ('CWheelInfo', 'wi_fMaxSuspensionForce'),
    'RvForwardAbs': ('CRaycastVehicleJoint', 'jo_avForwardAbs'), 'WjAxes': ('CWheelJoint', 'jo_avAxes'),
    'RvLeaningVelocity': ('CRaycastVehicleJoint', 'jo_fLeaningVelocity'),
    'RvDesiredLeaning': ('CRaycastVehicleJoint', 'jo_fDesiredLeaningAngle'),
    'LastDamage': ('CPuppetEntity', 'en_tmLastDamage'),
    'SteerOutDamping': ('CVehicleParams', 'vp_fSteeringOutDampingFactor'),
    'SteerInDamping': ('CVehicleParams', 'vp_fSteeringInDampingFactor'),
    'SteerLimit': ('CWheelJoint', 'jo_jolSteerLimit'), 'DriveLimit': ('CWheelJoint', 'jo_jolDriveLimit'),
    'LimLo': ('CJointLimit', 'jol_fLoStop'), 'LimHi': ('CJointLimit', 'jol_fHiStop'), 'LimFmax': ('CJointLimit', 'jol_fFmax'),
    'LimVelocity': ('CJointLimit', 'jol_fVelocity'),
    'WaBone': ('CWheelAdjuster', 'wa_idBone'), 'WaAngle': ('CWheelAdjuster', 'wa_vAdjustAngle'),
    'WaPosition': ('CWheelAdjuster', 'wa_vAdjustPosition'), 'WaSuspensionBone': ('CWheelAdjuster', 'wa_idSuspensionBone'),
    'WaSteeringBone': ('CWheelAdjuster', 'wa_idSteeringBone'),
    'SaSteeringBone': ('CWheeledVehicleSkeletonAdjuster', 'mh_idSteeringWheelBone'),
    'SaSteeringAngle': ('CWheeledVehicleSkeletonAdjuster', 'mh_fSteeringWheelAngle'),
    'SaNeedleBone': ('CWheeledVehicleSkeletonAdjuster', 'mh_idSpeedometerNeedleBone'),
    'SaNeedleAngle': ('CWheeledVehicleSkeletonAdjuster', 'mh_fSpeedometerNeedleAngle'),
    'WiAxle': ('CWheelInfo', 'wi_vWheelAxleRel'),
    'PartAspectOffset': ('CMechanismPart', 'mp_qvAspectOffset'), 'MechModelInstance': ('CMechanism', 'mch_pmi'),
    'MiStretch': ('CModelInstance', 'mi_vStretch'), 'MiConfiguration': ('CModelInstance', 'mi_pmcConfiguration'),
    'McSkeleton': ('CModelConfiguration', 'mc_psklSkeleton'), 'SklLods': ('CSkeleton', 'skl_aslodSkeletonLODs'),
    'LodBones': ('CSkeletonLOD', 'slod_asbBones'), 'BoneName': ('SkeletonBone', 'sb_idName'),
    'BoneAbs': ('SkeletonBone', 'sb_mAbsPlacement'), 'Seats': ('CPuppetParams', 'pp_csoSeats'),
    # read for the log only: the body's flags (ASF_ACTIVE: not asleep), the raycast joint's ray category, a wheel's
    # suspension force
    'MoveType': ('CPuppetEntity', 'en_mtMoveType'),
    'AspectFlags': ('CAspect', 'as_ulFlags'), 'RvRayCategory': ('CRaycastVehicleJoint', 'jo_idRayCastCategory'),
    'WiSuspForce': ('CWheelInfo', 'wi_fWheelsSuspensionForce'),
}
# the program functions the plugin calls
CALLED = ['RegisterDeclarations', 'Alloc', 'AllocArray', 'Free', 'ArrayCount', 'Untrack', 'ResourceCtor', 'ResourceDtor',
          'PtrAddRef', 'PtrRelease', 'IsDerivedFrom', 'HandleToPtr', 'GetStepDelta', 'AttachMotionHandler',
          'DetachMotionHandler', 'WheelAdjusterNew', 'WheelAdjusterDelete', 'SkelAdjusterNew', 'SkelAdjusterDelete',
          'PartPropsGetName', 'BehaviorParamsGetName']


def vt_rj_code(x, vt):
    return vslot(x, vt, 1)


# The calls the vehicle entity makes on its components, by entity vtable slot: (component, component vtable slot).
ENTITY_PROTOCOL = {
    33: [('propulsion', 2), ('steering', 2)],
    37: [('behaviors', 3), ('propulsion', 3), ('propulsion', 0), ('propulsion', 1), ('steering', 3), ('steering', 0),
         ('steering', 1), ('parts', 3)],
    41: [('behaviors', 7), ('parts', 7)],
    43: [('behaviors', 8)],
    61: [('behaviors', 5), ('propulsion', 4), ('steering', 4), ('parts', 5)],
    62: [('behaviors', 18), ('propulsion', 7), ('parts', 10)],
    108: [('behaviors', 6)],
    150: [('behaviors', 4), ('parts', 4)],
    178: [('behaviors', 16)],
    185: [('behaviors', 11), ('parts', 6)],
    221: [('behaviors', 10), ('propulsion', 6), ('parts', 9)],
    222: [('behaviors', 9), ('propulsion', 5), ('parts', 8)],
    279: [('behaviors', 14)],
    357: [('behaviors', 21)],
    388: [('behaviors', 17)],
    391: [('behaviors', 19), ('parts', 11)],
    425: [('behaviors', 12)],
    426: [('behaviors', 13)],
}
ENTITY_HELPERS = {352: [('behaviors', 15)], 61: [('parts', 12)]}


def component_calls(x, fn, offs):
    """The virtual calls fn makes on the components of a vehicle entity, in order: (component, vtable slot). A
    component is loaded from the entity (offs: its members), an element of a container through its data pointer."""
    L = function(x, fn, 0x1000)
    inv = {v: k for k, v in offs.items()}
    keep = ('rbx', 'rsi', 'rdi', 'rbp', 'r12', 'r13', 'r14', 'r15')
    out = []
    last = {}
    for a, t in L:
        m = re.fullmatch(r'mov (r\w+), qword ptr \[(r\w+) \+ 0x([0-9a-f]+)\]', t)
        if m and int(m.group(3), 16) in inv and m.group(2) not in last:
            kind = inv[int(m.group(3), 16)]
            last[m.group(1)] = ('obj' if kind in ('propulsion', 'steering') else 'data', kind)
            continue
        m = re.fullmatch(r'mov (r\w+), qword ptr \[(r\w+) \+ 8\*r\w+\]', t)
        if m and m.group(2) in last and last[m.group(2)][0] == 'data':
            last[m.group(1)] = ('obj', last[m.group(2)][1])
            continue
        m = re.fullmatch(r'mov (r\w+), qword ptr \[(r\w+)\]', t)
        if m and m.group(2) in last and last[m.group(2)][0] == 'obj':
            last[m.group(1)] = ('vt', last[m.group(2)][1])
            continue
        m = re.fullmatch(r'mov (r\w+), (r\w+)', t)
        if m and m.group(2) in last:
            last[m.group(1)] = last[m.group(2)]
            continue
        m = re.fullmatch(r'call qword ptr \[(r\w+)(?: \+ 0x([0-9a-f]+))?\]', t)
        if m and m.group(1) in last and last[m.group(1)][0] == 'vt':
            out.append((last[m.group(1)][1], int(m.group(2) or '0', 16) // 8))
        if t.startswith('call '):
            last = {k: v for k, v in last.items() if k in keep}
    return out


ADDR_FIELDS = CALLED + ['ResourceVtbl', 'IdentEmpty', 'SECURITY_COOKIE', 'VT_VehicleEntity'] + ['TS_' + k for c, k in TYPE_SLOTS] + \
    ['QuatToEuler']                                      # (not used by the plugin: the test harness checks against it)
VALUE_FIELDS = ['OFF_' + k for k in OFFSETS] + ['OFF_TurnedOn', 'OFF_RenderableModelInstance', 'SIZE_MechanismPart',
                                               'SIZE_WheelInfo', 'SLOT_TurnOff', 'SLOT_GraphValue', 'SLOT_BodyGetAngVel',
                                               'SLOT_BodySetAngVel', 'SIZE_SkeletonBone', 'OFF_OperatorSeat',
                                               'SLOT_BodyActivate']


def main():
    paths, out_path = sys.argv[1:-1], sys.argv[-1]
    assert len(paths) == len(BUILDS), __doc__
    L = ['/* Generated by gen_expect.py from Sam2017_SeriousEditor.exe and Sam2017_Unrestricted.exe of 7 June 2019,',
         '   19 November 2026 and 27 November 2026 - do not edit. Addresses are RVAs; OFF_ are member offsets, SIZE_ class sizes, SLOT_',
         '   vtable slots of the program\'s classes. */',
         'typedef struct VerifyRegion { unsigned int rva, len; unsigned long long hash; } VerifyRegion;',
         '']
    entries = []
    for (date, exe), path in zip(BUILDS, paths):
        x = Exe(path)
        M = Meta(x)
        A = analyse(x, M, exe == EDITOR)
        tag = ('Editor' if exe == EDITOR else 'Game') + date.split()[-1]
        if any(e[2] == tag for e in entries):          # a second build of that year: Editor2026_27Nov
            tag += '_%s%s' % (date.split()[0], date.split()[1][:3])
        L.append('/* %s of %s */' % (exe, date))
        L.append('static const VerifyRegion g_verify%s[] = {' % tag)
        for va, n, what in A['verify']:
            L.append('    { 0x%07X, 0x%03X, 0x%016XULL }, /* %s */' % (va - x.base, n, fnv1a64(x.read(va, n)), what))
        L.append('};')
        site = A['SITE_DECLARATIONS']
        orig = x.read(site, 5)
        assert orig[0] == 0xE8
        L.append('static const unsigned char g_siteOrig%s[5] = { %s }; /* call %#x (vehicle engine declarations) */' % (
            tag, ', '.join('0x%02X' % c for c in orig), A['SITE_DECLARATIONS_TARGET']))
        L.append('')
        entries.append((date, exe, tag, x, A))
    L.append('typedef struct ExeBuild {')
    L.append('    const wchar_t *exeName, *date;')
    L.append('    unsigned int timeDateStamp, sizeOfImage, checkSum;')
    L.append('    unsigned long long imageBase;')
    L.append('    const VerifyRegion *verify; unsigned int numVerify;')
    L.append('    unsigned int rvaSite; const unsigned char *siteOrig;')
    for i in range(0, len(ADDR_FIELDS), 5):
        L.append('    unsigned int %s;' % ', '.join('rva' + f for f in ADDR_FIELDS[i:i + 5]))
    for i in range(0, len(VALUE_FIELDS), 5):
        L.append('    unsigned int %s;' % ', '.join(f for f in VALUE_FIELDS[i:i + 5]))
    L.append('} ExeBuild;')
    L.append('')
    L.append('static const ExeBuild g_builds[] = {')
    for date, exe, tag, x, A in entries:
        L.append('    { L"%s", L"%s", 0x%08Xu, 0x%08Xu, 0x%08Xu, 0x%XULL, g_verify%s, %d, 0x%07X, g_siteOrig%s,' % (
            exe, date, x.ts, x.size_of_image, x.checksum, x.base, tag, len(A['verify']), A['SITE_DECLARATIONS'] - x.base, tag))
        for i in range(0, len(ADDR_FIELDS), 6):
            L.append('      ' + ', '.join('0x%07X' % (A[f] - x.base) for f in ADDR_FIELDS[i:i + 6]) + ',')
        for i in range(0, len(VALUE_FIELDS), 10):
            L.append('      ' + ', '.join('0x%X' % A[f] for f in VALUE_FIELDS[i:i + 10]) + ',')
        L[-1] = L[-1].rstrip(',') + ' },'
    L.append('};')
    L.append('#define NUM_BUILDS %d' % len(entries))
    L.append('#define SECURITY_COOKIE_DEFAULT 0x%XULL' % SECURITY_COOKIE_DEFAULT)
    open(out_path, 'w').write('\n'.join(L) + '\n')
    print('%d builds, %s verified regions; call site %s' % (
        len(entries), '/'.join(str(len(e[4]['verify'])) for e in entries),
        ', '.join('%#x' % e[4]['SITE_DECLARATIONS'] for e in entries)))


if __name__ == '__main__':
    main()
