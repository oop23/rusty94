// The data travel as one file, assets.pak: opening a file by itself costs the card of the Vita some ms every time.
#include "pak.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

extern "C" {
SceUID __real_sceIoOpen(const char* file, int flags, SceMode mode);
int __real_sceIoClose(SceUID fd);
SceSSize __real_sceIoRead(SceUID fd, void* data, SceSize size);
SceOff __real_sceIoLseek(SceUID fd, SceOff offset, int whence);
long __real_sceIoLseek32(SceUID fd, long offset, int whence);
int __real_sceIoGetstat(const char* file, SceIoStat* stat);
int __real_sceIoGetstatByFd(SceUID fd, SceIoStat* stat);
}

namespace {

constexpr int kMaxVirtualFds = 64;
constexpr int kVirtualFdBase = 0x5A000000;

struct PakEntry {
    uint64_t offset = 0;
    uint64_t size = 0;
};

struct VirtualFd {
    bool used = false;
    uint64_t offset = 0;
    uint64_t size = 0;
    uint64_t pos = 0;
};

SceUID g_pakFd = -1;
bool g_pakReady = false;
SceKernelLwMutexWork g_pakMutex{};
bool g_mutexInit = false;
std::unordered_map<std::string, PakEntry> g_index;
VirtualFd g_fds[kMaxVirtualFds]{};

inline bool isVirtualFd(SceUID fd) {
    return fd >= kVirtualFdBase && fd < (kVirtualFdBase + kMaxVirtualFds);
}

// Normalizes "app0:assets/..." or "app0:/assets/..." (resolving ".." and backslashes, lowercased)
// into "assets/...". Returns false for any non-asset path (e.g. ux0:data/..., tty0:, eboot.bin).
bool normalizeAssetPath(const char* raw, std::string& out) {
    if (!raw || !*raw) return false;
    const char* p = raw;
    if (std::strncmp(p, "app0:", 5) == 0) {
        p += 5;
        while (*p == '/' || *p == '\\') ++p;
    } else if (std::strchr(p, ':') != nullptr) {
        return false; // other Vita device (ux0:, ur0:, tty0:, etc.)
    } else {
        while (*p == '/' || *p == '\\') ++p;
        if (p[0] == '.' && (p[1] == '/' || p[1] == '\\')) p += 2;
    }

    // Quick prefix filter before building path components
    if (std::tolower((unsigned char)p[0]) != 'a' ||
        std::tolower((unsigned char)p[1]) != 's' ||
        std::tolower((unsigned char)p[2]) != 's' ||
        std::tolower((unsigned char)p[3]) != 'e' ||
        std::tolower((unsigned char)p[4]) != 't' ||
        std::tolower((unsigned char)p[5]) != 's' ||
        (p[6] != '/' && p[6] != '\\' && p[6] != '\0')) {
        return false;
    }

    std::vector<std::string> parts;
    const char* cur = p;
    while (*cur) {
        while (*cur == '/' || *cur == '\\') ++cur;
        if (!*cur) break;
        const char* start = cur;
        while (*cur && *cur != '/' && *cur != '\\') ++cur;
        size_t len = (size_t)(cur - start);
        if (len == 1 && start[0] == '.') continue;
        if (len == 2 && start[0] == '.' && start[1] == '.') {
            if (!parts.empty()) parts.pop_back();
            continue;
        }
        std::string seg;
        seg.reserve(len);
        for (size_t i = 0; i < len; ++i)
            seg.push_back((char)std::tolower((unsigned char)start[i]));
        parts.push_back(std::move(seg));
    }

    if (parts.empty() || parts[0] != "assets") return false;
    out.clear();
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out.push_back('/');
        out += parts[i];
    }
    return true;
}

bool readExactFromPak(uint64_t off, void* dst, size_t len) {
    if (__real_sceIoLseek(g_pakFd, (SceOff)off, SCE_SEEK_SET) < 0) return false;
    uint8_t* p = static_cast<uint8_t*>(dst);
    size_t left = len;
    while (left > 0) {
        SceSSize n = __real_sceIoRead(g_pakFd, p, (SceSize)left);
        if (n <= 0) return false;
        p += n;
        left -= (size_t)n;
    }
    return true;
}

} // namespace

bool vitaPakInit(const char* pakPath) {
    if (g_pakReady) return true;
    if (!g_mutexInit) {
        sceKernelCreateLwMutex(&g_pakMutex, "RustyPakMtx", 0, 0, nullptr);
        g_mutexInit = true;
    }
    g_pakFd = __real_sceIoOpen(pakPath, SCE_O_RDONLY, 0);
    if (g_pakFd < 0) {
        std::printf("[VitaPak] %s not found, falling back to loose files\n", pakPath);
        return false;
    }

    struct Header {
        char magic[4];
        uint32_t version;
        uint32_t count;
        uint32_t indexSize;
    } hdr{};

    if (!readExactFromPak(0, &hdr, sizeof(hdr)) ||
        std::memcmp(hdr.magic, "RPAK", 4) != 0 ||
        hdr.version != 1 || hdr.count == 0 || hdr.indexSize > 16 * 1024 * 1024) {
        std::printf("[VitaPak] Invalid header in %s\n", pakPath);
        __real_sceIoClose(g_pakFd);
        g_pakFd = -1;
        return false;
    }

    std::vector<uint8_t> idxBuf(hdr.indexSize);
    if (!readExactFromPak(sizeof(hdr), idxBuf.data(), idxBuf.size())) {
        __real_sceIoClose(g_pakFd);
        g_pakFd = -1;
        return false;
    }

    g_index.clear();
    g_index.reserve(hdr.count * 2);
    size_t pos = 0;
    for (uint32_t i = 0; i < hdr.count; ++i) {
        if (pos + 20 > idxBuf.size()) break;
        uint32_t pathLen = 0;
        uint64_t off = 0, sz = 0;
        std::memcpy(&pathLen, idxBuf.data() + pos, 4); pos += 4;
        std::memcpy(&off, idxBuf.data() + pos, 8);     pos += 8;
        std::memcpy(&sz, idxBuf.data() + pos, 8);      pos += 8;
        if (pos + pathLen > idxBuf.size()) break;
        std::string key(reinterpret_cast<const char*>(idxBuf.data() + pos), pathLen);
        pos += pathLen;
        g_index.emplace(std::move(key), PakEntry{ off, sz });
    }

    g_pakReady = !g_index.empty();
    std::printf("[VitaPak] Mounted %s (%u files indexed in RAM)\n", pakPath, (unsigned)g_index.size());
    return g_pakReady;
}

void vitaPakShutdown() {
    if (g_mutexInit) sceKernelLockLwMutex(&g_pakMutex, 1, nullptr);
    g_pakReady = false;
    for (auto& f : g_fds) f.used = false;
    if (g_pakFd >= 0) {
        __real_sceIoClose(g_pakFd);
        g_pakFd = -1;
    }
    g_index.clear();
    if (g_mutexInit) {
        sceKernelUnlockLwMutex(&g_pakMutex, 1);
        sceKernelDeleteLwMutex(&g_pakMutex);
        g_mutexInit = false;
    }
}

extern "C" {

SceUID __wrap_sceIoOpen(const char* file, int flags, SceMode mode) {
    if (g_pakReady && (flags & (SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC | SCE_O_APPEND)) == 0) {
        std::string key;
        if (normalizeAssetPath(file, key)) {
            auto it = g_index.find(key);
            if (it == g_index.end()) {
                return (SceUID)0x80010002; // SCE_ERROR_ERRNO_ENOENT (instant miss, zero SD IO!)
            }
            sceKernelLockLwMutex(&g_pakMutex, 1, nullptr);
            int slot = -1;
            for (int i = 0; i < kMaxVirtualFds; ++i) {
                if (!g_fds[i].used) {
                    g_fds[i].used = true;
                    g_fds[i].offset = it->second.offset;
                    g_fds[i].size = it->second.size;
                    g_fds[i].pos = 0;
                    slot = i;
                    break;
                }
            }
            sceKernelUnlockLwMutex(&g_pakMutex, 1);
            if (slot >= 0) return (SceUID)(kVirtualFdBase + slot);
            return (SceUID)0x80010018; // EMFILE
        }
    }
    return __real_sceIoOpen(file, flags, mode);
}

int __wrap_sceIoClose(SceUID fd) {
    if (isVirtualFd(fd)) {
        int slot = (int)(fd - kVirtualFdBase);
        sceKernelLockLwMutex(&g_pakMutex, 1, nullptr);
        g_fds[slot].used = false;
        sceKernelUnlockLwMutex(&g_pakMutex, 1);
        return 0;
    }
    return __real_sceIoClose(fd);
}

SceSSize __wrap_sceIoRead(SceUID fd, void* data, SceSize size) {
    if (isVirtualFd(fd)) {
        int slot = (int)(fd - kVirtualFdBase);
        sceKernelLockLwMutex(&g_pakMutex, 1, nullptr);
        VirtualFd& vf = g_fds[slot];
        if (!vf.used || !g_pakReady || g_pakFd < 0) {
            sceKernelUnlockLwMutex(&g_pakMutex, 1);
            return -1;
        }
        uint64_t avail = (vf.pos < vf.size) ? (vf.size - vf.pos) : 0;
        SceSize toRead = (SceSize)std::min<uint64_t>((uint64_t)size, avail);
        SceSSize got = 0;
        if (toRead > 0) {
            if (__real_sceIoLseek(g_pakFd, (SceOff)(vf.offset + vf.pos), SCE_SEEK_SET) >= 0) {
                got = __real_sceIoRead(g_pakFd, data, toRead);
                if (got > 0) vf.pos += (uint64_t)got;
            } else {
                got = -1;
            }
        }
        sceKernelUnlockLwMutex(&g_pakMutex, 1);
        return got;
    }
    return __real_sceIoRead(fd, data, size);
}

SceOff __wrap_sceIoLseek(SceUID fd, SceOff offset, int whence) {
    if (isVirtualFd(fd)) {
        int slot = (int)(fd - kVirtualFdBase);
        sceKernelLockLwMutex(&g_pakMutex, 1, nullptr);
        VirtualFd& vf = g_fds[slot];
        if (!vf.used) {
            sceKernelUnlockLwMutex(&g_pakMutex, 1);
            return -1;
        }
        int64_t base = 0;
        if (whence == SCE_SEEK_SET) base = 0;
        else if (whence == SCE_SEEK_CUR) base = (int64_t)vf.pos;
        else if (whence == SCE_SEEK_END) base = (int64_t)vf.size;
        else {
            sceKernelUnlockLwMutex(&g_pakMutex, 1);
            return -1;
        }
        int64_t np = base + (int64_t)offset;
        if (np < 0) np = 0;
        vf.pos = (uint64_t)np;
        sceKernelUnlockLwMutex(&g_pakMutex, 1);
        return (SceOff)np;
    }
    return __real_sceIoLseek(fd, offset, whence);
}

long __wrap_sceIoLseek32(SceUID fd, long offset, int whence) {
    if (isVirtualFd(fd)) {
        return (long)__wrap_sceIoLseek(fd, (SceOff)offset, whence);
    }
    return __real_sceIoLseek32(fd, offset, whence);
}

int __wrap_sceIoGetstat(const char* file, SceIoStat* stat) {
    if (g_pakReady) {
        std::string key;
        if (normalizeAssetPath(file, key)) {
            auto it = g_index.find(key);
            if (it == g_index.end()) {
                return (int)0x80010002; // ENOENT (instant miss!)
            }
            if (stat) {
                std::memset(stat, 0, sizeof(*stat));
                stat->st_mode = SCE_S_IFREG | 0444;
                stat->st_attr = SCE_SO_IFREG;
                stat->st_size = (SceOff)it->second.size;
            }
            return 0;
        }
    }
    return __real_sceIoGetstat(file, stat);
}

int __wrap_sceIoGetstatByFd(SceUID fd, SceIoStat* stat) {
    if (isVirtualFd(fd)) {
        int slot = (int)(fd - kVirtualFdBase);
        sceKernelLockLwMutex(&g_pakMutex, 1, nullptr);
        bool ok = g_fds[slot].used;
        uint64_t sz = g_fds[slot].size;
        sceKernelUnlockLwMutex(&g_pakMutex, 1);
        if (!ok) return (int)0x80010009; // EBADF
        if (stat) {
            std::memset(stat, 0, sizeof(*stat));
            stat->st_mode = SCE_S_IFREG | 0444;
            stat->st_attr = SCE_SO_IFREG;
            stat->st_size = (SceOff)sz;
        }
        return 0;
    }
    return __real_sceIoGetstatByFd(fd, stat);
}

} // extern "C"
