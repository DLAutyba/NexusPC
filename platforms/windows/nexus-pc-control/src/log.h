// Nexus PC Control - thread-safe rotating file logger.
// SECURITY: never pass bot tokens or other secrets to logging functions.
#pragma once
#include <string>
#include <mutex>
#include <functional>

namespace logger {

enum class Level { Debug = 0, Info = 1, Warn = 2, Error = 3 };

void Init(const std::wstring& logDir, bool debugEnabled);
void SetDebugEnabled(bool on);
bool DebugEnabled();

void Write(Level level, const char* module, const std::string& message);
void Debug(const char* module, const std::string& msg);
void Info(const char* module, const std::string& msg);
void Warn(const char* module, const std::string& msg);
void Error(const char* module, const std::string& msg);

// Wide-string convenience overloads
void InfoW(const char* module, const std::wstring& msg);
void WarnW(const char* module, const std::wstring& msg);
void ErrorW(const char* module, const std::wstring& msg);
void DebugW(const char* module, const std::wstring& msg);

} // namespace logger
