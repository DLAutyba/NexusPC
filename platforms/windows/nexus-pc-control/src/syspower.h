// Nexus PC Control - workstation power operations (lock, shutdown, restart, cancel)
//
// Shutdown/restart are NON-FORCED (InitiateSystemShutdownW with
// bForceAppsClosed=false): running applications get a chance to save data,
// and Windows shows an on-screen countdown that can also be cancelled locally.
#pragma once
#include <string>

namespace syspower {

struct ActionResult {
    bool ok = false;
    std::wstring error;     // human-readable Russian error for the user
};

ActionResult LockWorkstation();
ActionResult InitiateShutdown(int countdownSec, bool reboot);
ActionResult AbortShutdown();
// True when a shutdown was initiated and has not yet been aborted/completed
bool IsShutdownPending();

} // namespace syspower
