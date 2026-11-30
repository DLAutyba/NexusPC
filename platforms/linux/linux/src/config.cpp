#include "config.h"
#include "json.h"

#include <cerrno>
#include <cstdlib>
#include <stdexcept>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <string_view>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

namespace nexus {
namespace {

bool WriteAll(int fd, std::string_view data) {
    while (!data.empty()) {
        const ssize_t n = ::write(fd, data.data(), data.size());
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        data.remove_prefix(static_cast<std::size_t>(n));
    }
    return true;
}

std::string ParentPath(const std::string& path) {
    const auto pos = path.find_last_of('/');
    if (pos == std::string::npos) return ".";
    if (pos == 0) return "/";
    return path.substr(0, pos);
}

} // namespace

std::string ConfigStore::DefaultPath() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    if (xdg && xdg[0] == '/') {
        std::string base(xdg);
        while (base.size() > 1 && base.back() == '/') base.pop_back();
        return base + "/nexus-pc-control/config.json";
    }
    const char* home = std::getenv("HOME");
    if (!home || home[0] != '/') return {};
    return std::string(home) + "/.config/nexus-pc-control/config.json";
}

bool ConfigStore::Load(std::string& error) {
    path_ = DefaultPath();
    if (path_.empty()) {
        error = "Не удалось определить домашний каталог. Задайте HOME или XDG_CONFIG_HOME.";
        return false;
    }

    const std::string parent = ParentPath(path_);
    std::error_code ec;
    std::filesystem::create_directories(parent, ec);
    if (ec) {
        error = "Не удалось создать каталог конфигурации: " + ec.message();
        return false;
    }
    if (::chmod(parent.c_str(), 0700) != 0) {
        error = "Не удалось ограничить права каталога конфигурации: " + std::string(std::strerror(errno));
        return false;
    }

    const int fd = ::open(path_.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        if (errno == ENOENT) {
            error.clear();
            return Save(error);
        }
        error = "Не удалось открыть конфигурацию: " + std::string(std::strerror(errno));
        return false;
    }
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_uid != ::getuid()) {
        ::close(fd);
        error = "Файл конфигурации должен быть обычным файлом текущего пользователя.";
        return false;
    }
    if ((st.st_mode & 0077) != 0 && ::fchmod(fd, 0600) != 0) {
        ::close(fd);
        error = "Не удалось установить права 0600 на файл конфигурации.";
        return false;
    }

    std::string data;
    char buffer[4096];
    for (;;) {
        const ssize_t n = ::read(fd, buffer, sizeof(buffer));
        if (n == 0) break;
        if (n < 0) {
            if (errno == EINTR) continue;
            ::close(fd);
            error = "Ошибка чтения конфигурации: " + std::string(std::strerror(errno));
            return false;
        }
        if (data.size() + static_cast<std::size_t>(n) > 1024 * 1024) {
            ::close(fd);
            error = "Файл конфигурации неожиданно велик (более 1 MiB).";
            return false;
        }
        data.append(buffer, static_cast<std::size_t>(n));
    }
    ::close(fd);

    try {
        const json::Value root = json::Value::Parse(data);
        if (!root.IsObj()) throw std::runtime_error("root must be an object");
        config_.token = root.GetString("token", "");
        config_.authorizedUserId = root.GetInt("authorizedUserId", 0);
        const auto countdown = root.GetInt("shutdownCountdownSec", 30);
        config_.shutdownCountdownSec = static_cast<int>(countdown < 10 ? 10 : (countdown > 120 ? 120 : countdown));
        config_.debugLog = root.GetBool("debugLog", false);
        config_.lifecycleNotificationsEnabled = root.GetBool("lifecycleNotificationsEnabled", false);
        config_.resourceAlertsEnabled = root.GetBool("resourceAlertsEnabled", false);
        if (config_.authorizedUserId < 0) config_.authorizedUserId = 0;
        const auto colon = config_.token.find(':');
        const bool prefixOk = colon != std::string::npos && colon > 0 &&
            std::all_of(config_.token.begin(), config_.token.begin() + static_cast<std::ptrdiff_t>(colon),
                [](unsigned char c) { return c >= '0' && c <= '9'; });
        const bool suffixOk = colon != std::string::npos && colon + 1 < config_.token.size() &&
            std::all_of(config_.token.begin() + static_cast<std::ptrdiff_t>(colon + 1), config_.token.end(),
                [](unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                                             (c >= '0' && c <= '9') || c == '_' || c == '-'; });
        if (!config_.token.empty() && (config_.token.size() > 256 || !prefixOk || !suffixOk ||
            config_.token.find_first_of("\r\n\t ") != std::string::npos)) {
            throw std::runtime_error("invalid token format");
        }
    } catch (const std::exception& e) {
        error = "Ошибка JSON-конфигурации: " + std::string(e.what());
        return false;
    }
    error.clear();
    return true;
}

bool ConfigStore::Save(std::string& error) const {
    if (path_.empty()) {
        error = "Путь конфигурации не инициализирован.";
        return false;
    }
    json::Value root = json::Value::MakeObj();
    root.Set("token", json::Value::MakeStr(config_.token));
    root.Set("authorizedUserId", json::Value::MakeInt(config_.authorizedUserId));
    root.Set("shutdownCountdownSec", json::Value::MakeInt(config_.shutdownCountdownSec));
    root.Set("debugLog", json::Value::MakeBool(config_.debugLog));
    root.Set("lifecycleNotificationsEnabled", json::Value::MakeBool(config_.lifecycleNotificationsEnabled));
    root.Set("resourceAlertsEnabled", json::Value::MakeBool(config_.resourceAlertsEnabled));
    const std::string payload = root.Dump() + "\n";

    const std::string temp = path_ + ".tmp." + std::to_string(::getpid());
    const int fd = ::open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) {
        error = "Не удалось создать временный файл конфигурации: " + std::string(std::strerror(errno));
        return false;
    }
    bool ok = WriteAll(fd, payload);
    if (ok && ::fsync(fd) != 0) ok = false;
    const int savedErrno = errno;
    ::close(fd);
    if (!ok) {
        ::unlink(temp.c_str());
        error = "Не удалось записать конфигурацию: " + std::string(std::strerror(savedErrno));
        return false;
    }
    if (::rename(temp.c_str(), path_.c_str()) != 0) {
        const int e = errno;
        ::unlink(temp.c_str());
        error = "Не удалось атомарно сохранить конфигурацию: " + std::string(std::strerror(e));
        return false;
    }
    const std::string parent = ParentPath(path_);
    const int dirfd = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dirfd >= 0) { (void)::fsync(dirfd); ::close(dirfd); }
    if (::chmod(path_.c_str(), 0600) != 0) {
        error = "Конфигурация сохранена, но не удалось выставить chmod 0600.";
        return false;
    }
    error.clear();
    return true;
}

} // namespace nexus
