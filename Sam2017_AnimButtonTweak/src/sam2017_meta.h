/* sam2017_meta.h - the program's type descriptions (meta data streams), read in the running program.

   The engine describes its classes, enums, functions and global variables in "meta data streams": arrays of 64-bit
   values in the program's data, each registered when the program starts by a static initializer
       lea rcx,[rip+stream] ; call/jmp RegisterMetaData
   This reads them where they are, so that a plugin finds a class by its name and from it the class's size, the offset
   of a member by the member's name, the global that will hold its data type, its functions - and the stream (and the
   static initializer) that holds a record - in whatever build runs, as long as the names are the same. The format
   (the same as metaread.py of the tools):
       tag 1 (a type): kind, local index, name, format, size, 2 more, then by kind (5 = class: base type, 2 strings,
             members (type, id, 2 strings, name, 2 strings, offset, flags, 2 more, attributes), functions,
             attributes, function table (bit, function), the global of its data type)
       tag 2 (a global declaration): name, user name, address, type, flags, attributes
       -1 at the end. A type reference is 2 values; attributes are a count and 2 values each.
   Needs sam2017_sig.h (sig_image_init first). meta_init(RegisterMetaData) once, then the lookups. */
#pragma once

#ifndef META_MAX_STREAMS
#define META_MAX_STREAMS 6144            /* 3088 in the editor of 2026 */
#endif
#ifndef META_MAX_RECORDS
#define META_MAX_RECORDS 49152           /* named records: 22685 in the editor of 2026 */
#endif
#define META_END 0xFFFFFFFFFFFFFFFFULL

typedef unsigned long long MetaQ;
static unsigned int g_metaStart[META_MAX_STREAMS], g_metaSite[META_MAX_STREAMS], g_metaEnd[META_MAX_STREAMS]; /* RVAs */
static unsigned int g_metaNumStreams, g_metaBadStreams;
static unsigned int g_metaRec[META_MAX_RECORDS];         /* RVAs of the named records */
static unsigned int g_metaNumRecords;

/* a value of the stream that is an address in the program -> where it is in memory (0 if not in the program) */
SIG_FN const unsigned char *meta_ptr(MetaQ v)
{
    if (v < g_sigImageBase || v >= g_sigImageBase + g_sigSize) return 0;
    return g_sigBase + (v - g_sigImageBase);
}
SIG_FN int meta_name_is(MetaQ v, const char *name)
{
    const unsigned char *s = meta_ptr(v), *end = g_sigBase + g_sigSize;
    if (!s) return 0;
    for (; s < end && *s && *name; s++, name++) if (*s != (unsigned char)*name) return 0;
    return s < end && *s == 0 && *name == 0;
}

/* the entry at q: the value after it (0: not an entry this reader knows, or past lim). Each entry with a name is
   noted when note is set. */
SIG_FN const MetaQ *meta_skip(const MetaQ *q, const MetaQ *lim, int note)
{
#define META_TAKE(n) do { if (q + (n) > lim) return 0; q += (n); } while (0)
#define META_ATTRS() do { MetaQ n_; if (q >= lim) return 0; n_ = *q++ & 0xFFFFFFFF; META_TAKE(2 * n_); } while (0)
    const MetaQ *at = q;
    MetaQ tag, kind, n;
    if (q >= lim) return 0;
    tag = *q++;
    if (tag == META_END) return q;
    if (tag == 2) {
        META_TAKE(1 + 1 + 1 + 2 + 1);
        META_ATTRS();
    } else if (tag == 1) {
        if (q >= lim) return 0;
        kind = *q++ & 0xFFFFFFFF;
        if (kind == 0 || kind == 10 || kind == 15 || kind == 16 || kind == 17) return q;
        META_TAKE(1 + 5);                                   /* local, name, format, size, 2 more */
        switch (kind) {
        case 1:                                             /* enum */
            META_TAKE(1); if (q >= lim) return 0; n = *q++ & 0xFFFFFFFF; META_TAKE(3 * n); META_TAKE(1);
            break;
        case 2: case 3: case 6: case 7: case 8: case 11: case 12: case 13:
            META_TAKE(2);
            break;
        case 4:                                             /* static array */
            META_TAKE(2); if (q >= lim) return 0; n = *q++ & 0xFFFFFFFF; META_TAKE(n);
            break;
        case 5: {                                           /* class */
            MetaQ i;
            META_TAKE(2 + 2);
            if (q >= lim) return 0;
            n = *q++ & 0xFFFFFFFF;
            for (i = 0; i < n; i++) { META_TAKE(11); META_ATTRS(); }
            if (q >= lim) return 0;
            n = *q++ & 0xFFFFFFFF; META_TAKE(2 * n);        /* functions */
            META_ATTRS();
            META_ATTRS();                                   /* function table: count, (bit, function) each */
            META_TAKE(1);                                   /* global */
            break;
        }
        case 9:                                             /* function */
            META_TAKE(2 + 2); if (q >= lim) return 0; n = *q++ & 0xFFFFFFFF; META_TAKE(4 * n); META_TAKE(1);
            break;
        case 14:
            META_TAKE(1 + 2); META_ATTRS(); META_TAKE(1);
            break;
        default:
            return 0;
        }
    } else return 0;
    if (note && g_metaNumRecords < META_MAX_RECORDS) {
        MetaQ name = tag == 2 ? at[1] : at[3];
        if (meta_ptr(name)) g_metaRec[g_metaNumRecords++] = (unsigned int)((const unsigned char *)at - g_sigBase);
    }
    return q;
#undef META_TAKE
#undef META_ATTRS
}

/* walks the stream at start: 1 and *end (the -1 at its end), or 0 */
SIG_FN int meta_walk(const MetaQ *start, const MetaQ **end, int note)
{
    const MetaQ *q = start, *lim = (const MetaQ *)(g_sigBase + g_sigSize);
    unsigned int before = g_metaNumRecords;
    for (;;) {
        q = meta_skip(q, lim, note);
        if (!q || q >= lim) { g_metaNumRecords = before; return 0; }
        if (*q == META_END) { *end = q; return 1; }
    }
}

/* finds the streams (every static initializer that registers one with rmd) and notes their named records. A
   registration another plugin already redirected (the call or jump goes out of the program, to its code, which
   registers a changed copy) counts too, if what it points at is a stream: the program's own declarations are still
   there, and the other plugins of the set read them so whatever the order they are loaded in. */
static unsigned char g_metaRedirected[META_MAX_STREAMS];
SIG_FN int meta_init(const unsigned char *rmd)
{
    int r;
    unsigned int i, j;
    g_metaNumStreams = g_metaBadStreams = g_metaNumRecords = 0;
    for (r = 0; r < g_sigNumCode; r++) {
        const unsigned char *p, *b = g_sigCode[r].b;
        for (p = g_sigCode[r].a; p + 12 <= b; p++) {
            const unsigned char *t, *s;
            int out;
            if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x0D || (p[7] != 0xE8 && p[7] != 0xE9)) continue;
            t = p + 12 + *(const int *)(p + 8);
            out = !sig_in_image(t);
            if (t != rmd && !out) continue;
            s = p + 7 + *(const int *)(p + 3);
            if (!sig_in_image(s) || ((s - g_sigBase) & 7) || g_metaNumStreams >= META_MAX_STREAMS) continue;
            if (out) {                                          /* (redirected: if it is a stream) */
                const MetaQ *end;
                if (!meta_walk((const MetaQ *)s, &end, 0)) continue;
            }
            g_metaRedirected[g_metaNumStreams] = (unsigned char)out;
            g_metaStart[g_metaNumStreams] = (unsigned int)(s - g_sigBase);
            g_metaSite[g_metaNumStreams++] = (unsigned int)(p + 7 - g_sigBase);
        }
    }
    /* by address (insertion sort, the code is mostly in order already) */
    for (i = 1; i < g_metaNumStreams; i++) {
        unsigned int a = g_metaStart[i], c = g_metaSite[i];
        unsigned char o = g_metaRedirected[i];
        for (j = i; j > 0 && g_metaStart[j - 1] > a; j--) {
            g_metaStart[j] = g_metaStart[j - 1]; g_metaSite[j] = g_metaSite[j - 1]; g_metaRedirected[j] = g_metaRedirected[j - 1];
        }
        g_metaStart[j] = a; g_metaSite[j] = c; g_metaRedirected[j] = o;
    }
    for (i = 0; i < g_metaNumStreams; i++) {
        const MetaQ *end;
        if (meta_walk((const MetaQ *)(g_sigBase + g_metaStart[i]), &end, 1))
            g_metaEnd[i] = (unsigned int)((const unsigned char *)end - g_sigBase);
        else { g_metaEnd[i] = 0; g_metaBadStreams++; }
    }
    return g_metaNumStreams > 0;
}

/* the record with this tag (1 a type, 2 a global), kind (for tag 1) and name: 0 unless there is exactly one */
SIG_FN const MetaQ *meta_record(int tag, int kind, const char *name, unsigned int *count)
{
    const MetaQ *found = 0;
    unsigned int i, n = 0;
    for (i = 0; i < g_metaNumRecords; i++) {
        const MetaQ *q = (const MetaQ *)(g_sigBase + g_metaRec[i]);
        if (q[0] != (MetaQ)tag) continue;
        if (tag == 1 && (q[1] & 0xFFFFFFFF) != (MetaQ)kind) continue;
        if (!meta_name_is(tag == 2 ? q[1] : q[3], name)) continue;
        found = q;
        n++;
    }
    if (count) *count = n;
    return n == 1 ? found : 0;
}
SIG_FN const MetaQ *meta_class(const char *name) { return meta_record(1, 5, name, 0); }
SIG_FN unsigned int meta_class_size(const MetaQ *c) { return (unsigned int)(c[5] & 0xFFFFFFFF); }
SIG_FN unsigned int meta_class_format(const MetaQ *c) { return (unsigned int)(c[4] & 0xFFFFFFFF); }
SIG_FN unsigned int meta_class_members(const MetaQ *c) { return (unsigned int)(c[12] & 0xFFFFFFFF); }

/* the member records of a class, one after the other: the first one, then meta_member_next */
SIG_FN const MetaQ *meta_member_first(const MetaQ *c) { return c + 13; }
SIG_FN const MetaQ *meta_member_next(const MetaQ *m) { return m + 12 + 2 * (m[11] & 0xFFFFFFFF); }
/* a member record: type (2 values), id, display name, name, 2 strings, offset, flags, 2 more, attributes */
SIG_FN unsigned int meta_member_offset(const MetaQ *m) { return (unsigned int)(m[7] & 0xFFFFFFFF); }
SIG_FN unsigned int meta_member_flags(const MetaQ *m) { return (unsigned int)(m[8] & 0xFFFFFFFF); }
SIG_FN unsigned int meta_member_id(const MetaQ *m) { return (unsigned int)(m[2] & 0xFFFFFFFF); }

/* the member of class c named so (0 if none) */
SIG_FN const MetaQ *meta_member(const MetaQ *c, const char *name)
{
    unsigned int i, n = meta_class_members(c);
    const MetaQ *m = meta_member_first(c);
    for (i = 0; i < n; i++, m = meta_member_next(m)) if (meta_name_is(m[4], name)) return m;
    return 0;
}

/* after the members of a class: the functions count (then the functions, attributes, function table, global) */
SIG_FN const MetaQ *meta_class_tail(const MetaQ *c)
{
    unsigned int i, n = meta_class_members(c);
    const MetaQ *m = meta_member_first(c);
    for (i = 0; i < n; i++) m = meta_member_next(m);
    return m;
}
/* the function table of a class: count, then (bit, function) */
SIG_FN const MetaQ *meta_class_ftable(const MetaQ *c)
{
    const MetaQ *q = meta_class_tail(c);
    q += 1 + 2 * (q[0] & 0xFFFFFFFF);               /* functions */
    q += 1 + 2 * (q[0] & 0xFFFFFFFF);               /* attributes */
    return q;
}
/* the global that holds the class's data type once it is registered (its address in the program) */
SIG_FN MetaQ meta_class_global(const MetaQ *c)
{
    const MetaQ *q = meta_class_ftable(c);
    return q[1 + 2 * (q[0] & 0xFFFFFFFF)];
}
/* the function of the class's function table with this bit (0 if none) */
SIG_FN MetaQ meta_class_function(const MetaQ *c, MetaQ bit)
{
    const MetaQ *q = meta_class_ftable(c);
    unsigned int i, n = (unsigned int)(q[0] & 0xFFFFFFFF);
    for (i = 0; i < n; i++) if (q[1 + 2 * i] == bit) return q[2 + 2 * i];
    return 0;
}

/* the stream that holds the record at q: 1 and its start, the end (its -1) and the static initializer's call */
SIG_FN int meta_stream_of(const MetaQ *q, const MetaQ **start, const MetaQ **end, const unsigned char **site)
{
    unsigned int rva = (unsigned int)((const unsigned char *)q - g_sigBase), i;
    for (i = 0; i < g_metaNumStreams; i++) {
        if (!g_metaEnd[i] || rva < g_metaStart[i] || rva > g_metaEnd[i]) continue;
        *start = (const MetaQ *)(g_sigBase + g_metaStart[i]);
        *end = (const MetaQ *)(g_sigBase + g_metaEnd[i]);
        *site = g_sigBase + g_metaSite[i];
        return 1;
    }
    return 0;
}

/* the name of a type record (0 if it has none) */
SIG_FN const char *meta_name(const MetaQ *q)
{
    MetaQ k;
    if (q[0] == 2) return (const char *)meta_ptr(q[1]);
    k = q[1] & 0xFFFFFFFF;
    if (q[0] != 1 || k == 0 || k == 10 || k == 15 || k == 16 || k == 17) return 0;
    return (const char *)meta_ptr(q[3]);
}
SIG_FN int meta_str_eq(const char *a, const char *b)
{
    if (!a || !b) return 0;
    for (; *a && *a == *b; a++, b++) ;
    return *a == *b;
}
/* the name of the type a type reference (mode, value) of a record at q refers to: by name (mode 1), or by the local
   index of a type of q's own stream */
SIG_FN const char *meta_type_name(const MetaQ *q, MetaQ mode, MetaQ value)
{
    const MetaQ *st, *en, *r;
    const unsigned char *site;
    long long idx;
    if (mode == 1) return (const char *)meta_ptr(value);
    idx = (long long)(int)(value & 0xFFFFFFFF);
    if (idx < 0 || !meta_stream_of(q, &st, &en, &site)) return 0;
    for (r = st; r && r < en;) {
        if (r[0] == 1 && (r[1] & 0xFFFFFFFF) != 0 && (long long)(int)(r[2] & 0xFFFFFFFF) == idx) return meta_name(r);
        r = meta_skip(r, en + 1, 0);
    }
    return 0;
}
/* the name of the base class of class c */
SIG_FN const char *meta_base_name(const MetaQ *c) { return meta_type_name(c, c[8], c[9]); }
/* the name of the type of member m of class c */
SIG_FN const char *meta_member_type(const MetaQ *c, const MetaQ *m) { return meta_type_name(c, m[0], m[1]); }
/* calls fn(record, ctx) for every class derived from the class named base, directly or not (up to max of them);
   returns their number, or -1 if there are more */
SIG_FN int meta_derived(const char *base, void (*fn)(const MetaQ *, void *), void *ctx, int max)
{
    static const char *names[512];
    static unsigned char seen[META_MAX_RECORDS];
    int n = 0, grew = 1;
    unsigned int i;
    for (i = 0; i < g_metaNumRecords; i++) seen[i] = 0;
    names[n++] = base;
    while (grew) {
        grew = 0;
        for (i = 0; i < g_metaNumRecords; i++) {
            const MetaQ *q = (const MetaQ *)(g_sigBase + g_metaRec[i]);
            const char *b;
            int k;
            if (seen[i] || q[0] != 1 || (q[1] & 0xFFFFFFFF) != 5) continue;
            b = meta_base_name(q);
            for (k = 0; k < n; k++) if (meta_str_eq(b, names[k])) break;
            if (k == n) continue;
            seen[i] = 1;
            if (n >= max || n >= 512) return -1;
            names[n++] = meta_name(q);
            if (fn) fn(q, ctx);
            grew = 1;
        }
    }
    return n - 1;
}

/* ------------------------------------------------------------------ places derived from others */
/* A place not found by a pattern of its own, but from the type descriptions or from a place found before:
     SIG_D_META_SINIT  : the call to RegisterMetaData in the static initializer that registers the stream holding the
                         record (tag, kind, name); base = the place RegisterMetaData
     SIG_D_META_STREAM : that stream
     SIG_D_META_GLOBAL : the global that holds the data type of the class named so
     SIG_D_META_FUNC   : the function of the class's function table with bit arg
     SIG_D_REL_AT      : the target of the rel32 / RIP-relative field at place base + (arg & 0xFFFFFFFF), whose
                         instruction ends at base + (arg >> 32) (a vtable by the constructor that sets it, a function by
                         a call to it)
     SIG_D_QWORD_AT    : the 64-bit value at place base + arg (a function by its vtable entry)
     SIG_D_CALLER      : the call (E8) in the program's code to the place base (arg 0), or to the start of the function
                         that holds it (arg 1): the only one there is (a call that only that function makes)
     SIG_D_U32_AT      : a value, not a place: the 32-bit value at place base + arg (a field of an instruction of a
                         function found before, e.g. the offset of a member it writes)
     SIG_D_FUNC_START  : the start of the function (its .pdata entry) that holds the place base
     SIG_D_OFFSET      : the place base + arg (signed): a place at the same distance from another in every build
     SIG_D_META_SYMBOL : the address the global symbol (tag 2 record) named so declares (a script or console
                         function, a variable); base = the place RegisterMetaData
   Made by places.py of the tools; evaluated in order, after the patterns. */
enum { SIG_D_META_SINIT = 1, SIG_D_META_STREAM = 2, SIG_D_META_GLOBAL = 3, SIG_D_META_FUNC = 4, SIG_D_REL_AT = 5,
       SIG_D_QWORD_AT = 6, SIG_D_CALLER = 7, SIG_D_U32_AT = 8, SIG_D_FUNC_START = 9, SIG_D_OFFSET = 10,
       SIG_D_META_SYMBOL = 11 };
typedef struct { unsigned char how, tag, kind; unsigned short base; const char *name; unsigned long long arg; } SigDerived;

/* the derived places: val[nsym + i] for d[i]; 1, or 0 with *bad = i and *many = several records */
SIG_FN int sig_derive(const SigDerived *d, unsigned int n, unsigned int nsym, unsigned long long *val, unsigned int *bad,
                      unsigned int *many)
{
    unsigned int i, ready = 0;
    for (i = 0; i < n; i++) {
        const SigDerived *m = &d[i];
        unsigned long long *out = &val[nsym + i];
        *bad = i;
        *many = 0;
        if (m->base >= nsym + i) return 0;
        if (m->how == SIG_D_REL_AT) {
            const unsigned char *at = (const unsigned char *)val[m->base];
            int off = (int)(unsigned int)m->arg, end = (int)(unsigned int)(m->arg >> 32);   /* (before the base too) */
            if (!sig_in_code(at + off) || !sig_in_code(at + end - 1)) return 0;
            *out = (unsigned long long)(at + end + *(const int *)(at + off));
            if (!sig_in_image((const void *)*out)) return 0;
        } else if (m->how == SIG_D_CALLER) {
            const unsigned char *t = (const unsigned char *)val[m->base], *fe, *found = 0;
            unsigned int cnt = 0;
            int r;
            if (m->arg == 1 && !sig_function(t, &t, &fe)) return 0;
            for (r = 0; r < g_sigNumCode; r++) {
                const unsigned char *p = g_sigCode[r].a, *e = g_sigCode[r].b - 5;
                for (; p <= e; p++)
                    if (*p == 0xE8 && p + 5 + *(const int *)(p + 1) == t) { found = p; cnt++; }
            }
            if (cnt != 1) { *many = cnt > 1; return 0; }
            *out = (unsigned long long)found;
        } else if (m->how == SIG_D_OFFSET) {
            *out = val[m->base] + m->arg;
            if (!sig_in_image((const void *)*out)) return 0;
        } else if (m->how == SIG_D_FUNC_START) {
            const unsigned char *fb, *fe;
            if (!sig_function((const unsigned char *)val[m->base], &fb, &fe)) return 0;
            *out = (unsigned long long)fb;
        } else if (m->how == SIG_D_U32_AT) {
            const unsigned char *at = (const unsigned char *)val[m->base] + m->arg;
            if (!sig_in_image(at) || !sig_in_image(at + 3)) return 0;
            *out = *(const unsigned int *)at;
        } else if (m->how == SIG_D_QWORD_AT) {
            const unsigned char *at = (const unsigned char *)val[m->base] + m->arg;
            if (!sig_in_image(at) || !sig_in_image(at + 7)) return 0;
            *out = *(const unsigned long long *)at;
            if (!sig_in_image((const void *)*out)) return 0;
        } else {
            const MetaQ *rec, *st, *en;
            const unsigned char *site;
            unsigned int cnt = 0;
            if (!ready) {
                if (!meta_init((const unsigned char *)val[m->base])) return 0;
                ready = 1;
            }
            rec = meta_record(m->tag, m->kind, m->name, &cnt);
            if (!rec) { *many = cnt > 1; return 0; }
            if (m->how == SIG_D_META_SINIT || m->how == SIG_D_META_STREAM) {
                if (!meta_stream_of(rec, &st, &en, &site)) return 0;
                *out = m->how == SIG_D_META_SINIT ? (unsigned long long)site : (unsigned long long)st;
            } else if (m->how == SIG_D_META_GLOBAL) {
                *out = meta_class_global(rec);
                if (!sig_in_image((const void *)*out)) return 0;
            } else if (m->how == SIG_D_META_FUNC) {
                *out = meta_class_function(rec, m->arg);
                if (!sig_in_code((const void *)*out)) return 0;
            } else if (m->how == SIG_D_META_SYMBOL) {
                *out = rec[3];
                if (!sig_in_image((const void *)*out)) return 0;
            } else return 0;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ a set of places */
/* the places of one program (a plugin with a set for the editor and one for the game) */
typedef struct {
    const SigPattern *patterns; unsigned int npatterns;
    const SigSymbol *symbols; unsigned int nsymbols;          /* places 0 .. nsymbols - 1 */
    const SigDerived *derived; unsigned int nderived;         /* places nsymbols .. */
    const SigCheck *checks; unsigned int nchecks;
} SigPlaceSet;

/* finds every place of the set: 1, or 0 with *bad = its name and *many = found more than once (or several records) */
SIG_FN int sig_find_places(const SigPlaceSet *s, unsigned long long *val, const char **bad, unsigned int *many)
{
    unsigned int i, b = 0;
    *bad = 0;
    *many = 0;
    if (!sig_scan(s->patterns, s->npatterns, s->symbols, s->nsymbols)) { *bad = "(the program's code could not be read)"; return 0; }
    g_sigVal = val;
    for (i = 0; i < s->nsymbols; i++) {
        unsigned int n = 0;
        val[i] = 0;
        if (!sig_value(s->patterns, &s->symbols[i], &val[i], &n) && !s->symbols[i].optional) {
            *bad = s->symbols[i].name;
            *many = n > 1;
            return 0;
        }
    }
    if (s->nderived && !sig_derive(s->derived, s->nderived, s->nsymbols, val, &b, many)) {
        *bad = s->derived[b].name;
        return 0;
    }
    return 1;
}
/* the checks of the set: 1, or 0 with *bad = the check that does not hold */
SIG_FN int sig_run_checks(const SigPlaceSet *s, const unsigned long long *val, const SigCheck **bad, unsigned long long *hash)
{
    unsigned int i;
    for (i = 0; i < s->nchecks; i++)
        if (!sig_check(&s->checks[i], (const unsigned char *)val[s->checks[i].sym], hash)) { *bad = &s->checks[i]; return 0; }
    return 1;
}
