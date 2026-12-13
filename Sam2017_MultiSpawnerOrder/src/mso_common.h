/* mso_common.h - types and constants shared by the plugin and its test */
#ifndef MSO_COMMON_H
#define MSO_COMMON_H

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef signed int         i32;
typedef signed long long   i64;
typedef __WCHAR_TYPE__     wchar_t;   /* 16-bit on Windows targets (matches L"...") */

/* ------------------------------------------------------------------------- */
/* what the plugin uses in the program: found in the running program (by     */
/* the patterns of sigs.h and the program's type descriptions), any build    */
/* ------------------------------------------------------------------------- */
typedef struct Target {
    u64 RegisterMetaData;   /* RegisterMetaData(const INDEX64 *stream)                */
    u64 stream;             /* MultiSpawner.cpp meta data stream                      */
    u64 staticInit;         /* static initializer: RegisterMetaData(stream)           */
    u64 classGlobal;        /* CDataType *  of CMultiSpawnerProperties (0 until reg.) */
    u64 mspVtable;          /* CMultiSpawnerProperties vtable                         */
    u64 origGetTemplate;    /* vtable[0x130/8]                                        */
    u64 mseVtable;          /* CMultiSpawnerEntity vtable                             */
    u64 spawnerVtable;      /* CSpawnerEntity vtable                                  */
    u64 ctorInplace;        /* mov qword [rbx+0x8c],1   (11 bytes)                    */
    u64 ctorNew;            /* mov qword [rbx+0x8c],1   (11 bytes)                    */
    u64 ctorArray;          /* mov qword [rbx+0x0c],1   (8 bytes, rbx = obj+0x80)     */
    u64 spawnerCtorTail;    /* add rsp,0x20 / pop rbx / ret  (6 bytes)                */
    u64 HandleToPtr;        /* void *HandleToPtr(ULONG h)                             */
    u64 PtrToHandle;        /* ULONG  PtrToHandle(void *p)                            */
    u64 Warn;               /* WarningF(const char *fmt, ...)                         */
    u64 WarnStr;            /* "Multi spawner uses template entity that is not ..."   */
} Target;

/* the layout of the original stream: read in the running program (these defaults are the stream of the six known
   builds - 253 qwords, the same in all of them - for the native test) */
typedef struct Layout {
    u32 streamQwords;       /* including the terminating -1               */
    u32 idxFormat;          /* CMultiSpawnerProperties format (5)         */
    u32 idxNMembers;        /* number of members (4)                      */
    u32 idxInsert;          /* start of the ep_fRndBase member record     */
    u32 idxBoolRec;         /* start of the ep_bRandomizeTemplateOrder record */
} Layout;
static Layout g_lay = { 253, 84, 92, 129, 117 };
#define STREAM_QWORDS   g_lay.streamQwords
#define IDX_FORMAT      g_lay.idxFormat
#define IDX_NMEMBERS    g_lay.idxNMembers
#define IDX_INSERT      g_lay.idxInsert
#define IDX_BOOLREC     g_lay.idxBoolRec
#define STREAM_QWORDS_MAX 4096  /* the longest stream it takes */
#define NEW_FORMAT      6
#define NEW_MEMBER_ID   6
#define MEMBER_OFFSET   0x94
#define SEED_OFFSET     0x14c   /* in CSpawnerEntity (0x150 bytes, padding)  */

#endif
