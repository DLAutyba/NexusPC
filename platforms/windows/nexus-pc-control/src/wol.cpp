// Nexus PC Control - Wake-on-LAN implementation
#include "wol.h"
#include "log.h"
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <vector>
#include <cctype>

#pragma comment(lib, "ws2_32.lib")

namespace wol {

static const char* MOD = "wol";

static bool ParseMac(const std::string& in, std::vector<uint8_t>& mac) {
    // Strip separators, require exactly 12 hex digits
    std::string hex;
    hex.reserve(12);
    for (char c : in) {
        if (c == '-' || c == ':' || c == ' ' || c == '.') continue;
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) {
            hex += (char)tolower((unsigned char)c);
        } else {
            return false;
        }
    }
    if (hex.size() != 12) return false;
    mac.clear();
    for (size_t i = 0; i < 12; i += 2) {
        auto nib = [](char c) -> uint8_t {
            if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
            return (uint8_t)(c - 'a' + 10);
        };
        mac.push_back((uint8_t)((nib(hex[i]) << 4) | nib(hex[i + 1])));
    }
    return true;
}

SendResult SendMagicPacket(const std::string& macUtf8,
                           const std::string& broadcastUtf8,
                           uint16_t port) {
    SendResult res;
    std::vector<uint8_t> mac;
    if (!ParseMac(macUtf8, mac)) {
        res.error = L"Некорректный MAC-адрес. Ожидается формат: AA-BB-CC-DD-EE-FF";
        return res;
    }
    std::string bcast = broadcastUtf8.empty() ? "255.255.255.255" : broadcastUtf8;

    // Magic packet: 6 x 0xFF + 16 x MAC
    std::vector<uint8_t> packet;
    packet.reserve(6 + 16 * mac.size());
    for (int i = 0; i < 6; i++) packet.push_back(0xFF);
    for (int i = 0; i < 16; i++)
        packet.insert(packet.end(), mac.begin(), mac.end());

    WSADATA wsa{};
    const int startupResult = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (startupResult != 0) {
        res.error = L"Не удалось инициализировать Winsock (код " +
                    util::Fmt(L"%d", startupResult) + L")";
        return res;
    }
    struct WinsockGuard { ~WinsockGuard() { WSACleanup(); } } winsockGuard;

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        const int socketError = WSAGetLastError();
        res.error = L"Не удалось создать UDP-сокет (код " + util::Fmt(L"%d", socketError) + L")";
        return res;
    }
    BOOL bcastOn = TRUE;
    if (setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char*)&bcastOn, sizeof(bcastOn)) == SOCKET_ERROR) {
        const int optionError = WSAGetLastError();
        closesocket(s);
        res.error = L"Не удалось включить широковещательную отправку (код " + util::Fmt(L"%d", optionError) + L")";
        return res;
    }

    sockaddr_in dst{};
    dst.sin_family = AF_INET;
    dst.sin_port = htons(port ? port : 9);
    if (inet_pton(AF_INET, bcast.c_str(), &dst.sin_addr) != 1) {
        closesocket(s);
        res.error = L"Некорректный широковещательный адрес: " + util::Utf8ToWide(bcast);
        return res;
    }

    int sent = sendto(s, (const char*)packet.data(), (int)packet.size(), 0,
                      (sockaddr*)&dst, sizeof(dst));
    const int sendError = (sent == SOCKET_ERROR) ? WSAGetLastError() : 0;
    closesocket(s);

    if (sent == (int)packet.size()) {
        res.ok = true;
        logger::InfoW(MOD, util::Fmt(L"magic packet sent to %hs:%u", bcast.c_str(), (unsigned)port));
    } else {
        res.error = L"Ошибка отправки пакета (код " + util::Fmt(L"%d", sendError) + L")";
    }
    return res;
}

} // namespace wol
