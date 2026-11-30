// Nexus PC Control - utility helpers (string conversion, formatting, file IO)
#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <optional>

namespace util {

// UTF-8 <-> UTF-16 conversion
std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);

// Trim whitespace (both sides)
std::string Trim(const std::string& s);
std::wstring Trim(const std::wstring& s);

// Case-insensitive compare (ASCII)
bool IEquals(const std::string& a, const std::string& b);

// Escape a UTF-8 string for inclusion into a JSON document
std::string JsonEscape(const std::string& s);
// Escape for Telegram HTML parse mode
std::string HtmlEscape(const std::string& s);

// Read / write whole files (binary)
bool ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& out);
bool WriteFileBytes(const std::wstring& path, const std::vector<uint8_t>& data);
bool ReadFileText(const std::wstring& path, std::string& outUtf8);   // assumes UTF-8
bool WriteFileText(const std::wstring& path, const std::string& utf8);
// Atomic replacement: write + flush a same-directory temporary file, then rename.
bool WriteFileTextAtomic(const std::wstring& path, const std::string& utf8);

// Base64 encode/decode (standard alphabet, with padding)
std::string Base64Encode(const std::vector<uint8_t>& data);
bool Base64Decode(const std::string& text, std::vector<uint8_t>& out);

// App data / config directory resolution.
// Test-CLI builds may honour NEXUS_CONFIG_DIR for dedicated NexusPC-* test
// folders. Production builds ignore the override and use %APPDATA%\NexusPCControl.
std::wstring GetConfigDir();
std::wstring GetLogDir();
std::wstring GetTempDir();

// Ensure directory exists (recursive)
bool EnsureDir(const std::wstring& path);
// Secures the per-user app-data folder with an explicit user + SYSTEM DACL.
bool EnsurePrivateConfigDir();

// Format a seconds count as Russian uptime: "2 д 5 ч 13 мин"
std::wstring FormatUptime(uint64_t seconds);
// Format bytes count as "1,5 ГБ" / "640 МБ"
std::wstring FormatBytesGB(uint64_t bytes);
// Current local time formatted "dd.MM.yyyy HH:mm"
std::wstring FormatNowTime();

// Wide string formatting helper (swprintf wrapper)
std::wstring Fmt(const wchar_t* fmt, ...);

// Returns number of logical processors
uint32_t NumProcessors();

// Cryptographically random 10-character pairing code (empty if OS RNG fails)
std::wstring GeneratePairCode();

// Replace all occurrences
std::wstring ReplaceAll(std::wstring s, const std::wstring& from, const std::wstring& to);

} // namespace util
