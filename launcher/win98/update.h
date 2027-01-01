#pragma once
#include "classic.h"
#include <atomic>
#include <bcrypt.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <winhttp.h>
namespace fs = std::filesystem;

// Updates: the site answers at aktualizacja.php with a small text, lines "name value": version, file, size, sha256, then an empty line and
// the list of changes. The site itself chooses the file: the installer of Windows from its downloads, never the image of the disc or the zip.
// Only the name of a file, never an address: it comes from pobierz/ of this one server, by https. What is sent is a plain request.
namespace update {
inline const wchar_t* const kHome = L"https://rusty.ilidans01.eu/";
using News = std::map<std::string, std::string>;

inline Str home() { wchar_t b[256]; const DWORD n = GetEnvironmentVariableW(L"RUSTY98_UPDATE", b, 256); return n && n < 256 && !wcsncmp(b, L"http://127.0.0.1:", 17) ? Str(b) : Str(kHome); }      // tests: a server on this very machine
inline Str host() { Str s = home(); s = s.substr(s.find(L"//") + 2); return s.substr(0, s.find(L'/')); }
inline bool plain(const std::string& n) { if (n.empty() || n.size() > 100 || n[0] == '.') return false; for (const char c : n) if (!isalnum((unsigned char)c) && c != '.' && c != '-' && c != '_') return false; return true; }

// one file of the server, handed over in pieces; take() says whether to go on
template <class Take> bool fetch(const std::string& name, uint64_t most, Take take) {
    const Str url = home(); URL_COMPONENTS u{}; u.dwStructSize = sizeof u; wchar_t host[256], path[1024]; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 1024;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return false;
    const bool safe = u.nScheme == INTERNET_SCHEME_HTTPS; const Str whole = Str(path) + Str(name.begin(), name.end()); bool ok = false; HINTERNET s = WinHttpOpen(L"InstallKnight/1.0", safe ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0), c = nullptr, r = nullptr;
    if (s) { WinHttpSetTimeouts(s, 8000, 8000, 8000, 15000); c = WinHttpConnect(s, host, u.nPort, 0); }
    if (c) r = WinHttpOpenRequest(c, L"GET", whole.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_REFRESH | (safe ? WINHTTP_FLAG_SECURE : 0));
    DWORD code = 0, n = sizeof code; DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES; if (r) WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr) && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr) && code == 200) {
        std::vector<char> b(1 << 16); uint64_t all = 0; DWORD got = 0; ok = true;
        while (ok) { if (!WinHttpReadData(r, b.data(), (DWORD)b.size(), &got)) { ok = false; break; } if (!got) break; all += got; ok = all <= most && take(b.data(), (size_t)got); }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok;
}
inline std::vector<int> number(const std::string& v) { std::vector<int> r; std::istringstream i(v); for (std::string p; std::getline(i, p, '.');) r.push_back(std::atoi(p.c_str())); while (!r.empty() && !r.back()) r.pop_back(); return r; }
inline bool newer(const std::string& a, const std::string& b) { return number(a) > number(b); }
inline News look(bool polish) {                              // empty: nobody answers, or not in our way of writing. Version 0: nothing to fetch
    std::string t; if (!fetch(polish ? "aktualizacja.php?jezyk=pl" : "aktualizacja.php?jezyk=en", 1 << 18, [&](const char* d, size_t n) { t.append(d, n); return true; })) return {};
    News n; const size_t end = std::min(t.find("\n\n"), t.size()); std::istringstream i(t.substr(0, end)); for (std::string k, v; i >> k >> v;) n[k] = v;
    n["text"] = end < t.size() ? t.substr(end + 2) : ""; const std::string f = n["file"];
    if (!plain(n["version"]) || n["version"].size() > 15 || !isdigit((unsigned char)n["version"][0])) return {};
    return n["version"] == "0" || (plain(f) && f.size() > 4 && f.substr(f.size() - 4) == ".exe" && n["sha256"].size() == 64 && std::strtoull(n["size"].c_str(), nullptr, 10) > 0) ? n : News{};
}
class Sha256 {
public:
    Sha256() { BCryptOpenAlgorithmProvider(&a_, BCRYPT_SHA256_ALGORITHM, nullptr, 0); BCryptCreateHash(a_, &h_, nullptr, 0, nullptr, 0, 0); }
    ~Sha256() { if (h_) BCryptDestroyHash(h_); if (a_) BCryptCloseAlgorithmProvider(a_, 0); }
    void add(const char* d, size_t n) { BCryptHashData(h_, (PUCHAR)d, (ULONG)n, 0); }
    std::string end() { UCHAR o[32]{}; if (BCryptFinishHash(h_, o, 32, 0)) return ""; std::string s; char b[3]; for (const UCHAR c : o) { std::snprintf(b, 3, "%02x", c); s += b; } return s; }
private:
    BCRYPT_ALG_HANDLE a_ = nullptr; BCRYPT_HASH_HANDLE h_ = nullptr;
};
inline fs::path parcel() { wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); return fs::path(t) / L"Rusty94_Update.exe"; }
// brings the parcel and checks it; on the disk it stays only when it is, dot for dot, what the server's text promised
inline bool bring(const News& n, std::atomic<uint64_t>& done, const std::atomic<bool>& stop) {
    const uint64_t size = std::strtoull(n.at("size").c_str(), nullptr, 10); Sha256 h; bool ok; { std::ofstream o(parcel(), std::ios::binary | std::ios::trunc); ok = o && fetch("pobierz/" + n.at("file"), size, [&](const char* d, size_t k) { h.add(d, k); o.write(d, (std::streamsize)k); done += k; return (bool)o && !stop; }); ok = o.flush() && ok; }
    ok = ok && done == size && h.end() == n.at("sha256"); if (!ok) DeleteFileW(parcel().c_str());
    return ok;
}
}
