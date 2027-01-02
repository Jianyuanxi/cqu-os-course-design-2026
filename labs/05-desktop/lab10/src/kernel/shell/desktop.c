/* Optional serial desktop transport. No host filesystem or direct memory access.
 * One ShellTask owns the staging buffer. Only a complete upload reaches RAMFS. */
#include "ramfs.h"
#include "prt_shell.h"
#include "prt_tick.h"
#include "heap.h"
#include <string.h>

extern U32 UartPrintf(const char *, ...);
extern void UartPutChar(unsigned char);
extern void OsDisplayTasksInfo(U32);
extern ShellCB g_shellCB;

static char staged[FS_LIMIT + 1];
static U32 length;
static bool writing;

static void SyncShellCwd(void)
{
    if (RamFsGetCwd(g_shellCB.shellWorkingDirectory, PATH_MAX) != FS_OK) {
        g_shellCB.shellWorkingDirectory[0] = '/';
        g_shellCB.shellWorkingDirectory[1] = 0;
    }
}

static void OutputData(const char *canonPath, U32 version, const char *data, U32 size)
{
    static const char digits[] = "0123456789abcdef";
    UartPrintf("data %u ", version);
    for (U32 i = 0; i < size; ++i) {
        unsigned char c = data[i];
        UartPutChar(digits[c >> 4]);
        UartPutChar(digits[c & 15]);
    }
}

static void EmitListEntry(const char *name, FsNodeType type, U32 size, U32 depth, U32 version)
{
    UartPrintf("\n%c\t%u\t%u\t%s", type == FS_NODE_DIR ? 'd' : 'f', size, version, name);
}

static void EmitTreeEntry(const char *name, FsNodeType type, U32 size, U32 depth, U32 version)
{
    UartPrintf("\n%u\t%c\t%u\t%u\t%s", depth, type == FS_NODE_DIR ? 'd' : 'f', size, version, name);
}

static void PrintErr(FsResult rc)
{
    UartPrintf("err %u %s", (unsigned)rc, RamFsErrStr(rc));
}

static void PrintOkPath(const char *path)
{
    FsInfo info;
    if (RamFsGetInfo(&info) == FS_OK) {
        UartPrintf("ok %u %s", info.version, path ? path : info.cwd);
    } else {
        UartPrintf("ok 0 /");
    }
}

static int Nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static void HandleListOrTree(bool isTree, const char *path)
{
    const char *target = (path && *path) ? path : ".";
    FsStat st;
    FsResult rc = RamFsStat(target, &st);
    if (rc) { PrintErr(rc); return; }
    if (st.type != FS_NODE_DIR) { PrintErr(FS_NOT_DIR); return; }
    FsInfo info;
    if (RamFsGetInfo(&info) != FS_OK) { PrintErr(FS_BUSY); return; }
    UartPrintf("%s %u %u %u %u %u %s",
               isTree ? "tree" : "dir",
               info.version, info.usedNodes, info.maxNodes, info.fileCount, info.dirCount,
               st.path);
    if (isTree) RamFsTree(target, EmitTreeEntry, NULL, NULL, 0);
    else RamFsListDir(target, EmitListEntry, NULL, NULL, 0);
}

void DesktopCommand(char *line, U32 n)
{
    if (n == 2 && line[1] == 's') {
        struct HeapStats h = OsHeapStats();
        FsInfo info;
        if (RamFsGetInfo(&info) != FS_OK) {
            info = (FsInfo){0};
            info.maxNodes = FS_FILES;
            info.cwd[0] = '/';
        }
        UartPrintf("state %lu %u %u %u %u %u %u %u %u %u %u %u\ncwd %s",
                   (unsigned long)PRT_TickGetCount(),
                   h.total, h.used, h.available, h.largest, h.peak, h.allocations,
                   info.version, info.usedNodes, info.maxNodes, info.fileCount, info.dirCount,
                   info.cwd);
        OsDisplayTasksInfo(2);
        return;
    }
    if ((n == 2 || (n > 3 && line[2] == ' ')) && (line[1] == 'l' || line[1] == 't')) {
        HandleListOrTree(line[1] == 't', n > 3 ? line + 3 : NULL);
        return;
    }
    if (n == 2 && line[1] == 'b') {
        writing = true;
        length = 0;
        UartPrintf("ok");
        return;
    }
    if (writing && line[1] == '+' && n % 2 == 0 && length + (n - 2)/2 <= FS_LIMIT) {
        for (U32 i = 2; i < n; i += 2) {
            int a = Nibble(line[i]), b = Nibble(line[i+1]);
            if (a < 0 || b < 0 || (!a && !b)) {
                writing = false;
                UartPrintf("invalid");
                return;
            }
            staged[length++] = (char)((a << 4) | b);
        }
        UartPrintf("ok");
        return;
    }
    if (n > 3 && line[2] == ' ' && line[1] == 'r') {
        FsResult rc = RamFsReadFile(line + 3, OutputData);
        if (rc == FS_MISSING) UartPrintf("missing");
        else if (rc) PrintErr(rc);
        return;
    }
    if (n > 3 && line[2] == ' ' && line[1] == 'i') {
        FsStat st;
        FsResult rc = RamFsStat(line + 3, &st);
        if (rc) PrintErr(rc);
        else UartPrintf("stat %c %u %u %u %s",
                        st.type == FS_NODE_DIR ? 'd' : 'f',
                        st.size, st.version, st.childCount, st.path);
        return;
    }
    if (n > 3 && line[2] == ' ' && line[1] == 'c') {
        FsResult rc = RamFsChdir(line + 3);
        if (rc) PrintErr(rc);
        else {
            SyncShellCwd();
            PrintOkPath(g_shellCB.shellWorkingDirectory);
        }
        return;
    }
    if (n > 3 && line[2] == ' ' && line[1] == 'm') {
        FsResult rc = RamFsChange(FS_MKDIR, line + 3, NULL);
        if (rc) PrintErr(rc);
        else {
            FsStat st;
            if (RamFsStat(line + 3, &st) == FS_OK) PrintOkPath(st.path);
            else PrintOkPath(line + 3);
        }
        return;
    }
    if (n > 3 && line[2] == ' ' && line[1] == 'M') {
        char resolved[FS_PATH_MAX];
        FsResult rc = RamFsMkdirP(line + 3, resolved, sizeof(resolved));
        if (rc) PrintErr(rc);
        else PrintOkPath(resolved);
        return;
    }
    if (n > 3 && line[2] == ' ' && (line[1] == 'f' || line[1] == 'd' || line[1] == 'R')) {
        FsResult rc = line[1] == 'R' ? RamFsRemoveTree(line + 3)
                    : line[1] == 'd' ? RamFsChange(FS_RMDIR, line + 3, NULL)
                                     : RamFsChange(FS_DELETE, line + 3, NULL);
        if (rc) PrintErr(rc);
        else PrintOkPath(NULL);
        return;
    }
    if (n > 3 && line[2] == ' ' && line[1] == 'v') {
        char *src = line + 3;
        char *dst = src;
        while (*dst && *dst != ' ') ++dst;
        if (!*dst) {
            UartPrintf("invalid");
            return;
        }
        *dst++ = 0;
        if (!*src || !*dst) {
            UartPrintf("invalid");
            return;
        }
        FsResult rc = RamFsMove(src, dst);
        if (rc) PrintErr(rc);
        else {
            SyncShellCwd();
            PrintOkPath(g_shellCB.shellWorkingDirectory);
        }
        return;
    }
    if (writing && n > 3 && line[1] == 'w' && line[2] == ' ') {
        staged[length] = 0;
        FsResult rc = RamFsChange(FS_WRITE, line + 3, staged);
        if (rc == FS_OK) {
            FsInfo info;
            FsStat st;
            if (RamFsGetInfo(&info) == FS_OK && RamFsStat(line + 3, &st) == FS_OK) {
                UartPrintf("saved 0 %u %u %s", info.version, st.version, st.path);
            } else {
                UartPrintf("saved 0");
            }
        } else {
            UartPrintf("saved %u", (unsigned)rc);
        }
    } else UartPrintf("invalid");
    writing = false;
}
