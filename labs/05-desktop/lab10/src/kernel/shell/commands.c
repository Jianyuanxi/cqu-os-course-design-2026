#include "prt_task.h"
#include "prt_tick.h"
#include "prt_shell.h"
#include "ramfs.h"
#include "heap.h"

extern U32 UartPrintf(const char *format, ...);
extern void TestPutc(unsigned char ch);
extern void OsDisplayTasksInfo(U32 mode);
extern void OsDisplayCurTick(void);
extern void OsMmuInfo(void);
extern ShellCB g_shellCB;

static bool Is(const char *text, const char *literal)
{
    while (*text && *text == *literal) { ++text; ++literal; }
    return *text == *literal;
}

/* Consume one token. Keep the remainder untouched for file content. */
static char *Take(char **rest)
{
    char *word = *rest;
    while (**rest && **rest != ' ') ++*rest;
    if (**rest) {
        **rest = 0;
        ++*rest;
    }
    return word;
}

static bool Number(const char *s, U32 max, U32 *result)
{
    if (!*s) return false;
    U64 n = 0;
    while (*s) {
        if (*s < '0' || *s > '9') return false;
        n = n * 10 + (*s++ - '0');
        if (n > max) return false;
    }
    *result = n;
    return true;
}

static void SyncShellCwd(void)
{
    if (RamFsGetCwd(g_shellCB.shellWorkingDirectory, PATH_MAX) != FS_OK) {
        g_shellCB.shellWorkingDirectory[0] = '/';
        g_shellCB.shellWorkingDirectory[1] = 0;
    }
}

static void PeriodicWorker(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    for (;;) {
        U64 start = PRT_TickGetCount();
        while (PRT_TickGetCount() == start) asm volatile("yield");
        PRT_TaskDelay(20);
    }
}

static void Create(char *args)
{
    char *name = Take(&args);
    U32 len = 0, priority = 30;
    while (name[len]) ++len;
    if (!len || len >= OS_TSK_NAME_LEN || (*args && !Number(args, 62, &priority))) {
        UartPrintf("\nusage: create NAME [0..62] (name: 1..15 bytes)");
        return;
    }
    struct TskInitParam p = {0};
    p.taskEntry = PeriodicWorker;
    p.name = name;
    p.taskPrio = priority;
    p.stackSize = 4096;
    TskHandle pid;
    U32 rc = PRT_TaskCreate(&pid, &p);
    if (!rc) {
        rc = PRT_TaskResume(pid);
        if (rc) PRT_TaskDelete(pid);
    }
    if (rc) UartPrintf("\ncreate failed: %x", rc);
    else UartPrintf("\ncreated pid=%u name=%s priority=%u", pid, name, priority);
}

static void ChangeTask(bool kill, char *args)
{
    U32 pid, priority;
    char *id = Take(&args);
    if (!Number(id, UINT32_MAX, &pid) || (kill ? *args != 0 : !Number(args, 62, &priority))) {
        UartPrintf(kill ? "\nusage: kill PID" : "\nusage: prio PID 0..62");
        return;
    }
    U32 rc = kill ? PRT_TaskDelete(pid) : PRT_TaskSetPriority(pid, priority);
    if (rc == OS_ERRNO_TSK_OPERATE_IDLE) UartPrintf("\nprotected task");
    else if (rc == OS_ERRNO_TSK_ID_INVALID) UartPrintf("\ninvalid pid");
    else if (rc) UartPrintf("\ntask error: %x", rc);
    else if (kill) UartPrintf("\nkilled pid=%u", pid);
    else UartPrintf("\npid=%u priority=%u", pid, priority);
}

static void ListEntry(const char *name, FsNodeType type, U32 size, U32 depth, U32 version)
{
    if (type == FS_NODE_DIR) UartPrintf("\nDIR\t%s/", name);
    else UartPrintf("\n%u\t%s", size, name);
}

static void TreeEntry(const char *name, FsNodeType type, U32 size, U32 depth, U32 version)
{
    TestPutc('\n');
    for (U32 i = 0; i < depth; ++i) UartPrintf("  ");
    if (type == FS_NODE_DIR) UartPrintf("%s/", name);
    else UartPrintf("%s (%u)", name, size);
}

static void PrintFile(const char *name, const char *data, U32 size)
{
    TestPutc('\n');
    for (U32 i = 0; i < size; ++i) TestPutc(data[i]);
}

static void FileCommand(const char *cmd, char *args)
{
    bool isLs = Is(cmd, "ls");
    bool isTree = Is(cmd, "tree");
    bool isCat = Is(cmd, "cat");
    bool isCd = Is(cmd, "cd");
    bool isMkdir = Is(cmd, "mkdir");
    bool isRmdir = Is(cmd, "rmdir");
    bool isRm = Is(cmd, "rm");
    bool isMv = Is(cmd, "mv");
    bool isStat = Is(cmd, "stat");
    bool isText = Is(cmd, "write") || Is(cmd, "append");

    if (isLs || isTree) {
        char *path = Take(&args);
        if (*args) {
            UartPrintf("\ninvalid file arguments (see help)");
            return;
        }
        FsStat st;
        const char *target = *path ? path : ".";
        FsResult rc = RamFsStat(target, &st);
        if (rc) {
            UartPrintf("\n%s", RamFsErrStr(rc));
            return;
        }
        if (st.type != FS_NODE_DIR) {
            UartPrintf("\n%s", RamFsErrStr(FS_NOT_DIR));
            return;
        }
        if (isLs) {
            if (Is(st.path, "/")) UartPrintf("\nBytes\tName (RAM)");
            else UartPrintf("\nBytes\tName (%s)", st.path);
            rc = RamFsListDir(target, ListEntry, NULL, NULL, 0);
        } else {
            UartPrintf("\n%s", st.path);
            rc = RamFsTree(target, TreeEntry, NULL, NULL, 0);
        }
        if (rc) UartPrintf("\n%s", RamFsErrStr(rc));
        return;
    }

    if (isCd) {
        char *path = Take(&args);
        if (*args) {
            UartPrintf("\nusage: cd [PATH]");
            return;
        }
        FsResult rc = RamFsChdir(*path ? path : "/");
        if (rc) UartPrintf("\n%s", RamFsErrStr(rc));
        else {
            SyncShellCwd();
            UartPrintf("\n%s", g_shellCB.shellWorkingDirectory);
        }
        return;
    }

    if (isMkdir) {
        bool parents = false;
        char *first = Take(&args);
        if (Is(first, "-p")) {
            parents = true;
            first = Take(&args);
        }
        if (!*first || *args) {
            UartPrintf("\nusage: mkdir [-p] PATH");
            return;
        }
        FsResult rc = parents ? RamFsMkdirP(first, NULL, 0) : RamFsChange(FS_MKDIR, first, NULL);
        UartPrintf("\n%s", RamFsErrStr(rc));
        return;
    }

    if (isRm) {
        bool recursive = false;
        char *first = Take(&args);
        if (Is(first, "-r")) {
            recursive = true;
            first = Take(&args);
        }
        if (!*first || *args) {
            UartPrintf("\nusage: rm [-r] PATH");
            return;
        }
        FsResult rc = recursive ? RamFsRemoveTree(first) : RamFsChange(FS_DELETE, first, NULL);
        UartPrintf("\n%s", RamFsErrStr(rc));
        return;
    }

    if (isMv) {
        char *src = Take(&args);
        char *dst = Take(&args);
        if (!*src || !*dst || *args) {
            UartPrintf("\nusage: mv SRC DST");
            return;
        }
        FsResult rc = RamFsMove(src, dst);
        if (!rc) SyncShellCwd();
        UartPrintf("\n%s", RamFsErrStr(rc));
        return;
    }

    if (isStat) {
        char *path = Take(&args);
        if (!*path || *args) {
            UartPrintf("\nusage: stat PATH");
            return;
        }
        FsStat st;
        FsResult rc = RamFsStat(path, &st);
        if (rc) UartPrintf("\n%s", RamFsErrStr(rc));
        else if (st.type == FS_NODE_DIR) {
            UartPrintf("\ndir %s entries=%u version=%u", st.path, st.childCount, st.version);
        } else {
            UartPrintf("\nfile %s bytes=%u version=%u", st.path, st.size, st.version);
        }
        return;
    }

    char *path = Take(&args);
    if (!*path || (!isText && *args)) {
        UartPrintf("\ninvalid file arguments (see help)");
        return;
    }
    FsResult rc;
    if (isCat) {
        rc = RamFsVisit(path, PrintFile);
    } else if (isRmdir) {
        rc = RamFsChange(FS_RMDIR, path, NULL);
    } else {
        FileOp op = Is(cmd, "touch") ? FS_TOUCH : Is(cmd, "append") ? FS_APPEND : FS_WRITE;
        rc = RamFsChange(op, path, args);
    }
    if (rc || !isCat) UartPrintf("\n%s", RamFsErrStr(rc));
}

void RunCommand(char *line, U32 length)
{
    char *args = line;
    bool bare = true;
    for (U32 i = 0; i < length; ++i) {
        if (line[i] == ' ') { bare = false; break; }
    }
    char *cmd = Take(&args);
    if (Is(cmd, "help") && bare) {
        UartPrintf("\nhelp    show this list\nTasks   top | ps | stats | create NAME [PRIO] | kill PID | prio PID N"
                   "\n        priority 0..62 (lower runs first), Shell and Idle protected"
                   "\nTime    tick | sleep N (0..10000 ticks, 0 yields)"
                   "\nMemory  free | mmu"
                   "\nRAM FS  pwd | cd [PATH] | ls [PATH] | tree [PATH] | stat PATH"
                   "\n        mkdir [-p] PATH | rmdir PATH | mv SRC DST"
                   "\n        touch PATH | cat PATH | rm [-r] PATH"
                   "\n        write PATH TEXT | append PATH TEXT (lost on reboot)");
    } else if (Is(cmd, "top") && bare) OsDisplayTasksInfo(0);
    else if (Is(cmd, "stats") && bare) OsDisplayTasksInfo(1);
    else if (Is(cmd, "ps") && bare) OsDisplayTasksInfo(2);
    else if (Is(cmd, "tick") && bare) OsDisplayCurTick();
    else if (Is(cmd, "pwd") && bare) {
        char cwd[FS_PATH_MAX];
        FsResult rc = RamFsGetCwd(cwd, sizeof(cwd));
        UartPrintf("\n%s", rc ? RamFsErrStr(rc) : cwd);
    } else if (Is(cmd, "sleep")) {
        U32 ticks;
        if (!Number(args, 10000, &ticks)) {
            UartPrintf("\nusage: sleep <0..10000 ticks>");
            return;
        }
        U64 start = PRT_TickGetCount();
        U32 rc = PRT_TaskDelay(ticks);
        if (rc) UartPrintf("\nsleep failed: %x", rc);
        else UartPrintf("\nsleep requested=%u elapsed=%lu ticks", ticks,
                        (unsigned long)(PRT_TickGetCount() - start));
    } else if (Is(cmd, "create")) Create(args);
    else if (Is(cmd, "kill") || Is(cmd, "prio")) ChangeTask(Is(cmd, "kill"), args);
    else if (Is(cmd, "free") && bare) {
        struct HeapStats h = OsHeapStats();
        UartPrintf("\nHeap bytes: total=%u used=%u free=%u largest=%u peak=%u blocks=%u",
                   h.total, h.used, h.available, h.largest, h.peak, h.allocations);
    } else if (Is(cmd, "mmu") && bare) OsMmuInfo();
    else if (Is(cmd, "ls") || Is(cmd, "tree") || Is(cmd, "cd") || Is(cmd, "stat") ||
             Is(cmd, "mkdir") || Is(cmd, "rmdir") || Is(cmd, "mv") ||
             Is(cmd, "cat") || Is(cmd, "touch") || Is(cmd, "rm") ||
             Is(cmd, "write") || Is(cmd, "append")) FileCommand(cmd, args);
    else UartPrintf("\nunknown command");
}
