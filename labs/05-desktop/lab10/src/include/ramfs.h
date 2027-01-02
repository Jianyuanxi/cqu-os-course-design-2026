#ifndef MINIEULER_RAMFS_H
#define MINIEULER_RAMFS_H
#include "prt_typedef.h"

#define FS_NAME     32
#define FS_LIMIT    4096
#define FS_NODES    64
#define FS_FILES    (FS_NODES - 1)
#define FS_PATH_MAX 256
#define FS_ROOT     0

typedef enum {
    FS_NODE_FREE = 0,
    FS_NODE_DIR  = 1,
    FS_NODE_FILE = 2
} FsNodeType;

typedef enum {
    FS_TOUCH,
    FS_WRITE,
    FS_APPEND,
    FS_DELETE,
    FS_MKDIR,
    FS_RMDIR
} FileOp;

typedef enum {
    FS_OK = 0,
    FS_INVALID,
    FS_MISSING,
    FS_FULL,
    FS_TOO_BIG,
    FS_NOMEM,
    FS_BUSY,
    FS_EXISTS,
    FS_NOT_DIR,
    FS_IS_DIR,
    FS_NOT_EMPTY,
    FS_PATH_TOO_LONG
} FsResult;

typedef void (*FileVisitor)(const char *name, const char *data, U32 bytes);
typedef void (*FileReadVisitor)(const char *canonPath, U32 version, const char *data, U32 bytes);
typedef void (*EntryVisitor)(const char *name, FsNodeType type, U32 bytes, U32 depth, U32 version);

typedef struct {
    char path[FS_PATH_MAX];
    FsNodeType type;
    U32 size;
    U32 version;
    U32 childCount;
} FsStat;

typedef struct {
    U32 version;
    U32 usedNodes;
    U32 maxNodes;
    U32 fileCount;
    U32 dirCount;
    char cwd[FS_PATH_MAX];
} FsInfo;

U32 RamFsInit(void);
const char *RamFsErrStr(FsResult rc);
FsResult RamFsChange(FileOp op, const char *path, const char *text);
FsResult RamFsMkdirP(const char *path, char *resolvedOut, U32 outSize);
FsResult RamFsRemoveTree(const char *path);
FsResult RamFsMove(const char *srcPath, const char *dstPath);
FsResult RamFsChdir(const char *path);
FsResult RamFsGetCwd(char *buf, U32 bufSize);
FsResult RamFsGetInfo(FsInfo *info);
FsResult RamFsStat(const char *path, FsStat *out);
FsResult RamFsNormalizePath(const char *path, char *out, U32 outSize);
/* Visitor runs while holding the lock. NULL path visits files in current directory. */
FsResult RamFsVisit(const char *path, FileVisitor visitor);
/* Reads a single file along with its node version and canonical path while holding the lock. */
FsResult RamFsReadFile(const char *path, FileReadVisitor visitor);
/* Lists direct entries of dirPath (or cwd if NULL/empty), dirs first then files, sorted by name. */
FsResult RamFsListDir(const char *dirPath, EntryVisitor visitor, FsInfo *infoOut, char *canonOut, U32 canonSize);
/* Walks subtree under dirPath (or cwd if NULL/empty) iteratively, dirs first then files, sorted by name. */
FsResult RamFsTree(const char *dirPath, EntryVisitor visitor, FsInfo *infoOut, char *canonOut, U32 canonSize);
#endif
