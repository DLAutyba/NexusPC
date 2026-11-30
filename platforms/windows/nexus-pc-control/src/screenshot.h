// Nexus PC Control - screenshot capture.
//
// Privacy rules implemented here:
//  * Capture is performed ONLY on an explicit /screenshot request from the
//    authorized user (see bot.cpp) - never on a schedule or timer.
//  * Only the visible desktop of the interactive session is captured.
//  * When the workstation is locked (secure desktop active) capture is
//    refused and the user is told why. The secure desktop (Winlogon/UAC)
//    is never captured.
//  * No camera, microphone or audio capture exists anywhere in this app.
//  * The temporary file is deleted right after sending.
#pragma once
#include <string>
#include <vector>

namespace screenshot {

enum class Status {
    Ok,
    Locked,          // workstation locked - secure desktop active
    CaptureFailed,
    EncodeFailed,
};

struct Result {
    Status status = Status::CaptureFailed;
    std::wstring error;          // human-readable Russian message
    std::wstring filePath;       // temp file path when status == Ok
};

// True when the input desktop cannot be opened (secure desktop active)
bool IsWorkstationLocked();

// Capture the whole visible desktop (all monitors) to a temp PNG file
// (JPEG fallback if too large). Caller must delete the file after sending.
Result CaptureToTempFile();

#ifdef NEXUS_ENABLE_TEST_CLI
// Generates small synthetic PNG/JPEG files and verifies their signatures.
// This does not capture the desktop and exists only in isolated test builds.
bool RunEncoderSelfTest(std::wstring& details);
#endif

} // namespace screenshot
