#pragma once

#include <cstdint>
#include <string>

namespace nexus {

struct Config {
    std::string token;
    std::int64_t authorizedUserId = 0;
    int shutdownCountdownSec = 30;
    bool debugLog = false;
    bool lifecycleNotificationsEnabled = false;
    bool resourceAlertsEnabled = false;
};

class ConfigStore {
public:
    bool Load(std::string& error, bool repairPermissions = true, bool resolveSecrets = true);
    bool Save(std::string& error) const;
    const Config& Get() const { return config_; }
    Config& Edit() { return config_; }
    const std::string& Path() const { return path_; }
    bool HasLegacyPlaintextToken() const { return legacyPlaintextToken_; }
    static std::string DefaultPath();
private:
    Config config_;
    std::string path_;
    bool legacyPlaintextToken_ = false;
};

} // namespace nexus
