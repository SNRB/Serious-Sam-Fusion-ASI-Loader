/* patches.inc - the code Sam2017_LoadUnsigned.asi changes, as byte signatures
   (WC = a byte that differs between builds). See sig_common.h for the struct.

     main       stream credential check (editor + game)   } load assets missing
     secondary  signature-context gate  (editor + game)   } the editor signature
     licensed   "Cannot unshare licensed resource." gate (editor) = unshare      */

static const u16 sig_main[] = {
    0x41,0xBF,0x01,0x00,0x00,0x00, 0x44,0x39,0x67,0x38, 0x0F,0x84,WC,WC,WC,WC,
    0x45,0x85,0xFF, 0x0F,0x85,WC,WC,WC,WC, 0x44,0x39,0x67,0x70, 0x75 };
static const u16 sig_secondary[] = {
    0x83,0xC0,0xFE, 0x83,0xF8,0x02, 0x76,WC };
static const u16 sig_licensed[] = {
    0x85,0xC0, 0x74,0x11, 0x48,0x8D,0x0D,WC,WC,WC,WC, 0xE8,WC,WC,WC,WC,
    0xE9,0x05,0x01,0x00,0x00 };

#define SIGN(a) (a), (u32)(sizeof(a)/sizeof((a)[0]))

static const Patch g_patches[] = {
    { L"stream credential check", SIGN(sig_main),      16, 9, PK_MAIN_JMP32, SCOPE_EDITOR | SCOPE_GAME },
    { L"signature-context gate",  SIGN(sig_secondary),  6, 2, PK_FLIP_JMP,   SCOPE_EDITOR | SCOPE_GAME },
    { L"licensed-resource gate",  SIGN(sig_licensed),   2, 2, PK_FLIP_JMP,   SCOPE_EDITOR },
};
