/* Minimal x86-64 instruction length decoder with operand info (for MSVC-generated code).
   The same decoder as x64len.h of the tools, freestanding (no C library) for the plugins. */
#pragma once
typedef unsigned char x64_u8;

typedef struct {
    int len;          /* 0 = invalid */
    int opmap;        /* 0 = 1-byte, 1 = 0F, 2 = 0F38, 3 = 0F3A */
    int opcode;
    int has_modrm;
    int modrm;
    int modrm_off;    /* offset of modrm byte */
    int rip_rel;      /* has RIP-relative memory operand */
    int disp_off, disp_size;
    int imm_off, imm_size;
    int rel_off, rel_size;  /* relative branch displacement (call/jmp/jcc/loop/xbegin) */
    int is_call, is_jmp, is_jcc, is_ret;
    int rex, opsize16, adsize32, vex;
    int prefix_len;
} insn_t;

static __attribute__((unused)) int x64_decode(const x64_u8 *p, int maxlen, insn_t *d) {
    {   /* (no memset: freestanding) */
        int *z = (int *)d;
        for (unsigned k = 0; k < sizeof *d / sizeof(int); k++) z[k] = 0;
    }
    d->disp_off = d->imm_off = d->rel_off = -1;
    int i = 0;
    /* legacy prefixes */
    for (;;) {
        if (i >= maxlen) return 0;
        x64_u8 b = p[i];
        if (b == 0x66) { d->opsize16 = 1; i++; continue; }
        if (b == 0x67) { d->adsize32 = 1; i++; continue; }
        if (b == 0xF0 || b == 0xF2 || b == 0xF3 || b == 0x2E || b == 0x36 || b == 0x3E || b == 0x26 || b == 0x64 || b == 0x65) { i++; continue; }
        break;
    }
    if (i >= maxlen) return 0;
    if ((p[i] & 0xF0) == 0x40) { d->rex = p[i]; i++; }
    if (i >= maxlen) return 0;
    d->prefix_len = i;
    int rexw = (d->rex & 8) != 0;
    x64_u8 op = p[i];
    int map = 0, modrm = 0, imm = 0;     /* imm: bytes; special: -1 = z (2/4), -2 = v64 (2/4/8) */
    int rel = 0;
    if (op == 0xC4 || op == 0xC5) {          /* VEX */
        if (d->rex) return 0;
        d->vex = 1;
        if (op == 0xC5) { if (i + 2 >= maxlen) return 0; map = 1; i += 2; }
        else { if (i + 3 >= maxlen) return 0; map = p[i + 1] & 0x1F; i += 3; }
        if (map < 1 || map > 3) return 0;
        op = p[i];
        d->opmap = map; d->opcode = op; i++;
        if (map == 1 && op == 0x77) { d->len = i; return i; }   /* vzeroupper/vzeroall */
        modrm = 1;
        if (map == 3) imm = 1;
        else if (map == 1 && (op == 0xC2 || op == 0xC4 || op == 0xC5 || op == 0xC6 || (op >= 0x70 && op <= 0x73))) imm = 1;
    } else if (op == 0x62) {                 /* EVEX */
        if (i + 4 >= maxlen) return 0;
        d->vex = 2;
        map = p[i + 1] & 3;
        if (map == 0) return 0;
        i += 4;
        op = p[i]; d->opmap = map; d->opcode = op; i++;
        modrm = 1;
        if (map == 3) imm = 1;
        else if (map == 1 && (op == 0xC2 || op == 0xC4 || op == 0xC5 || op == 0xC6 || (op >= 0x70 && op <= 0x73))) imm = 1;
    } else if (op == 0x0F) {
        i++;
        if (i >= maxlen) return 0;
        x64_u8 o2 = p[i];
        if (o2 == 0x38) { map = 2; i++; if (i >= maxlen) return 0; op = p[i]; i++; modrm = 1; }
        else if (o2 == 0x3A) { map = 3; i++; if (i >= maxlen) return 0; op = p[i]; i++; modrm = 1; imm = 1; }
        else {
            map = 1; op = o2; i++;
            if ((op >= 0x80 && op <= 0x8F)) { rel = 4; d->is_jcc = 1; }
            else if (op == 0x05 || op == 0x06 || op == 0x07 || op == 0x08 || op == 0x09 || op == 0x0B || op == 0x0E ||
                     (op >= 0x30 && op <= 0x37) || op == 0x77 || op == 0xA0 || op == 0xA1 || op == 0xA2 || op == 0xA8 ||
                     op == 0xA9 || op == 0xAA || (op >= 0xC8 && op <= 0xCF)) { /* no modrm */ }
            else {
                modrm = 1;
                if (op == 0x0F) imm = 1;   /* 3DNow suffix */
                if ((op >= 0x70 && op <= 0x73) || op == 0xA4 || op == 0xAC || op == 0xBA || op == 0xC2 || op == 0xC4 ||
                    op == 0xC5 || op == 0xC6) imm = 1;
            }
        }
        d->opmap = map; d->opcode = op;
    } else {
        i++;
        d->opmap = 0; d->opcode = op;
        switch (op) {
        case 0x00: case 0x01: case 0x02: case 0x03: case 0x08: case 0x09: case 0x0A: case 0x0B:
        case 0x10: case 0x11: case 0x12: case 0x13: case 0x18: case 0x19: case 0x1A: case 0x1B:
        case 0x20: case 0x21: case 0x22: case 0x23: case 0x28: case 0x29: case 0x2A: case 0x2B:
        case 0x30: case 0x31: case 0x32: case 0x33: case 0x38: case 0x39: case 0x3A: case 0x3B:
        case 0x63: case 0x84: case 0x85: case 0x86: case 0x87: case 0x88: case 0x89: case 0x8A: case 0x8B:
        case 0x8C: case 0x8D: case 0x8E: case 0x8F:
        case 0xD0: case 0xD1: case 0xD2: case 0xD3:
        case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF:
        case 0xFE: case 0xFF:
            modrm = 1; break;
        case 0x04: case 0x0C: case 0x14: case 0x1C: case 0x24: case 0x2C: case 0x34: case 0x3C:
        case 0x6A: case 0xA8: case 0xCD: case 0xE4: case 0xE5: case 0xE6: case 0xE7:
            imm = 1; break;
        case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7:
            imm = 1; break;
        case 0x05: case 0x0D: case 0x15: case 0x1D: case 0x25: case 0x2D: case 0x35: case 0x3D:
        case 0x68: case 0xA9:
            imm = -1; break;
        case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
            imm = -2; break;
        case 0x69: modrm = 1; imm = -1; break;
        case 0x6B: case 0x80: case 0x83: case 0xC0: case 0xC1: case 0xC6: modrm = 1; imm = 1; break;
        case 0x81: case 0xC7: modrm = 1; imm = -1; break;
        case 0xC2: case 0xCA: imm = 2; d->is_ret = 1; break;
        case 0xC3: case 0xCB: d->is_ret = 1; break;
        case 0xC8: imm = 3; break;
        case 0xA0: case 0xA1: case 0xA2: case 0xA3: imm = d->adsize32 ? 4 : 8; break;
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
        case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F:
            rel = 1; d->is_jcc = 1; break;
        case 0xE0: case 0xE1: case 0xE2: case 0xE3: rel = 1; d->is_jcc = 1; break;
        case 0xE8: rel = 4; d->is_call = 1; break;
        case 0xE9: rel = 4; d->is_jmp = 1; break;
        case 0xEB: rel = 1; d->is_jmp = 1; break;
        case 0xF6: modrm = 1; break;  /* imm decided after modrm */
        case 0xF7: modrm = 1; break;
        case 0x06: case 0x07: case 0x0E: case 0x16: case 0x17: case 0x1E: case 0x1F: case 0x27: case 0x2F:
        case 0x37: case 0x3F: case 0x60: case 0x61: case 0x82: case 0x9A: case 0xCE: case 0xD4: case 0xD5:
        case 0xD6: case 0xEA:
            return 0;  /* invalid in 64-bit mode */
        default: break;  /* no operands */
        }
    }
    if (modrm) {
        if (i >= maxlen) return 0;
        x64_u8 m = p[i];
        d->has_modrm = 1; d->modrm = m; d->modrm_off = i; i++;
        int mod = m >> 6, rm = m & 7, reg = (m >> 3) & 7;
        if (d->opmap == 0 && (d->opcode == 0xF6 || d->opcode == 0xF7) && reg <= 1) imm = d->opcode == 0xF6 ? 1 : -1;
        if (d->opmap == 0 && d->opcode == 0xC7 && m == 0xF8) { imm = 0; rel = 4; }   /* xbegin */
        if (mod != 3) {
            if (rm == 4) {
                if (i >= maxlen) return 0;
                x64_u8 sib = p[i]; i++;
                if (mod == 0 && (sib & 7) == 5) { d->disp_off = i; d->disp_size = 4; i += 4; }
            } else if (mod == 0 && rm == 5) {
                d->rip_rel = 1; d->disp_off = i; d->disp_size = 4; i += 4;
            }
            if (mod == 1) { d->disp_off = i; d->disp_size = 1; i += 1; }
            else if (mod == 2) { d->disp_off = i; d->disp_size = 4; i += 4; }
        }
    }
    if (imm == -1) imm = d->opsize16 && !rexw ? 2 : 4;
    else if (imm == -2) imm = rexw ? 8 : (d->opsize16 ? 2 : 4);
    if (imm) { d->imm_off = i; d->imm_size = imm; i += imm; }
    if (rel) { d->rel_off = i; d->rel_size = rel; i += rel; }
    if (i > maxlen || i > 15) return 0;
    d->len = i;
    return i;
}
