// Nexus PC Control - main window (Direct2D), tray icon, pages
#pragma once
#include "d2d.h"
#include "../bot.h"
#include <memory>

namespace ui {

// Create the main window (hidden). Returns false on failure (D2D init etc).
bool CreateMainWindowInternal(HINSTANCE hInst);

// Show the main window according to config / command line.
// startHidden = true for /tray autostart.
void CreateMainWindow(bool startHidden);

// Marshal events from worker threads to the UI thread
void PostPairRequest(const bot::PairRequest& req);
void PostTestResult(bool ok, const std::wstring& message);

} // namespace ui
