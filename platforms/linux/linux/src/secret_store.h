#pragma once

#include <string>

namespace nexus {

// Secret storage is backed by the desktop Secret Service D-Bus API.
// A successful lookup with found=false means the service is reachable but
// no NexusPC Telegram token has been stored yet.
bool SecretServiceSupportCompiled();
bool ProbeSecretService(std::string& error);
bool StoreTelegramToken(const std::string& token, std::string& error);
bool LookupTelegramToken(std::string& token, bool& found, std::string& error);

} // namespace nexus
