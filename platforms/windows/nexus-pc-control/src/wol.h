// Nexus PC Control - Wake-on-LAN magic packet sender.
// Optional feature: a fully powered-off PC cannot receive Telegram commands;
// WoL only works if the motherboard BIOS/UEFI and the network adapter are
// configured for it, and only on the local network segment (broadcast).
#pragma once
#include <string>
#include <cstdint>

namespace wol {

struct SendResult {
    bool ok = false;
    std::wstring error;
};

// Send 6x0xFF + 16xMAC UDP broadcast packet.
// macUtf8 accepts "AA-BB-CC-DD-EE-FF", "AA:BB:CC:DD:EE:FF", "AABBCCDDEEFF".
SendResult SendMagicPacket(const std::string& macUtf8,
                           const std::string& broadcastUtf8,
                           uint16_t port);

} // namespace wol
