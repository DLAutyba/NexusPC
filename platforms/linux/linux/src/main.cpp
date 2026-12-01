#include "config.h"
#include "system_info.h"
#include "telegram.h"
#include "secret_store.h"

#include <atomic>
#include <algorithm>
#include <curl/curl.h>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <termios.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <filesystem>

namespace {
std::atomic<bool> g_stop{false};

void HandleSignal(int) {
    g_stop.store(true);
}

std::string StateDirectory() {
    const char* runtime = std::getenv("XDG_RUNTIME_DIR");
    if (runtime && runtime[0] == '/') return std::string(runtime) + "/nexus-pc-control";
    const char* xdg = std::getenv("XDG_STATE_HOME");
    if (xdg && xdg[0] == '/') return std::string(xdg) + "/nexus-pc-control";
    const char* home = std::getenv("HOME");
    if (!home || home[0] != '/') return {};
    return std::string(home) + "/.local/state/nexus-pc-control";
}

int AcquireSingleInstanceLock() {
    const std::string directory = StateDirectory();
    if (directory.empty()) return -1;
    std::error_code ec;
    std::filesystem::create_directories(directory, ec);
    if (ec || ::chmod(directory.c_str(), 0700) != 0) return -1;
    const std::string path = directory + "/agent.lock";
    const int fd = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) return -1;
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        ::close(fd);
        return -1;
    }
    return fd; // Keep the descriptor open for the lifetime of the process.
}

// Probe only an existing lock file. Unlike AcquireSingleInstanceLock(), this
// helper does not create directories or files and releases its test lock.
enum class LockProbe { Missing, Available, Held, Error };

LockProbe ProbeSingleInstanceLock() {
    const std::string directory = StateDirectory();
    if (directory.empty()) return LockProbe::Error;
    const std::string path = directory + "/agent.lock";
    const int fd = ::open(path.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return errno == ENOENT ? LockProbe::Missing : LockProbe::Error;
    if (::flock(fd, LOCK_EX | LOCK_NB) == 0) {
        (void)::flock(fd, LOCK_UN);
        ::close(fd);
        return LockProbe::Available;
    }
    const int lockError = errno;
    ::close(fd);
    if (lockError == EWOULDBLOCK || lockError == EAGAIN) return LockProbe::Held;
    return LockProbe::Error;
}

std::string ReadSecret(const std::string& prompt) {
    std::cout << prompt << std::flush;
    termios oldState{};
    const bool terminal = ::isatty(STDIN_FILENO) && ::tcgetattr(STDIN_FILENO, &oldState) == 0;
    if (terminal) {
        termios newState = oldState;
        newState.c_lflag &= static_cast<tcflag_t>(~ECHO);
        (void)::tcsetattr(STDIN_FILENO, TCSAFLUSH, &newState);
    }
    std::string value;
    std::getline(std::cin, value);
    if (terminal) {
        (void)::tcsetattr(STDIN_FILENO, TCSAFLUSH, &oldState);
        std::cout << '\n';
    }
    return value;
}

void PrintHelp() {
    std::cout <<
        "NexusPC Control for Linux " NEXUS_VERSION "\n"
        "Использование: nexus-pc-control [опция]\n\n"
        "  --configure      безопасно ввести токен и Telegram ID\n"
        "  --status         показать локальную статистику системы\n"
        "  --processes      показать топ локальных процессов\n"
        "  --check-config   проверить конфигурацию без запуска бота\n"
        "  --doctor         проверить права, Secret Service, TLS и single-instance lock\n"
        "  --version        версия\n"
        "  --help           эта справка\n\n"
        "Без аргументов запускается Telegram-агент в foreground.\n";
}

bool Configure(nexus::ConfigStore& store) {
    std::string error;
    if (!store.Load(error)) {
        std::cerr << "Ошибка конфигурации: " << error << '\n';
        return false;
    }
    std::string token = ReadSecret("Токен Telegram-бота (ввод скрыт): ");
    if (token.empty()) {
        std::cerr << "Токен не может быть пустым. Старый токен не изменён.\n";
        return false;
    }
    std::cout << "Telegram ID владельца (число из команды /whoami): " << std::flush;
    std::string idText;
    std::getline(std::cin, idText);
    std::int64_t userId = 0;
    try {
        std::size_t parsed = 0;
        userId = std::stoll(idText, &parsed);
        if (parsed != idText.size() || userId < 0) throw std::invalid_argument("id");
    } catch (...) {
        std::cerr << "Telegram ID должен быть целым неотрицательным числом.\n";
        return false;
    }
    std::cout << "Таймер выключения/перезагрузки в секундах [30, диапазон 10-120]: " << std::flush;
    std::string countdownText;
    std::getline(std::cin, countdownText);
    int countdown = 30;
    if (!countdownText.empty()) {
        try {
            std::size_t parsed = 0;
            countdown = std::stoi(countdownText, &parsed);
            if (parsed != countdownText.size()) throw std::invalid_argument("countdown");
        } catch (...) {
            std::cerr << "Некорректное значение таймера.\n";
            return false;
        }
    }
    const auto tokenColon = token.find(':');
    const bool tokenPrefixOk = tokenColon != std::string::npos && tokenColon > 0 &&
        std::all_of(token.begin(), token.begin() + static_cast<std::ptrdiff_t>(tokenColon),
            [](unsigned char c) { return c >= '0' && c <= '9'; });
    const bool tokenSuffixOk = tokenColon != std::string::npos && tokenColon + 1 < token.size() &&
        std::all_of(token.begin() + static_cast<std::ptrdiff_t>(tokenColon + 1), token.end(),
            [](unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                                         (c >= '0' && c <= '9') || c == '_' || c == '-'; });
    if (token.size() > 256 || !tokenPrefixOk || !tokenSuffixOk || token.find_first_of("\r\n\t ") != std::string::npos) {
        std::cerr << "Формат токена выглядит неверно. Ожидается токен BotFather вида числовой_ID:секрет.\n";
        return false;
    }
    auto& cfg = store.Edit();
    cfg.token = std::move(token);
    cfg.authorizedUserId = userId;
    cfg.shutdownCountdownSec = std::clamp(countdown, 10, 120);
    if (!store.Save(error)) {
        std::cerr << "Не удалось сохранить конфигурацию: " << error << '\n';
        return false;
    }
    std::cout << "Настройки сохранены в " << store.Path() << " (0600). Bot Token сохранён в Secret Service.\n";
    if (userId == 0) {
        std::cout << "Доступ к командам пока закрыт. Напишите боту /whoami, затем повторите --configure с полученным ID.\n";
    }
    return true;
}

bool HasCurlProtocol(const curl_version_info_data* info, const char* expected) {
    if (!info || !info->protocols || !expected) return false;
    for (const char* const* protocol = info->protocols; *protocol; ++protocol) {
        if (std::strcmp(*protocol, expected) == 0) return true;
    }
    return false;
}

int RunDoctor(const nexus::ConfigStore& store) {
    int failures = 0;
    int warnings = 0;
    const auto& cfg = store.Get();
    const std::string configPath = store.Path();
    std::cout << "NexusPC Linux " << NEXUS_VERSION << " — безопасная диагностика\n";

    struct stat configStat{};
    if (::lstat(configPath.c_str(), &configStat) == 0 && S_ISREG(configStat.st_mode) &&
        configStat.st_uid == ::getuid() && (configStat.st_mode & 0077) == 0) {
        std::cout << "[OK] Конфигурация: обычный файл владельца с правами 0600\n";
    } else {
        std::cout << "[FAIL] Конфигурация: владелец, тип файла или права доступа не соответствуют ожиданиям\n";
        ++failures;
    }

    const std::string configDirectory = std::filesystem::path(configPath).parent_path().string();
    struct stat directoryStat{};
    if (::stat(configDirectory.c_str(), &directoryStat) == 0 && S_ISDIR(directoryStat.st_mode) &&
        directoryStat.st_uid == ::getuid() && (directoryStat.st_mode & 0077) == 0) {
        std::cout << "[OK] Каталог конфигурации: права ограничены текущим пользователем\n";
    } else {
        std::cout << "[FAIL] Каталог конфигурации: проверьте владельца и права доступа\n";
        ++failures;
    }

    if (!nexus::SecretServiceSupportCompiled()) {
        std::cout << "[FAIL] Эта сборка не содержит поддержку Secret Service/libsecret.\n";
        ++failures;
    } else {
        std::string secretError;
        if (nexus::ProbeSecretService(secretError)) {
            std::cout << "[OK] org.freedesktop.secrets доступен через пользовательскую D-Bus-сессию\n";
        } else {
            std::cout << "[FAIL] Secret Service недоступен: " << secretError << '\n';
            ++failures;
        }
    }
    if (store.HasLegacyPlaintextToken()) {
        std::cout << "[WARN] Найден старый токен в config.json; --doctor не мигрирует и не изменяет файл. Запустите NexusPC при доступном и разблокированном keyring для автоматической миграции.\n";
        ++warnings;
    } else {
        std::cout << "[INFO] --doctor не читает содержимое keyring; наличие токена проверяется через --check-config.\n";
    }
    std::cout << (cfg.authorizedUserId > 0 ? "[OK] Telegram ID владельца настроен\n" :
                                             "[WARN] Telegram ID владельца не настроен; разрешена только первичная привязка\n");
    if (cfg.authorizedUserId <= 0) ++warnings;

    const CURLcode curlInit = ::curl_global_init(CURL_GLOBAL_DEFAULT);
    if (curlInit == CURLE_OK) {
        const auto* info = ::curl_version_info(CURLVERSION_NOW);
        const bool https = HasCurlProtocol(info, "https");
        const bool tls = info && info->ssl_version && info->ssl_version[0] != '\0';
        if (https && tls) {
            std::cout << "[OK] libcurl TLS: " << info->ssl_version << "; HTTPS поддерживается\n";
        } else {
            std::cout << "[FAIL] libcurl не сообщает рабочую TLS/HTTPS поддержку\n";
            ++failures;
        }
        ::curl_global_cleanup();
    } else {
        std::cout << "[FAIL] Не удалось инициализировать libcurl для проверки TLS\n";
        ++failures;
    }

    switch (ProbeSingleInstanceLock()) {
        case LockProbe::Missing:
            std::cout << "[OK] Single-instance lock ещё не создан; признаков работающего агента нет\n";
            break;
        case LockProbe::Available:
            std::cout << "[OK] Single-instance lock свободен; агент не удерживает блокировку\n";
            break;
        case LockProbe::Held:
            std::cout << "[WARN] Single-instance lock удерживается; агент, вероятно, уже работает\n";
            ++warnings;
            break;
        case LockProbe::Error:
            std::cout << "[WARN] Не удалось проверить single-instance lock\n";
            ++warnings;
            break;
    }

    std::cout << "Секреты не выводились и не читались; конфигурация не изменялась. Сетевая доступность Telegram API не проверялась.\n";
    std::cout << "Итог: " << failures << " критических ошибок, " << warnings << " предупреждений.\n";
    return failures == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    const std::string arg = argc > 1 ? argv[1] : "";
    if (arg == "--help" || arg == "-h") { PrintHelp(); return 0; }
    if (arg == "--version") { std::cout << "NexusPC Control for Linux " << NEXUS_VERSION << '\n'; return 0; }

    // These local-only commands do not need credentials or a running keyring.
    if (arg == "--status") {
        const auto snapshot = nexus::ReadSystemSnapshot();
        std::cout << "Устройство: " << snapshot.hostname << "\n"
                  << "ОС: " << snapshot.osName << "\n"
                  << "ЦП: " << snapshot.cpuPercent << "% / " << snapshot.cpuThreads << " потоков\n"
                  << "ОЗУ: " << nexus::FormatBytes(snapshot.ramUsedBytes) << " / " << nexus::FormatBytes(snapshot.ramTotalBytes)
                  << " (" << snapshot.ramPercent << "%)\n"
                  << "Аптайм: " << nexus::FormatUptime(snapshot.uptimeSeconds) << "\n"
                  << nexus::ReadDiskSummary() << '\n';
        return 0;
    }
    if (arg == "--processes") {
        std::cout << nexus::ReadProcessesSummary();
        return 0;
    }

    nexus::ConfigStore store;
    std::string error;
    if (arg == "--configure") return Configure(store) ? 0 : 1;
    if (arg == "--doctor") {
        if (!store.Load(error, false, false)) {
            std::cerr << "Не удалось проверить конфигурацию: " << error << '\n';
            return 2;
        }
        return RunDoctor(store);
    }
    if (!store.Load(error)) {
        std::cerr << "Не удалось прочитать конфигурацию: " << error << '\n';
        return 2;
    }
    if (arg == "--check-config") {
        const auto& cfg = store.Get();
        std::cout << "Конфигурация: OK\n"
                  << "Файл: " << store.Path() << "\n"
                  << "Токен: " << (cfg.token.empty() ? "не задан" : "задан (значение скрыто)") << "\n"
                  << "Telegram ID: " << (cfg.authorizedUserId > 0 ? "настроен" : "не настроен") << "\n"
                  << "Таймер: " << cfg.shutdownCountdownSec << " сек.\n"
                  << "Уведомления запуска/выключения: " << (cfg.lifecycleNotificationsEnabled ? "включены" : "выключены") << "\n"
                  << "Тревоги CPU/RAM: " << (cfg.resourceAlertsEnabled ? "включены" : "выключены") << "\n";
        return 0;
    }
    if (!arg.empty()) {
        std::cerr << "Неизвестная опция: " << arg << "\n\n";
        PrintHelp();
        return 2;
    }
    if (store.Get().token.empty()) {
        std::cerr << "Токен не настроен. Сначала выполните: nexus-pc-control --configure\n";
        return 2;
    }
    const int lockFd = AcquireSingleInstanceLock();
    if (lockFd < 0) {
        std::cerr << "NexusPC уже запущен или не удалось создать lock-файл в ~/.local/state/nexus-pc-control.\n";
        return 3;
    }

    std::signal(SIGINT, HandleSignal);
    std::signal(SIGTERM, HandleSignal);
    std::cout << "NexusPC Linux " << NEXUS_VERSION << " запущен. Для остановки нажмите Ctrl+C.\n"
              << "Config: " << store.Path() << "\n"
              << "Telegram ID: " << (store.Get().authorizedUserId > 0 ? "привязан" : "не задан; разрешена только /whoami") << '\n';

    const CURLcode curlInit = ::curl_global_init(CURL_GLOBAL_DEFAULT);
    if (curlInit != CURLE_OK) {
        std::cerr << "Не удалось инициализировать libcurl.\n";
        ::close(lockFd);
        return 4;
    }
    nexus::TelegramAgent agent(store, g_stop);
    agent.Run();
    g_stop.store(true);
    ::curl_global_cleanup();
    ::close(lockFd);
    return 0;
}
