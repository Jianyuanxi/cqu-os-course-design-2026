#include "ramfs.h"
#include "heap.h"
#include "os_cpu_armv8_external.h"
#include "prt_sem.h"
#include <string.h>

#define FS_NO_PARENT 0xFFFFU

typedef struct {
    char name[FS_NAME];
    char *data;
    U32 len;
    U32 version;
    U16 parent;
    U8 type;
} FsNode;

static FsNode nodes[FS_NODES];
static U16 cwdNode;
static U32 fsVersion;
static SemHandle lock;

U32 RamFsInit(void)
{
    for (U32 i = 0; i < FS_NODES; ++i) nodes[i] = (FsNode){0};
    nodes[FS_ROOT].type = FS_NODE_DIR;
    nodes[FS_ROOT].parent = FS_NO_PARENT;
    nodes[FS_ROOT].version = 1;
    cwdNode = FS_ROOT;
    fsVersion = 1;
    return PRT_MutexCreate(&lock);
}

const char *RamFsErrStr(FsResult rc)
{
    static const char *const messages[] = {
        "ok",
        "invalid path",
        "not found",
        "directory full",
        "file too large",
        "out of memory",
        "busy",
        "already exists",
        "not a directory",
        "is a directory",
        "directory not empty",
        "path too long"
    };
    return (unsigned)rc < sizeof(messages) / sizeof(messages[0]) ? messages[rc] : "error";
}

static U32 NextVersion(void)
{
    ++fsVersion;
    if (!fsVersion) fsVersion = 1;
    return fsVersion;
}

static bool EqualN(const char *a, const char *b, U32 len)
{
    for (U32 i = 0; i < len; ++i) {
        if (a[i] != b[i]) return false;
    }
    return b[len] == 0;
}

static int CompareStr(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

static void CopyName(char dst[FS_NAME], const char *src, U32 len)
{
    for (U32 i = 0; i < len; ++i) dst[i] = src[i];
    dst[len] = 0;
}

static bool ValidSegChars(const char *s, U32 len)
{
    if (len == 0 || len >= FS_NAME) return false;
    for (U32 i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)s[i];
        if (c <= ' ' || c == '/' || c == 0x7F) return false;
    }
    return true;
}

static bool IsDot(const char *s, U32 len)
{
    return len == 1 && s[0] == '.';
}

static bool IsDotDot(const char *s, U32 len)
{
    return len == 2 && s[0] == '.' && s[1] == '.';
}

static FsResult CheckPathChars(const char *path, U32 *lenOut)
{
    if (!path || !*path) return FS_INVALID;
    U32 len = 0;
    while (path[len]) {
        unsigned char c = (unsigned char)path[len];
        if (c <= ' ' || c == 0x7F) return FS_INVALID;
        ++len;
        if (len >= FS_PATH_MAX) return FS_PATH_TOO_LONG;
    }
    if (lenOut) *lenOut = len;
    return FS_OK;
}

static U16 FindChildLocked(U16 parent, const char *name, U32 len)
{
    for (U32 i = 1; i < FS_NODES; ++i) {
        if (nodes[i].type != FS_NODE_FREE && nodes[i].parent == parent &&
            EqualN(name, nodes[i].name, len)) {
            return (U16)i;
        }
    }
    return FS_NO_PARENT;
}

static U16 AllocSlotLocked(void)
{
    for (U32 i = 1; i < FS_NODES; ++i) {
        if (nodes[i].type == FS_NODE_FREE) return (U16)i;
    }
    return FS_NO_PARENT;
}

static bool IsDescendantOrSelfLocked(U16 ancestor, U16 node)
{
    U16 cur = node;
    for (U32 guard = 0; guard < FS_NODES && cur != FS_NO_PARENT; ++guard) {
        if (cur == ancestor) return true;
        cur = nodes[cur].parent;
    }
    return false;
}

static U32 CountChildrenLocked(U16 dirIdx)
{
    U32 count = 0;
    for (U32 i = 1; i < FS_NODES; ++i) {
        if (nodes[i].type != FS_NODE_FREE && nodes[i].parent == dirIdx) ++count;
    }
    return count;
}

static FsResult BuildPathLocked(U16 nodeIdx, char *buf, U32 bufSize)
{
    if (!buf || bufSize < 2) return FS_PATH_TOO_LONG;
    if (nodeIdx == FS_ROOT) {
        buf[0] = '/';
        buf[1] = 0;
        return FS_OK;
    }
    U16 chain[FS_NODES];
    U32 depth = 0;
    U16 cur = nodeIdx;
    while (cur != FS_ROOT && cur != FS_NO_PARENT && depth < FS_NODES) {
        chain[depth++] = cur;
        cur = nodes[cur].parent;
    }
    if (cur != FS_ROOT) return FS_INVALID;
    U32 pos = 0;
    while (depth) {
        const char *seg = nodes[chain[--depth]].name;
        U32 slen = 0;
        while (seg[slen]) ++slen;
        if (pos + 1 + slen >= bufSize) return FS_PATH_TOO_LONG;
        buf[pos++] = '/';
        for (U32 i = 0; i < slen; ++i) buf[pos++] = seg[i];
    }
    buf[pos] = 0;
    return FS_OK;
}

static void FillInfoLocked(FsInfo *info)
{
    if (!info) return;
    info->version = fsVersion;
    info->maxNodes = FS_FILES;
    info->usedNodes = 0;
    info->fileCount = 0;
    info->dirCount = 0;
    for (U32 i = 1; i < FS_NODES; ++i) {
        if (nodes[i].type == FS_NODE_FREE) continue;
        ++info->usedNodes;
        if (nodes[i].type == FS_NODE_DIR) ++info->dirCount;
        else if (nodes[i].type == FS_NODE_FILE) ++info->fileCount;
    }
    if (BuildPathLocked(cwdNode, info->cwd, FS_PATH_MAX) != FS_OK) {
        info->cwd[0] = '/';
        info->cwd[1] = 0;
    }
}

static FsResult ResolveNodeLocked(const char *path, bool requireDir, U16 *outIdx)
{
    U32 len = 0;
    FsResult rc = CheckPathChars(path, &len);
    if (rc) return rc;

    U16 cur = (path[0] == '/') ? FS_ROOT : cwdNode;
    U32 i = 0;
    while (i < len) {
        while (i < len && path[i] == '/') ++i;
        if (i >= len) break;
        U32 start = i;
        while (i < len && path[i] != '/') ++i;
        U32 segLen = i - start;
        bool trailing = false;
        U32 j = i;
        while (j < len && path[j] == '/') { trailing = true; ++j; }

        if (IsDot(path + start, segLen)) {
            continue;
        }
        if (IsDotDot(path + start, segLen)) {
            if (cur != FS_ROOT) cur = nodes[cur].parent;
            continue;
        }
        if (!ValidSegChars(path + start, segLen)) return FS_INVALID;
        if (nodes[cur].type != FS_NODE_DIR) return FS_NOT_DIR;
        U16 child = FindChildLocked(cur, path + start, segLen);
        if (child == FS_NO_PARENT) return FS_MISSING;
        if (trailing && nodes[child].type != FS_NODE_DIR) return FS_NOT_DIR;
        cur = child;
    }
    if (requireDir && nodes[cur].type != FS_NODE_DIR) return FS_NOT_DIR;
    *outIdx = cur;
    return FS_OK;
}

static FsResult ResolveParentLocked(const char *path, bool isFileOp, U16 *parentOut,
                                    char nameOut[FS_NAME], bool *isRootTarget)
{
    U32 len = 0;
    FsResult rc = CheckPathChars(path, &len);
    if (rc) return rc;

    bool trailingSlash = (path[len - 1] == '/');
    while (len > 0 && path[len - 1] == '/') --len;
    if (len == 0) {
        *isRootTarget = true;
        *parentOut = FS_NO_PARENT;
        nameOut[0] = 0;
        return FS_OK;
    }
    *isRootTarget = false;

    U32 slash = len;
    while (slash > 0 && path[slash - 1] != '/') --slash;
    const char *lastSeg = path + slash;
    U32 lastLen = len - slash;

    if (IsDot(lastSeg, lastLen) || IsDotDot(lastSeg, lastLen)) return FS_INVALID;
    if (!ValidSegChars(lastSeg, lastLen)) return FS_INVALID;
    if (isFileOp && trailingSlash) return FS_NOT_DIR;

    U16 cur = (path[0] == '/') ? FS_ROOT : cwdNode;
    U32 i = 0;
    while (i < slash) {
        while (i < slash && path[i] == '/') ++i;
        if (i >= slash) break;
        U32 start = i;
        while (i < slash && path[i] != '/') ++i;
        U32 segLen = i - start;
        if (IsDot(path + start, segLen)) continue;
        if (IsDotDot(path + start, segLen)) {
            if (cur != FS_ROOT) cur = nodes[cur].parent;
            continue;
        }
        if (!ValidSegChars(path + start, segLen)) return FS_INVALID;
        if (nodes[cur].type != FS_NODE_DIR) return FS_NOT_DIR;
        U16 child = FindChildLocked(cur, path + start, segLen);
        if (child == FS_NO_PARENT) return FS_MISSING;
        if (nodes[child].type != FS_NODE_DIR) return FS_NOT_DIR;
        cur = child;
    }

    *parentOut = cur;
    CopyName(nameOut, lastSeg, lastLen);
    return FS_OK;
}

static U32 SortChildrenLocked(U16 dirIdx, U16 order[FS_NODES])
{
    U32 count = 0;
    for (U32 i = 1; i < FS_NODES; ++i) {
        if (nodes[i].type != FS_NODE_FREE && nodes[i].parent == dirIdx) {
            order[count++] = (U16)i;
        }
    }
    /* Insertion sort: directories first, then lexicographical name order. */
    for (U32 i = 1; i < count; ++i) {
        U16 key = order[i];
        bool keyDir = (nodes[key].type == FS_NODE_DIR);
        U32 j = i;
        while (j > 0) {
            U16 prev = order[j - 1];
            bool prevDir = (nodes[prev].type == FS_NODE_DIR);
            bool swap = (!prevDir && keyDir) ||
                        (prevDir == keyDir && CompareStr(nodes[prev].name, nodes[key].name) > 0);
            if (!swap) break;
            order[j] = prev;
            --j;
        }
        order[j] = key;
    }
    return count;
}

static FsResult ChangeLocked(FileOp op, const char *path, const char *text)
{
    if (op == FS_RMDIR) {
        U16 idx = FS_NO_PARENT;
        FsResult rc = ResolveNodeLocked(path, false, &idx);
        if (rc) return rc;
        if (nodes[idx].type != FS_NODE_DIR) return FS_NOT_DIR;
        if (idx == FS_ROOT || IsDescendantOrSelfLocked(idx, cwdNode)) return FS_BUSY;
        if (CountChildrenLocked(idx) > 0) return FS_NOT_EMPTY;
        nodes[idx] = (FsNode){0};
        NextVersion();
        return FS_OK;
    }

    bool isFileOp = (op != FS_MKDIR);
    U16 parent = FS_NO_PARENT;
    char name[FS_NAME];
    bool isRootTarget = false;
    FsResult rc = ResolveParentLocked(path, isFileOp, &parent, name, &isRootTarget);
    if (rc) return rc;

    if (isRootTarget) {
        if (op == FS_MKDIR) return FS_EXISTS;
        if (op == FS_DELETE) return FS_IS_DIR;
        return FS_IS_DIR;
    }

    U32 nameLen = 0;
    while (name[nameLen]) ++nameLen;
    U16 existing = FindChildLocked(parent, name, nameLen);

    if (op == FS_MKDIR) {
        if (existing != FS_NO_PARENT) return FS_EXISTS;
        U16 slot = AllocSlotLocked();
        if (slot == FS_NO_PARENT) return FS_FULL;
        nodes[slot] = (FsNode){0};
        CopyName(nodes[slot].name, name, nameLen);
        nodes[slot].parent = parent;
        nodes[slot].type = FS_NODE_DIR;
        nodes[slot].version = NextVersion();
        return FS_OK;
    }

    if (op == FS_DELETE) {
        if (existing == FS_NO_PARENT) return FS_MISSING;
        if (nodes[existing].type == FS_NODE_DIR) return FS_IS_DIR;
        if (nodes[existing].data) OsFree(nodes[existing].data);
        nodes[existing] = (FsNode){0};
        NextVersion();
        return FS_OK;
    }

    if (existing != FS_NO_PARENT && nodes[existing].type == FS_NODE_DIR) {
        return FS_IS_DIR;
    }

    if (op == FS_TOUCH && existing != FS_NO_PARENT) {
        return FS_OK;
    }

    U16 slot = existing;
    bool isNew = false;
    if (slot == FS_NO_PARENT) {
        slot = AllocSlotLocked();
        if (slot == FS_NO_PARENT) return FS_FULL;
        isNew = true;
    }

    FsNode *node = &nodes[slot];
    U32 prefix = (!isNew && op == FS_APPEND) ? node->len : 0;
    U32 len = 0;
    while (text[len]) {
        if (prefix + len >= FS_LIMIT) return FS_TOO_BIG;
        ++len;
    }

    /* Allocate before publishing. Failed writes leave the old content intact. */
    char *data = NULL;
    if (prefix + len) {
        data = OsAlloc(prefix + len + 1);
        if (!data) return FS_NOMEM;
        if (prefix) memcpy(data, node->data, prefix);
        memcpy(data + prefix, text, len + 1);
    }

    if (!isNew && node->data) OsFree(node->data);
    if (isNew) {
        *node = (FsNode){0};
        CopyName(node->name, name, nameLen);
        node->parent = parent;
        node->type = FS_NODE_FILE;
    }
    node->data = data;
    node->len = prefix + len;
    node->version = NextVersion();
    return FS_OK;
}

FsResult RamFsChange(FileOp op, const char *path, const char *text)
{
    if (!path || (unsigned)op > FS_RMDIR ||
        ((op == FS_WRITE || op == FS_APPEND) && !text)) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    /* An external task deletion must not strand a partially published node. */
    uintptr_t state = OsIntLock();
    FsResult result = ChangeLocked(op, path, (op == FS_TOUCH || op == FS_MKDIR || op == FS_RMDIR || op == FS_DELETE) ? "" : text);
    OsIntRestore(state);
    PRT_SemPost(lock);
    return result;
}

FsResult RamFsMkdirP(const char *path, char *resolvedOut, U32 outSize)
{
    U32 len = 0;
    FsResult rc = CheckPathChars(path, &len);
    if (rc) return rc;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    uintptr_t state = OsIntLock();

    U16 created[FS_NODES];
    U32 createdCount = 0;
    U16 cur = (path[0] == '/') ? FS_ROOT : cwdNode;
    U32 i = 0;
    rc = FS_OK;

    while (i < len) {
        while (i < len && path[i] == '/') ++i;
        if (i >= len) break;
        U32 start = i;
        while (i < len && path[i] != '/') ++i;
        U32 segLen = i - start;

        if (IsDot(path + start, segLen)) continue;
        if (IsDotDot(path + start, segLen)) {
            if (cur != FS_ROOT) cur = nodes[cur].parent;
            continue;
        }
        if (!ValidSegChars(path + start, segLen)) {
            rc = FS_INVALID;
            break;
        }
        if (nodes[cur].type != FS_NODE_DIR) {
            rc = FS_NOT_DIR;
            break;
        }
        U16 child = FindChildLocked(cur, path + start, segLen);
        if (child != FS_NO_PARENT) {
            if (nodes[child].type != FS_NODE_DIR) {
                rc = FS_NOT_DIR;
                break;
            }
            cur = child;
        } else {
            U16 slot = AllocSlotLocked();
            if (slot == FS_NO_PARENT) {
                rc = FS_FULL;
                break;
            }
            nodes[slot] = (FsNode){0};
            CopyName(nodes[slot].name, path + start, segLen);
            nodes[slot].parent = cur;
            nodes[slot].type = FS_NODE_DIR;
            created[createdCount++] = slot;
            cur = slot;
        }
    }

    if (rc != FS_OK) {
        while (createdCount) nodes[created[--createdCount]] = (FsNode){0};
    } else if (createdCount > 0) {
        U32 ver = NextVersion();
        for (U32 k = 0; k < createdCount; ++k) nodes[created[k]].version = ver;
    }

    if (rc == FS_OK && resolvedOut && outSize) {
        rc = BuildPathLocked(cur, resolvedOut, outSize);
    }

    OsIntRestore(state);
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsRemoveTree(const char *path)
{
    if (!path || !*path) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    uintptr_t state = OsIntLock();

    U16 target = FS_NO_PARENT;
    FsResult rc = ResolveNodeLocked(path, false, &target);
    if (rc == FS_OK) {
        if (target == FS_ROOT || IsDescendantOrSelfLocked(target, cwdNode)) {
            rc = FS_BUSY;
        } else {
            U8 marked[FS_NODES] = {0};
            marked[target] = 1;
            bool expanded = true;
            while (expanded) {
                expanded = false;
                for (U32 i = 1; i < FS_NODES; ++i) {
                    if (nodes[i].type != FS_NODE_FREE && !marked[i] && marked[nodes[i].parent]) {
                        marked[i] = 1;
                        expanded = true;
                    }
                }
            }
            for (U32 i = 1; i < FS_NODES; ++i) {
                if (!marked[i]) continue;
                if (nodes[i].data) OsFree(nodes[i].data);
                nodes[i] = (FsNode){0};
            }
            NextVersion();
        }
    }

    OsIntRestore(state);
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsMove(const char *srcPath, const char *dstPath)
{
    if (!srcPath || !dstPath) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    uintptr_t state = OsIntLock();

    U16 srcIdx = FS_NO_PARENT;
    FsResult rc = ResolveNodeLocked(srcPath, false, &srcIdx);
    if (rc == FS_OK && srcIdx == FS_ROOT) rc = FS_BUSY;

    U16 dstParent = FS_NO_PARENT;
    char dstName[FS_NAME] = {0};
    U32 dstNameLen = 0;
    bool noop = false;

    if (rc == FS_OK) {
        U16 dstIdx = FS_NO_PARENT;
        FsResult drc = ResolveNodeLocked(dstPath, false, &dstIdx);
        if (drc == FS_OK) {
            if (nodes[dstIdx].type == FS_NODE_DIR) {
                if (dstIdx == srcIdx) {
                    noop = true;
                } else if (nodes[srcIdx].parent == dstIdx) {
                    noop = true;
                } else {
                    dstParent = dstIdx;
                    while (nodes[srcIdx].name[dstNameLen]) {
                        dstName[dstNameLen] = nodes[srcIdx].name[dstNameLen];
                        ++dstNameLen;
                    }
                    dstName[dstNameLen] = 0;
                    if (FindChildLocked(dstParent, dstName, dstNameLen) != FS_NO_PARENT) {
                        rc = FS_EXISTS;
                    }
                }
            } else {
                if (dstIdx == srcIdx) noop = true;
                else rc = FS_EXISTS;
            }
        } else if (drc == FS_MISSING) {
            bool isRoot = false;
            bool isFileOp = (nodes[srcIdx].type == FS_NODE_FILE);
            rc = ResolveParentLocked(dstPath, isFileOp, &dstParent, dstName, &isRoot);
            if (rc == FS_OK) {
                if (isRoot) {
                    rc = FS_EXISTS;
                } else {
                    while (dstName[dstNameLen]) ++dstNameLen;
                    if (dstParent == nodes[srcIdx].parent && EqualN(dstName, nodes[srcIdx].name, dstNameLen)) {
                        noop = true;
                    } else if (FindChildLocked(dstParent, dstName, dstNameLen) != FS_NO_PARENT) {
                        rc = FS_EXISTS;
                    }
                }
            }
        } else {
            rc = drc;
        }
    }

    if (rc == FS_OK && !noop) {
        if (nodes[srcIdx].type == FS_NODE_DIR && IsDescendantOrSelfLocked(srcIdx, dstParent)) {
            rc = FS_INVALID;
        } else {
            nodes[srcIdx].parent = dstParent;
            CopyName(nodes[srcIdx].name, dstName, dstNameLen);
            nodes[srcIdx].version = NextVersion();
        }
    }

    OsIntRestore(state);
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsChdir(const char *path)
{
    if (!path || !*path) path = "/";
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    U16 idx = FS_NO_PARENT;
    FsResult rc = ResolveNodeLocked(path, true, &idx);
    if (rc == FS_OK) cwdNode = idx;
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsGetCwd(char *buf, U32 bufSize)
{
    if (!buf || bufSize < 2) return FS_PATH_TOO_LONG;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    FsResult rc = BuildPathLocked(cwdNode, buf, bufSize);
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsGetInfo(FsInfo *info)
{
    if (!info) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    FillInfoLocked(info);
    PRT_SemPost(lock);
    return FS_OK;
}

FsResult RamFsStat(const char *path, FsStat *out)
{
    if (!path || !out) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    U16 idx = FS_NO_PARENT;
    FsResult rc = ResolveNodeLocked(path, false, &idx);
    if (rc == FS_OK) {
        out->type = (FsNodeType)nodes[idx].type;
        out->size = nodes[idx].len;
        out->version = nodes[idx].version;
        out->childCount = (nodes[idx].type == FS_NODE_DIR) ? CountChildrenLocked(idx) : 0;
        rc = BuildPathLocked(idx, out->path, FS_PATH_MAX);
    }
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsNormalizePath(const char *path, char *out, U32 outSize)
{
    if (!path || !out || outSize < 2) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    U16 idx = FS_NO_PARENT;
    FsResult rc = ResolveNodeLocked(path, false, &idx);
    if (rc == FS_OK) rc = BuildPathLocked(idx, out, outSize);
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsVisit(const char *path, FileVisitor visitor)
{
    if (!visitor) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    FsResult result = FS_OK;
    if (!path) {
        U16 order[FS_NODES];
        U32 count = SortChildrenLocked(cwdNode, order);
        for (U32 i = 0; i < count; ++i) {
            FsNode *f = &nodes[order[i]];
            if (f->type == FS_NODE_FILE) {
                visitor(f->name, f->data ? f->data : "", f->len);
            }
        }
    } else {
        U16 idx = FS_NO_PARENT;
        result = ResolveNodeLocked(path, false, &idx);
        if (result == FS_OK) {
            if (nodes[idx].type != FS_NODE_FILE) result = FS_IS_DIR;
            else visitor(nodes[idx].name, nodes[idx].data ? nodes[idx].data : "", nodes[idx].len);
        }
    }
    PRT_SemPost(lock);
    return result;
}

FsResult RamFsReadFile(const char *path, FileReadVisitor visitor)
{
    if (!path || !visitor) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    U16 idx = FS_NO_PARENT;
    FsResult rc = ResolveNodeLocked(path, false, &idx);
    if (rc == FS_OK) {
        if (nodes[idx].type != FS_NODE_FILE) rc = FS_IS_DIR;
        else {
            char canon[FS_PATH_MAX];
            rc = BuildPathLocked(idx, canon, FS_PATH_MAX);
            if (rc == FS_OK) {
                visitor(canon, nodes[idx].version, nodes[idx].data ? nodes[idx].data : "", nodes[idx].len);
            }
        }
    }
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsListDir(const char *dirPath, EntryVisitor visitor, FsInfo *infoOut, char *canonOut, U32 canonSize)
{
    if (!visitor) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    U16 dirIdx = cwdNode;
    FsResult rc = FS_OK;
    if (dirPath && *dirPath) rc = ResolveNodeLocked(dirPath, true, &dirIdx);
    if (rc == FS_OK && canonOut && canonSize) rc = BuildPathLocked(dirIdx, canonOut, canonSize);
    if (rc == FS_OK) {
        if (infoOut) FillInfoLocked(infoOut);
        U16 order[FS_NODES];
        U32 count = SortChildrenLocked(dirIdx, order);
        for (U32 i = 0; i < count; ++i) {
            FsNode *n = &nodes[order[i]];
            visitor(n->name, (FsNodeType)n->type, n->len, 0, n->version);
        }
    }
    PRT_SemPost(lock);
    return rc;
}

FsResult RamFsTree(const char *dirPath, EntryVisitor visitor, FsInfo *infoOut, char *canonOut, U32 canonSize)
{
    if (!visitor) return FS_INVALID;
    if (PRT_SemPend(lock, OS_WAIT_FOREVER)) return FS_BUSY;
    U16 rootIdx = cwdNode;
    FsResult rc = FS_OK;
    if (dirPath && *dirPath) rc = ResolveNodeLocked(dirPath, true, &rootIdx);
    if (rc == FS_OK && canonOut && canonSize) rc = BuildPathLocked(rootIdx, canonOut, canonSize);
    if (rc == FS_OK) {
        if (infoOut) FillInfoLocked(infoOut);
        U16 nodeStack[FS_NODES];
        U8 depthStack[FS_NODES];
        U16 order[FS_NODES];
        U32 top = 0;

        U32 count = SortChildrenLocked(rootIdx, order);
        for (U32 i = count; i > 0 && top < FS_NODES; --i) {
            nodeStack[top] = order[i - 1];
            depthStack[top] = 0;
            ++top;
        }
        while (top > 0) {
            --top;
            U16 cur = nodeStack[top];
            U8 depth = depthStack[top];
            FsNode *n = &nodes[cur];
            visitor(n->name, (FsNodeType)n->type, n->len, depth, n->version);
            if (n->type == FS_NODE_DIR) {
                U32 sub = SortChildrenLocked(cur, order);
                for (U32 i = sub; i > 0 && top < FS_NODES; --i) {
                    nodeStack[top] = order[i - 1];
                    depthStack[top] = (U8)(depth + 1);
                    ++top;
                }
            }
        }
    }
    PRT_SemPost(lock);
    return rc;
}
