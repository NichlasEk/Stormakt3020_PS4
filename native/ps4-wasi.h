#include <dirent.h>
#undef d_fileno
#define d_ino d_fileno

#include <sys/stat.h>
#include <stddef.h>
#include <stdint.h>
/* Orbis uses FreeBSD's 32-bit inode/device and 16-bit mode/link fields. */
struct StormaktOrbisStat {
    uint32_t dev, ino;
    uint16_t mode, links;
    uint32_t uid, gid, rdev;
    struct timespec access, modification, change;
    int64_t size, blocks;
    uint32_t blockSize, flags, generation, spare;
    struct timespec birth;
};
_Static_assert(offsetof(struct StormaktOrbisStat, size)==72, "Orbis stat ABI");
extern int nativeFdStat(int, struct StormaktOrbisStat *) __asm__("fstat");
extern int nativePathStat(const char *, struct StormaktOrbisStat *) __asm__("stat");
static inline void convertStat(struct stat *out,const struct StormaktOrbisStat *in) {
    *out=(struct stat){.st_dev=in->dev,.st_ino=in->ino,.st_mode=in->mode,
        .st_nlink=in->links,.st_uid=in->uid,.st_gid=in->gid,.st_rdev=in->rdev,
        .st_size=in->size,.st_blocks=in->blocks,.st_blksize=in->blockSize,
        .st_atim=in->access,.st_mtim=in->modification,.st_ctim=in->change};
}
static inline int portFdStat(int fd,struct stat *out) {
    struct StormaktOrbisStat s;
    int rc=nativeFdStat(fd,&s);
    if (!rc) convertStat(out,&s);
    return rc;
}
static inline int portPathStat(const char *path,struct stat *out) {
    struct StormaktOrbisStat s;
    int rc=nativePathStat(path,&s);
    if (!rc) convertStat(out,&s);
    return rc;
}
#define fstat(fd,out) portFdStat(fd,out)
#define stat(path,out) portPathStat(path,out)
