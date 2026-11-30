// Nexus PC Control - utility helpers implementation
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <aclapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <algorithm>
#include <atomic>
#include <array>
#include <cstring>

#pragma comment(lib, "bcrypt.lib")

namespace util {

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

static bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static bool IsSpaceW(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; }

std::string Trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && IsSpace(s[b])) b++;
    while (e > b && IsSpace(s[e - 1])) e--;
    return s.substr(b, e - b);
}

std::wstring Trim(const std::wstring& s) {
    size_t b = 0, e = s.size();
    while (b < e && IsSpaceW(s[b])) b++;
    while (e > b && IsSpaceW(s[e - 1])) e--;
    return s.substr(b, e - b);
}

bool IEquals(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    const char* hex = "0123456789abcdef";
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += hex[(c >> 4) & 0xF];
                    out += hex[c & 0xF];
                } else {
                    out += (char)c; // UTF-8 bytes pass through
                }
        }
    }
    return out;
}

std::string HtmlEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else out += c;
    }
    return out;
}

bool ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& out) {
    constexpr uint64_t kMaxReadBytes = 10ULL * 1024ULL * 1024ULL;
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0 ||
        static_cast<uint64_t>(sz.QuadPart) > kMaxReadBytes ||
        static_cast<uint64_t>(sz.QuadPart) > static_cast<uint64_t>(MAXDWORD)) {
        CloseHandle(h);
        return false;
    }
    out.resize(static_cast<size_t>(sz.QuadPart));
    DWORD read = 0;
    bool ok = out.empty() ||
        (ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &read, nullptr) &&
         read == static_cast<DWORD>(out.size()));
    CloseHandle(h);
    if (!ok) out.clear();
    return ok;
}

bool WriteFileBytes(const std::wstring& path, const std::vector<uint8_t>& data) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = data.empty() ? true :
        (WriteFile(h, data.data(), (DWORD)data.size(), &written, nullptr) && written == (DWORD)data.size());
    CloseHandle(h);
    return ok;
}

bool ReadFileText(const std::wstring& path, std::string& outUtf8) {
    std::vector<uint8_t> bytes;
    if (!ReadFileBytes(path, bytes)) return false;
    // Strip UTF-8 BOM if present
    if (bytes.size() >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
        bytes.erase(bytes.begin(), bytes.begin() + 3);
    outUtf8.assign(bytes.begin(), bytes.end());
    return true;
}

bool WriteFileText(const std::wstring& path, const std::string& utf8) {
    std::vector<uint8_t> bytes(utf8.begin(), utf8.end());
    return WriteFileBytes(path, bytes);
}

// Persist critical configuration without truncating the last known-good file.
// The temporary file is created in the same directory so MoveFileEx stays on
// the same volume and can replace the target atomically from the reader's view.
bool WriteFileTextAtomic(const std::wstring& path, const std::string& utf8) {
    static std::atomic<uint64_t> sequence{0};
    if (path.empty() || utf8.size() > 4u * 1024u * 1024u) return false;

    std::wstring tempPath;
    HANDLE h = INVALID_HANDLE_VALUE;
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        const uint64_t suffix = (static_cast<uint64_t>(GetCurrentProcessId()) << 32) ^
                                GetTickCount64() ^ sequence.fetch_add(1, std::memory_order_relaxed);
        tempPath = path + L".tmp." + std::to_wstring(suffix);
        h = CreateFileW(tempPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                        FILE_ATTRIBUTE_TEMPORARY, nullptr);
        if (h != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    }
    if (h == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    const DWORD expected = static_cast<DWORD>(utf8.size());
    bool ok = expected == 0 || (WriteFile(h, utf8.data(), expected, &written, nullptr) && written == expected);
    if (ok) ok = FlushFileBuffers(h) != FALSE;
    CloseHandle(h);

    if (ok) ok = SetFileAttributesW(tempPath.c_str(), FILE_ATTRIBUTE_NORMAL) != FALSE;
    if (ok) ok = MoveFileExW(tempPath.c_str(), path.c_str(),
                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    if (!ok) DeleteFileW(tempPath.c_str());
    return ok;
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string Base64Encode(const std::vector<uint8_t>& data) {
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    size_t i = 0;
    while (i + 2 < data.size()) {
        uint32_t v = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
        out += B64[(v >> 18) & 63]; out += B64[(v >> 12) & 63];
        out += B64[(v >> 6) & 63];  out += B64[v & 63];
        i += 3;
    }
    if (i + 1 == data.size()) {
        uint32_t v = data[i] << 16;
        out += B64[(v >> 18) & 63]; out += B64[(v >> 12) & 63];
        out += "==";
    } else if (i + 2 == data.size()) {
        uint32_t v = (data[i] << 16) | (data[i + 1] << 8);
        out += B64[(v >> 18) & 63]; out += B64[(v >> 12) & 63];
        out += B64[(v >> 6) & 63];  out += '=';
    }
    return out;
}

bool Base64Decode(const std::string& text, std::vector<uint8_t>& out) {
    out.clear();
    if (text.size() > 64u * 1024u) return false;
    std::string clean;
    clean.reserve(text.size());
    for (unsigned char ch : text) {
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') continue;
        clean.push_back(static_cast<char>(ch));
    }
    if (clean.empty()) return true;
    if ((clean.size() % 4) != 0) return false;

    // Function-local static initialization is guaranteed thread-safe by C++11.
    static const std::array<int8_t, 256> reverse = [] {
        std::array<int8_t, 256> table{};
        table.fill(static_cast<int8_t>(-1));
        for (int i = 0; i < 64; ++i)
            table[static_cast<uint8_t>(B64[i])] = static_cast<int8_t>(i);
        return table;
    }();

    out.reserve((clean.size() / 4) * 3);
    for (size_t i = 0; i < clean.size(); i += 4) {
        const bool last = (i + 4 == clean.size());
        const unsigned char c0 = static_cast<unsigned char>(clean[i]);
        const unsigned char c1 = static_cast<unsigned char>(clean[i + 1]);
        const unsigned char c2 = static_cast<unsigned char>(clean[i + 2]);
        const unsigned char c3 = static_cast<unsigned char>(clean[i + 3]);
        const int a = reverse[c0], b = reverse[c1];
        if (a < 0 || b < 0) { out.clear(); return false; }
        const bool pad2 = c2 == '=';
        const bool pad3 = c3 == '=';
        if ((pad2 || pad3) && !last) { out.clear(); return false; }
        if (pad2) {
            if (!pad3 || (b & 0x0F) != 0) { out.clear(); return false; }
            out.push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
            continue;
        }
        const int c = reverse[c2];
        if (c < 0) { out.clear(); return false; }
        out.push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
        out.push_back(static_cast<uint8_t>((b << 4) | (c >> 2)));
        if (pad3) {
            if ((c & 0x03) != 0) { out.clear(); return false; }
            continue;
        }
        const int d = reverse[c3];
        if (d < 0) { out.clear(); return false; }
        out.push_back(static_cast<uint8_t>((c << 6) | d));
    }
    return true;
}

#if defined(NEXUS_ENABLE_TEST_CLI)
static std::wstring GetEnvVar(const wchar_t* name) {
    const DWORD needed = GetEnvironmentVariableW(name, nullptr, 0);
    if (needed == 0 || needed > 32767) return {};
    std::vector<wchar_t> buffer(needed, L'\0');
    const DWORD copied = GetEnvironmentVariableW(name, buffer.data(), needed);
    if (copied == 0 || copied >= needed) return {};
    return std::wstring(buffer.data(), copied);
}
#endif
static bool IsAbsoluteDataPath(const std::wstring& path) {
    // Keep overrides on a local drive: EnsureDir deliberately creates only
    // local drive paths and must not reinterpret a UNC path as a relative one.
    return path.size() >= 3 && path[1] == L':' &&
           (path[2] == L'\\' || path[2] == L'/');
}

std::wstring GetConfigDir() {
#if defined(NEXUS_ENABLE_TEST_CLI)
    std::wstring override = GetEnvVar(L"NEXUS_CONFIG_DIR");
    if (!override.empty()) {
        const size_t lastSlash = override.find_last_of(L"\\/");
        const std::wstring leaf = lastSlash == std::wstring::npos
            ? override : override.substr(lastSlash + 1);
        const bool namedTestDir = leaf.rfind(L"NexusPC-", 0) == 0 ||
                                  leaf.rfind(L"NexusPC_", 0) == 0;
        return IsAbsoluteDataPath(override) && namedTestDir ? override : std::wstring();
    }
#endif
    PWSTR appdata = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata))) {
        std::wstring dir = std::wstring(appdata) + L"\\NexusPCControl";
        CoTaskMemFree(appdata);
        return IsAbsoluteDataPath(dir) ? dir : std::wstring();
    }
    return {};
}

std::wstring GetLogDir() {
    const std::wstring dir = GetConfigDir();
    return dir.empty() || !EnsurePrivateConfigDir() ? std::wstring() : dir + L"\\logs";
}
std::wstring GetTempDir() {
    std::vector<wchar_t> buffer(MAX_PATH + 1, L'\0');
    DWORD n = GetTempPathW(static_cast<DWORD>(buffer.size()), buffer.data());
    if (n == 0) return L"";
    if (n >= buffer.size()) {
        if (n > 32767) return L""; // Windows path length safety bound
        buffer.assign(static_cast<size_t>(n) + 1, L'\0');
        n = GetTempPathW(static_cast<DWORD>(buffer.size()), buffer.data());
        if (n == 0 || n >= buffer.size()) return L"";
    }
    return std::wstring(buffer.data(), n);
}

bool EnsureDir(const std::wstring& path) {
    if (path.empty()) return false;
    const DWORD existing = GetFileAttributesW(path.c_str());
    if (existing != INVALID_FILE_ATTRIBUTES) return (existing & FILE_ATTRIBUTE_DIRECTORY) != 0;
    std::wstring cur;
    size_t i = 0;
    if (path.size() > 2 && path[1] == L':') { cur = path.substr(0, 3); i = 3; }
    while (i < path.size()) {
        size_t j = path.find(L'\\', i);
        if (j == std::wstring::npos) j = path.size();
        if (j > i) {
            if (cur.empty()) cur = path.substr(0, j);
            else cur += L"\\" + path.substr(i, j - i);
            CreateDirectoryW(cur.c_str(), nullptr);
        }
        i = j + 1;
    }
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}


// Apply a protected DACL to an existing config file as well as its parent.
// This also repairs files created by older builds with a broader inherited ACL.
static bool HardenExistingConfigFile(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    if ((attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0) return false;

    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD needed = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &needed);
    std::vector<uint8_t> tokenUser(needed ? needed : 1);
    const bool gotUser = needed && GetTokenInformation(token, TokenUser, tokenUser.data(), needed, &needed);
    CloseHandle(token);
    if (!gotUser) return false;

    BYTE systemSid[SECURITY_MAX_SID_SIZE]{};
    DWORD systemSidSize = sizeof(systemSid);
    if (!CreateWellKnownSid(WinLocalSystemSid, nullptr, systemSid, &systemSidSize)) return false;
    PSID userSid = reinterpret_cast<TOKEN_USER*>(tokenUser.data())->User.Sid;

    EXPLICIT_ACCESSW entries[2]{};
    for (auto& entry : entries) {
        entry.grfAccessPermissions = GENERIC_ALL;
        entry.grfAccessMode = SET_ACCESS;
        entry.grfInheritance = NO_INHERITANCE;
        entry.Trustee.TrusteeForm = TRUSTEE_IS_SID;
        entry.Trustee.TrusteeType = TRUSTEE_IS_USER;
    }
    entries[0].Trustee.ptstrName = reinterpret_cast<LPWSTR>(userSid);
    entries[1] = entries[0];
    entries[1].Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
    entries[1].Trustee.ptstrName = reinterpret_cast<LPWSTR>(systemSid);

    PACL acl = nullptr;
    if (SetEntriesInAclW(2, entries, nullptr, &acl) != ERROR_SUCCESS) return false;
    const DWORD result = SetNamedSecurityInfoW(const_cast<LPWSTR>(path.c_str()), SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
        nullptr, nullptr, acl, nullptr);
    LocalFree(acl);
    return result == ERROR_SUCCESS;
}

static bool HardenExistingDirectory(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    if (!(attributes & FILE_ATTRIBUTE_DIRECTORY) ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;

    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD needed = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &needed);
    std::vector<uint8_t> tokenUser(needed ? needed : 1);
    const bool gotUser = needed && GetTokenInformation(token, TokenUser, tokenUser.data(), needed, &needed);
    CloseHandle(token);
    if (!gotUser) return false;

    BYTE systemSid[SECURITY_MAX_SID_SIZE]{};
    DWORD systemSidSize = sizeof(systemSid);
    if (!CreateWellKnownSid(WinLocalSystemSid, nullptr, systemSid, &systemSidSize)) return false;
    PSID userSid = reinterpret_cast<TOKEN_USER*>(tokenUser.data())->User.Sid;
    EXPLICIT_ACCESSW entries[2]{};
    for (auto& entry : entries) {
        entry.grfAccessPermissions = GENERIC_ALL;
        entry.grfAccessMode = SET_ACCESS;
        entry.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
        entry.Trustee.TrusteeForm = TRUSTEE_IS_SID;
        entry.Trustee.TrusteeType = TRUSTEE_IS_USER;
    }
    entries[0].Trustee.ptstrName = reinterpret_cast<LPWSTR>(userSid);
    entries[1] = entries[0];
    entries[1].Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
    entries[1].Trustee.ptstrName = reinterpret_cast<LPWSTR>(systemSid);
    PACL acl = nullptr;
    if (SetEntriesInAclW(2, entries, nullptr, &acl) != ERROR_SUCCESS) return false;
    const DWORD result = SetNamedSecurityInfoW(const_cast<LPWSTR>(path.c_str()), SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
        nullptr, nullptr, acl, nullptr);
    LocalFree(acl);
    return result == ERROR_SUCCESS;
}

// Restrict the directory containing config.json (including the DPAPI blob) to
// the current Windows user and LocalSystem. Do not silently fall back to an
// inherited, potentially shared ACL if this operation fails.
bool EnsurePrivateConfigDir() {
    const std::wstring dir = GetConfigDir();
    if (!IsAbsoluteDataPath(dir) || !EnsureDir(dir)) return false;
    const DWORD dirAttributes = GetFileAttributesW(dir.c_str());
    if (dirAttributes == INVALID_FILE_ATTRIBUTES ||
        !(dirAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        (dirAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;

    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD needed = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &needed);
    std::vector<uint8_t> tokenUser(needed ? needed : 1);
    const bool gotUser = needed && GetTokenInformation(token, TokenUser, tokenUser.data(), needed, &needed);
    CloseHandle(token);
    if (!gotUser) return false;

    BYTE systemSid[SECURITY_MAX_SID_SIZE]{};
    DWORD systemSidSize = sizeof(systemSid);
    if (!CreateWellKnownSid(WinLocalSystemSid, nullptr, systemSid, &systemSidSize)) return false;
    PSID userSid = reinterpret_cast<TOKEN_USER*>(tokenUser.data())->User.Sid;

    EXPLICIT_ACCESSW entries[2]{};
    for (auto& entry : entries) {
        entry.grfAccessPermissions = GENERIC_ALL;
        entry.grfAccessMode = SET_ACCESS;
        entry.grfInheritance = SUB_CONTAINERS_AND_OBJECTS_INHERIT;
        entry.Trustee.TrusteeForm = TRUSTEE_IS_SID;
        entry.Trustee.TrusteeType = TRUSTEE_IS_USER;
    }
    entries[0].Trustee.ptstrName = reinterpret_cast<LPWSTR>(userSid);
    entries[1].Trustee.TrusteeType = TRUSTEE_IS_WELL_KNOWN_GROUP;
    entries[1].Trustee.ptstrName = reinterpret_cast<LPWSTR>(systemSid);

    PACL acl = nullptr;
    if (SetEntriesInAclW(2, entries, nullptr, &acl) != ERROR_SUCCESS) return false;
    const DWORD result = SetNamedSecurityInfoW(const_cast<LPWSTR>(dir.c_str()), SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
        nullptr, nullptr, acl, nullptr);
    LocalFree(acl);
    if (result != ERROR_SUCCESS) return false;
    const std::wstring logsDir = dir + L"\\logs";
    return HardenExistingConfigFile(dir + L"\\config.json") &&
           HardenExistingDirectory(logsDir) &&
           HardenExistingConfigFile(logsDir + L"\\app.log") &&
           HardenExistingConfigFile(logsDir + L"\\app.2.log");
}

std::wstring FormatUptime(uint64_t seconds) {
    uint64_t d = seconds / 86400;
    uint64_t h = (seconds % 86400) / 3600;
    uint64_t m = (seconds % 3600) / 60;
    wchar_t buf[128]{};
    if (d > 0)
        std::swprintf(buf, 128, L"%llu д %llu ч %llu мин", (unsigned long long)d, (unsigned long long)h, (unsigned long long)m);
    else if (h > 0)
        std::swprintf(buf, 128, L"%llu ч %llu мин", (unsigned long long)h, (unsigned long long)m);
    else
        std::swprintf(buf, 128, L"%llu мин", (unsigned long long)m);
    return buf;
}

std::wstring FormatBytesGB(uint64_t bytes) {
    double gb = (double)bytes / (1024.0 * 1024.0 * 1024.0);
    if (gb >= 1.0) {
        wchar_t buf[64]{};
        std::swprintf(buf, 64, L"%.1f ГБ", gb);
        return buf;
    }
    double mb = (double)bytes / (1024.0 * 1024.0);
    wchar_t buf[64]{};
    std::swprintf(buf, 64, L"%.0f МБ", mb);
    return buf;
}

std::wstring FormatNowTime() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[64]{};
    std::swprintf(buf, 64, L"%02u.%02u.%04u %02u:%02u",
                  static_cast<unsigned>(st.wDay), static_cast<unsigned>(st.wMonth),
                  static_cast<unsigned>(st.wYear), static_cast<unsigned>(st.wHour),
                  static_cast<unsigned>(st.wMinute));
    return buf;
}

std::wstring Fmt(const wchar_t* fmt, ...) {
    wchar_t buf[2048]{};
    va_list args;
    va_start(args, fmt);
    std::vswprintf(buf, 2048, fmt, args);
    va_end(args);
    return buf;
}

uint32_t NumProcessors() {
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors;
}

std::wstring GeneratePairCode() {
    // 50 bits of entropy using the operating-system CSPRNG. No weak fallback:
    // if BCrypt fails, the caller must refuse to create a pairing code.
    static constexpr wchar_t alphabet[] = L"ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // 32 symbols
    UCHAR randomBytes[10]{};
    if (BCryptGenRandom(nullptr, randomBytes, static_cast<ULONG>(sizeof(randomBytes)),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        SecureZeroMemory(randomBytes, sizeof(randomBytes));
        return {};
    }
    std::wstring code;
    code.reserve(sizeof(randomBytes));
    for (UCHAR b : randomBytes) code.push_back(alphabet[b & 0x1F]);
    SecureZeroMemory(randomBytes, sizeof(randomBytes));
    return code;
}

std::wstring ReplaceAll(std::wstring s, const std::wstring& from, const std::wstring& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::wstring::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

} // namespace util
