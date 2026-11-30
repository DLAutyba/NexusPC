// Nexus PC Control - Telegram bot service: polling thread, authorization,
// pairing, and command dispatch.
//
// Security model:
//  * Only ONE paired Telegram user (authorizedUserId) may issue commands.
//  * Messages from groups/channels are ignored entirely.
//  * Messages from other users get a rate-limited denial reply; they can
//    request pairing only while NO user is paired, and only via:
//      a) physical approval dialog on the PC screen, or
//      b) /pair <code> where a 10-character, 50-bit CSPRNG code is displayed
//         on the PC screen, expires after five minutes, is never logged, and
//         has per-user attempt throttling (one user cannot lock out everyone).
//  * No shell/PowerShell/CMD execution exists anywhere in this app.
#pragma once
#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <thread>
#include <memory>
#include <functional>
#include <unordered_map>
#include "tgapi.h"

namespace bot {

enum class State {
    Idle,        // not started / emergency-disconnected
    NoToken,     // token not configured yet
    Connecting,  // validating / retrying
    Connected,
    AuthError,   // Telegram rejected the token (401/404)
    Paused,
};

const wchar_t* StateName(State s);

struct PairRequest {
    int64_t userId = 0;
    std::wstring firstName;
    std::wstring username;
    int64_t chatId = 0;
    uint64_t requestTick = 0;
    bool dialogShown = false;
};

class Bot {
public:
    explicit Bot(tg::Client& client);

    // Service control -----------------------------------------------------
    void Start();                     // begins polling (or stays NoToken)
    void Stop();                      // stops thread, aborts in-flight requests
    void NotifySystemShutdown();       // best-effort OS shutdown notification; only when opted in
    void Pause();
    void Resume();
    // Token changed in the UI: restart cleanly
    void Restart();

    State GetState() const;
    std::wstring GetStateError() const;   // human-readable status detail
    std::wstring GetBotUsername() const;  // without '@', empty if unknown
    uint64_t GetLastPollTick() const;

    // Pairing --------------------------------------------------------------
    // The pending request appears when an unpaired user sends /start.
    bool HasPendingPairRequest() const;
    PairRequest GetPendingPairRequest() const;
    bool ApprovePendingPair(const PairRequest& expected); // only approves the request shown in the dialog
    void DenyPendingPair(const PairRequest& expected);
    std::wstring GeneratePairCode();  // shown in UI only; expires after five minutes
    std::wstring GetPairCode() const;
    void ClearPairCode();

    bool IsAuthorized(int64_t userId) const;
    bool RevokeAuthorization();      // clears authorizedUserId (UI button)

    // UI event: a pair request needs a desktop approval dialog
    std::function<void(const PairRequest&)> onPairRequest;

private:
    void StartLocked();
    void StopLocked();
    void ThreadProc();
    void MaybeNotifySystemOnline();
    void SetState(State s, std::wstring err = L"");
    void HandleUpdate(const json::Value& update);
    void HandleMessage(const json::Value& msg);
    void HandleCallback(const json::Value& cb);
    void DispatchCommand(int64_t chatId, const std::string& cmd,
                         const std::string& args, const std::string& rawText);

    // Outgoing helpers
    bool SendText(int64_t chatId, const std::string& htmlUtf8,
                  const std::string& inlineKbJson = "");
    void SendTextAsync(int64_t chatId, std::string htmlUtf8);
    bool SendTyping(int64_t chatId);

    // Command implementations
    void CmdStart(int64_t chatId);
    void CmdStatus(int64_t chatId, bool detailed);
    void CmdProcesses(int64_t chatId);
    void CmdDevice(int64_t chatId);
    void CmdDisks(int64_t chatId);
    void CmdAlerts(int64_t chatId);
    void CmdNotifications(int64_t chatId);
    void CheckResourceAlerts();
    void CmdScreenshot(int64_t chatId);
    void CmdLock(int64_t chatId);
    void CmdShutdown(int64_t chatId, bool reboot);
    void CmdCancel(int64_t chatId);
    void CmdHelp(int64_t chatId);
    void ConfirmAction(int64_t chatId, int64_t msgId, bool reboot, const std::string& actionId);
    std::string CreateActionId();
    void HandlePairAttempt(int64_t userId, const std::wstring& name,
                           const std::wstring& username, int64_t chatId,
                           const std::string& cmd, const std::string& args);
    void ReplyUnauthorized(int64_t chatId, const std::wstring& name);

    json::Value BuildMenuKb(const std::string& page);
    bool ShowMenu(int64_t chatId, int64_t messageId, const std::string& page);
    json::Value BuildConfirmKb(const std::string& yesData, const std::string& noData,
                               const char* yesText, const char* noText);

    tg::Client& client_;
    std::thread thread_;
    std::mutex lifecycleMutex_; // serializes Start/Stop/Restart and thread joins
    std::mutex pairCommitMutex_; // serializes Telegram-code pairing, desktop approval and revocation
    struct AsyncWorker {
        std::thread thread;
        std::shared_ptr<std::atomic<bool>> done;
    };
    std::mutex asyncWorkersMutex_;
    std::vector<AsyncWorker> asyncWorkers_; // completed workers are reaped; active workers are joined by Stop()
    std::atomic<bool> running_{false};
    std::atomic<bool> paused_{false};
    std::atomic<bool> stopRequested_{false};

    mutable std::mutex stateM_;
    State state_ = State::Idle;
    std::wstring stateErr_;
    tg::BotIdentity identity_;
    int64_t offset_ = 0;
    std::atomic<uint64_t> lastPollTick_{0};

    // Alert state is owned by the Telegram polling thread; no UI thread accesses it.
    uint64_t lastResourceAlertCheckTick_ = 0;
    uint64_t cpuHighSinceTick_ = 0;
    uint64_t ramHighSinceTick_ = 0;
    bool cpuAlertActive_ = false;
    bool ramAlertActive_ = false;
    bool lifecycleOnlineNotified_ = false;
    uint64_t lastLifecycleNotifyAttemptTick_ = 0;

    // pair code + pending request guarded by stateM_
    std::wstring pairCode_;
    bool pairCodeValid_ = false;
    uint64_t pairCodeExpiresTick_ = 0;
    struct PairAttemptState {
        unsigned failedAttempts = 0;
        uint64_t blockedUntil = 0;
        uint64_t lastAttempt = 0;
    };
    std::unordered_map<int64_t, PairAttemptState> pairAttemptsByUser_; // bounded per-Telegram-user throttling
    struct PendingAction { bool reboot = false; int64_t chatId = 0; uint64_t expiresTick = 0; };
    std::unordered_map<std::string, PendingAction> pendingActions_;
    bool ownShutdownPending_ = false;
    uint64_t ownShutdownUntilTick_ = 0;
    PairRequest pendingPair_;
    bool pendingPairActive_ = false;

    std::unordered_map<int64_t, uint64_t> denyTimes_; // chatId -> tick (rate limit)
};

} // namespace bot
