/* Ghost Pager - see README.md. Mailbox layout: src/game/practice/ghost_mbx.h */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EXPORT __declspec(dllexport)
#define MBX_PHYS   0x538000u
#define MBX_MAGIC  0x474D4258u
#define PAGE       64
#define PAGED_MARK 0x50414745u          /* 'PAGE' in errCode: more pages exist */
#define MAX_FILES  2048

enum { W_MAGIC, W_SEQ, W_CMD, W_STATUS, W_REGION, W_INDEX, W_DATA, W_LEN, W_COUNT, W_ERR };

typedef struct { void *f[28]; } RSP_INFO;   /* f[1]: MemoryBswaped, f[2]: RDRAM */

typedef struct { char name[16]; unsigned level, stars, frames, method; } Ghost;

static HMODULE sSelf, sInner;
static unsigned char *sRdram;
static char sPluginDir[MAX_PATH], sGhostDir[MAX_PATH];
static Ghost sList[MAX_FILES];
static int sCount;

static FARPROC inner(const char *fn) {
    if (!sInner) {
        char path[MAX_PATH];
        snprintf(path, sizeof(path), "%s\\ghost_bridge_inner.dll", sPluginDir);
        sInner = LoadLibraryA(path);
    }
    return sInner ? GetProcAddress(sInner, fn) : NULL;
}

/* ghost_dir from ghost_bridge.ini, else <Project64>\emu_ghosts */
static void find_ghost_dir(void) {
    char path[MAX_PATH], line[512];
    FILE *f;
    char *p;

    snprintf(sGhostDir, sizeof(sGhostDir), "%s\\..\\emu_ghosts", sPluginDir);
    snprintf(path, sizeof(path), "%s\\ghost_bridge.ini", sPluginDir);
    if (!(f = fopen(path, "r"))) return;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "ghost_dir=", 10)) continue;
        for (p = line + strlen(line); p > line + 10 && (unsigned char) p[-1] <= ' '; ) *--p = 0;
        if (line[10]) snprintf(sGhostDir, sizeof(sGhostDir), "%s", line + 10);
    }
    fclose(f);
}

static void add_file(const char *dir, const char *name, int sub) {
    char path[MAX_PATH];
    unsigned char h[36];
    FILE *f;
    Ghost *g;
    size_t got;

    if (sCount >= MAX_FILES || strlen(name) > 15) return;
    snprintf(path, sizeof(path), "%s\\%s", dir, name);
    if (!(f = fopen(path, "rb"))) return;
    got = fread(h, 1, sizeof(h), f);
    fclose(f);
    if (got != sizeof(h) || memcmp(h, "UHG1", 4)) return;

    g = &sList[sCount++];
    memset(g, 0, sizeof(*g));
    strcpy(g->name, name);
    g->level  = h[24];
    g->stars  = h[7];
    g->frames = (h[32] << 8) | h[33];
    g->method = h[34] | (sub ? 0x100u : 0u);
}

static int by_name(const void *a, const void *b) {
    return _stricmp((const char *) a, (const char *) b);
}

/* names of the .uhg files (dirs = 0) or sub-folders (dirs = 1) of dir, sorted */
static int names(const char *dir, int dirs, char (*out)[64], int max) {
    char pat[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    int n = 0;

    snprintf(pat, sizeof(pat), "%s\\%s", dir, dirs ? "*" : "*.uhg");
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        int isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (isDir != dirs || fd.cFileName[0] == '.' || strlen(fd.cFileName) > 63) continue;
        if (n < max) strcpy(out[n++], fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    qsort(out, n, 64, by_name);
    return n;
}

static void scan(const char *region) {
    static char files[MAX_FILES][64], folders[64][64];
    char root[MAX_PATH], dir[MAX_PATH];
    int i, j, n, nd;

    sCount = 0;
    snprintf(root, sizeof(root), "%s\\%s", sGhostDir, region);
    n = names(root, 0, files, MAX_FILES);
    for (i = 0; i < n; i++) add_file(root, files[i], 0);
    nd = names(root, 1, folders, 64);
    for (j = 0; j < nd; j++) {
        snprintf(dir, sizeof(dir), "%s\\%s", root, folders[j]);
        n = names(dir, 0, files, MAX_FILES);
        for (i = 0; i < n; i++) add_file(dir, files[i], 1);
    }
}

/* Answer a pending LIST before the Ghost Bridge gets to see it. */
static void service_list(void) {
    volatile unsigned *m;
    unsigned char *entry;
    unsigned first, i, k, n;

    if (!sRdram) return;
    m = (volatile unsigned *) (sRdram + MBX_PHYS);
    if (m[W_MAGIC] != MBX_MAGIC || m[W_CMD] != 2 || m[W_STATUS] != 1) return;

    first = m[W_INDEX];
    if (first == 0) {
        scan(m[W_REGION] == 'J' ? "JP" : m[W_REGION] == 'E' ? "EU" : "US");
    }
    n = (first < (unsigned) sCount) ? (unsigned) sCount - first : 0;
    if (n > PAGE) n = PAGE;

    entry = sRdram + MBX_PHYS + 0x38;
    for (i = 0; i < n; i++, entry += 32) {
        const Ghost *g = &sList[first + i];
        for (k = 0; k < 16; k++) {                  /* bytes are word-swapped */
            sRdram[(MBX_PHYS + 0x38 + i * 32 + k) ^ 3] = (unsigned char) g->name[k];
        }
        ((unsigned *) entry)[4] = g->level;
        ((unsigned *) entry)[5] = g->stars;
        ((unsigned *) entry)[6] = g->frames;
        ((unsigned *) entry)[7] = g->method;
    }
    m[W_COUNT]  = n;
    m[W_ERR]    = PAGED_MARK;
    m[W_STATUS] = 2;                                /* done, written last */
}

EXPORT void InitiateRSP(RSP_INFO info, DWORD *cycles) {
    void (*f)(RSP_INFO, DWORD *) = (void (*)(RSP_INFO, DWORD *)) inner("InitiateRSP");
    sRdram = (unsigned char *) info.f[2];
    find_ghost_dir();
    if (f) f(info, cycles);
}

EXPORT DWORD DoRspCycles(DWORD cycles) {
    static DWORD (*f)(DWORD);
    if (!f) f = (DWORD (*)(DWORD)) inner("DoRspCycles");
    service_list();
    return f ? f(cycles) : cycles;
}

#define FORWARD(name, params, args)                          \
    EXPORT void name params {                                \
        void (*f) params = (void (*) params) inner(#name);   \
        if (f) f args;                                       \
    }
FORWARD(GetDllInfo, (void *info), (info))
FORWARD(CloseDLL, (void), ())
FORWARD(DllAbout, (HWND parent), (parent))
FORWARD(DllConfig, (HWND parent), (parent))
FORWARD(DllTest, (HWND parent), (parent))

EXPORT void RomClosed(void) {
    void (*f)(void) = (void (*)(void)) inner("RomClosed");
    sRdram = NULL;
    if (f) f();
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char *slash;
        sSelf = inst;
        GetModuleFileNameA(sSelf, sPluginDir, sizeof(sPluginDir));
        if ((slash = strrchr(sPluginDir, '\\'))) *slash = 0;
    }
    return TRUE;
}
