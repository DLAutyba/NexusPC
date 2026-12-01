#include "config.h"
#include "json.h"
#include "secret_store.h"

#include <cerrno>
#include <cstdlib>
#include <stdexcept>
#include <cstring>
#include <filesystem>
#include <algorithm>
#include <string_view>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <fstream>

namespace nexus {
namespace {

bool WriteAll(int fd, std::string_view data) {
    while (!data.empty()) {
        const ssize_t n = ::write(fd, data.data(), data.size());
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) {
            errno = EIO;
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

bool IsValidTelegramToken(const std::string& token) {
    if (token.empty()) return true;
    const auto colon = token.find(':');
    const bool prefixOk = colon != std::string::npos && colon > 0 &&
        std::all_of(token.begin(), token.begin() + static_cast<std::ptrdiff_t>(colon),
            [](unsigned char c) { return c >= '0' && c <= '9'; });
    const bool suffixOk = colon != std::string::npos && colon + 1 < token.size() &&
        std::all_of(token.begin() + static_cast<std::ptrdiff_t>(colon + 1), token.end(),
            [](unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                                         (c >= '0' && c <= '9') || c == '_' || c == '-'; });
    return token.size() <= 256 && prefixOk && suffixOk &&
           token.find_first_of("\r\n\t ") == std::string::npos;
}

bool WriteConfigFile(const std::string& path, const Config& config, std::string& error) {
    if (path.empty()) {
        error = "Путь конфигурации не инициализирован.";
        return false;
    }

    json::Value root = json::Value::MakeObj();
    // The Bot Token is deliberately never serialized to config.json.
    root.Set("secretStorage", json::Value::MakeStr("org.freedesktop.secrets"));
    root.Set("authorizedUserId", json::Value::MakeInt(config.authorizedUserId));
    root.Set("shutdownCountdownSec", json::Value::MakeInt(config.shutdownCountdownSec));
    root.Set("debugLog", json::Value::MakeBool(config.debugLog));
    root.Set("lifecycleNotificationsEnabled", json::Value::MakeBool(config.lifecycleNotificationsEnabled));
    root.Set("resourceAlertsEnabled", json::Value::MakeBool(config.resourceAlertsEnabled));
    const std::string payload = root.Dump() + "\n";

    const std::string temp = path + ".tmp." + std::to_string(::getpid());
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
    if (::rename(temp.c_str(), path.c_str()) != 0) {
        const int e = errno;
        ::unlink(temp.c_str());
        error = "Не удалось атомарно сохранить конфигурацию: " + std::string(std::strerror(e));
        return false;
    }
    const std::string parent = ParentPath(path);
    const int dirfd = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dirfd >= 0) { (void)::fsync(dirfd); ::close(dirfd); }
    if (::chmod(path.c_str(), 0600) != 0) {
        error = "Конфигурация сохранена, но не удалось выставить chmod 0600.";
        return false;
    }
    error.clear();
    return true;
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

bool ConfigStore::Load(std::string& error, bool repairPermissions, bool resolveSecrets) {
    path_ = DefaultPath();
    legacyPlaintextToken_ = false;
    config_ = Config{};
    if (path_.empty()) {
        error = "Не удалось определить домашний каталог. Задайте HOME или XDG_CONFIG_HOME.";
        return false;
    }

    const std::string parent = ParentPath(path_);
    if (repairPermissions) {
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
    }

    const int fd = ::open(path_.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0 && errno != ENOENT) {
        error = "Не удалось открыть конфигурацию: " + std::string(std::strerror(errno));
        return false;
    }

    std::string legacyToken;
    if (fd < 0) {
        // A missing JSON file can still have an existing token in the keyring.
        if (resolveSecrets) {
            bool found = false;
            if (!LookupTelegramToken(config_.token, found, error)) return false;
        }
        if (repairPermissions) return WriteConfigFile(path_, config_, error);
        error.clear();
        return true;
    }

    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_uid != ::getuid()) {
        ::close(fd);
        error = "Файл конфигурации должен быть обычным файлом текущего пользователя.";
        return false;
    }
    if (repairPermissions && (st.st_mode & 0077) != 0 && ::fchmod(fd, 0600) != 0) {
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
        legacyToken = root.GetString("token", "");
        config_.authorizedUserId = root.GetInt("authorizedUserId", 0);
        const auto countdown = root.GetInt("shutdownCountdownSec", 30);
        config_.shutdownCountdownSec = static_cast<int>(countdown < 10 ? 10 : (countdown > 120 ? 120 : countdown));
        config_.debugLog = root.GetBool("debugLog", false);
        config_.lifecycleNotificationsEnabled = root.GetBool("lifecycleNotificationsEnabled", false);
        config_.resourceAlertsEnabled = root.GetBool("resourceAlertsEnabled", false);
        if (config_.authorizedUserId < 0) config_.authorizedUserId = 0;
        if (!IsValidTelegramToken(legacyToken)) throw std::runtime_error("invalid legacy token format");
    } catch (const std::exception& e) {
        error = "Ошибка JSON-конфигурации: " + std::string(e.what());
        return false;
    }

    if (!resolveSecrets) {
        // --doctor uses this mode: inspect the old file without migrating it
        // or prompting the desktop keyring to unlock.
        config_.token = legacyToken;
        legacyPlaintextToken_ = !legacyToken.empty();
        error.clear();
        return true;
    }

    if (!legacyToken.empty()) {
        // Migration is deliberately write-keyring -> read-back verification
        // -> atomic removal of the plaintext field. Any failure leaves the
        // original config.json intact so the old version can still recover it.
        if (!StoreTelegramToken(legacyToken, error)) {
            error = "Миграция старого токена остановлена; config.json не изменён. " + error;
            return false;
        }
        config_.token = legacyToken;
        if (!WriteConfigFile(path_, config_, error)) {
            error = "Токен уже проверен в Secret Service, но удалить старую копию из config.json не удалось. " + error;
            return false;
        }
        legacyPlaintextToken_ = false;
        error.clear();
        return true;
    }

    bool found = false;
    if (!LookupTelegramToken(config_.token, found, error)) {
        error = "Не удалось получить Telegram Bot Token из Secret Service. Проверьте пользовательскую D-Bus-сессию и разблокировку keyring. " + error;
        return false;
    }
    if (found && !IsValidTelegramToken(config_.token)) {
        config_.token.clear();
        error = "В Secret Service найден токен неожиданного формата. Проверьте запись NexusPC в менеджере паролей.";
        return false;
    }
    error.clear();
    return true;
}

bool ConfigStore::Save(std::string& error) const {
    if (!config_.token.empty()) {
        if (!IsValidTelegramToken(config_.token)) {
            error = "Формат Telegram Bot Token выглядит неверно; конфигурация не изменена.";
            return false;
        }
        if (!StoreTelegramToken(config_.token, error)) {
            error = "Токен не записан в config.json и не сохранён в открытом виде. " + error;
            return false;
        }
    }
    return WriteConfigFile(path_, config_, error);
}

} // namespace nexus
