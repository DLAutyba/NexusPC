// Nexus PC Control - main window implementation (Direct2D, custom widgets)
//
// Layout: left sidebar navigation + content pages.
// Pages: Dashboard, Telegram, Security, Wake-on-LAN, Settings, About.
// All controls are fully functional: no decorative elements, no fake buttons.
#include "window.h"
#include "d2d.h"
#include "../app.h"
#include "../config.h"
#include "../log.h"
#include "../util.h"
#include "../sysmon.h"
#include "../sysproc.h"
#include "../syspower.h"
#include "../wol.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <psapi.h>
#include <shellapi.h>
#include <cmath>
#include <cstddef>
#include <cwchar>
#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <exception>
#include <string>
#include <sstream>
#include <iomanip>
#include <cstring>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")

namespace ui {

static const char* MOD = "ui";

static bool CopyTextToClipboard(HWND owner, const std::wstring& text) {
    if (text.empty() || !OpenClipboard(owner)) return false;
    bool copied = false;
    if (EmptyClipboard()) {
        const SIZE_T bytes = (text.size() + 1) * sizeof(wchar_t);
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (memory) {
            void* target = GlobalLock(memory);
            if (target) {
                std::memcpy(target, text.c_str(), bytes);
                GlobalUnlock(memory);
                if (SetClipboardData(CF_UNICODETEXT, memory)) {
                    memory = nullptr; // The clipboard owns the handle now.
                    copied = true;
                }
            }
            if (memory) GlobalFree(memory);
        }
    }
    CloseClipboard();
    return copied;
}

// A deliberately redacted support summary: never include the Bot Token,
// Telegram user ID, installation ID, computer name, config path, or log data.
static std::wstring BuildSupportReport() {
    const auto cfg = config::StoreInstance().Snapshot();
    const auto snap = sysmon::MonitorInstance().Get();
    std::wostringstream out;
    out << L"NexusPC Windows " << util::Utf8ToWide(NEXUS_VERSION) << L"\r\n";
    out << L"Platform: Windows x64\r\n";
    out << L"CPU load: " << std::fixed << std::setprecision(1) << snap.cpuPercent << L"%\r\n";
    out << L"RAM load: " << snap.ramPercent << L"%";
    if (snap.ramTotalBytes > 0) {
        const double usedMiB = static_cast<double>(snap.ramUsedBytes) / (1024.0 * 1024.0);
        const double totalMiB = static_cast<double>(snap.ramTotalBytes) / (1024.0 * 1024.0);
        out << L" (" << usedMiB << L" / " << totalMiB << L" MiB)";
    }
    out << L"\r\nUptime: " << util::FormatUptime(snap.uptimeSec) << L"\r\n";
    out << L"Internet: "
        << (snap.net == sysmon::NetState::Online ? L"online" :
            snap.net == sysmon::NetState::Offline ? L"offline" : L"unknown") << L"\r\n";
    out << L"Telegram polling: "
        << (snap.tg == sysmon::TgState::Online ? L"online" :
            snap.tg == sysmon::TgState::Offline ? L"offline" : L"unknown") << L"\r\n";
    out << L"Agent worker: " << (snap.agentHealthy ? L"healthy" : L"not reported healthy") << L"\r\n";
    if (snap.lastPollOkTick > 0) {
        const uint64_t now = GetTickCount64();
        const uint64_t ageSec = now >= snap.lastPollOkTick ? (now - snap.lastPollOkTick) / 1000 : 0;
        out << L"Last successful Telegram poll: " << ageSec << L" sec ago\r\n";
    } else {
        out << L"Last successful Telegram poll: not recorded\r\n";
    }
    out << L"Bot token configured: " << (cfg.tokenEnc.empty() ? L"no" : L"yes") << L"\r\n";
    out << L"Telegram account paired: " << (cfg.authorizedUserId > 0 ? L"yes" : L"no") << L"\r\n";
    out << L"Support report is redacted; secrets and personal identifiers are omitted.\r\n";
    return out.str();
}

static const UINT kMsgTray    = WM_APP + 102;
static const UINT kMsgPairReq = WM_APP + 100;
static const UINT kMsgTestRes = WM_APP + 101;
static const UINT kMsgSwitchPage = WM_APP + 103;
static const UINT kMsgRebuildPage = WM_APP + 104;
static const UINT kMsgUninstallExit = WM_APP + 105;
static constexpr UINT_PTR kUiTimerId = 1;
static constexpr UINT_PTR kPageFadeTimerId = 2;
static UINT gTaskbarCreatedMessage = 0;

static std::wstring CurrentProcessMemorySummaryText() {
    static uint64_t lastSampleTick = 0;
    static std::wstring cachedText;
    static std::deque<std::pair<uint64_t, double>> history;
    const uint64_t now = GetTickCount64();
    if (!cachedText.empty() && now - lastSampleTick < 5000) return cachedText;

    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb = sizeof(counters);
    if (!GetProcessMemoryInfo(GetCurrentProcess(),
            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters))) {
        cachedText = L"Память NexusPC: измерение через Windows недоступно.";
        lastSampleTick = now;
        return cachedText;
    }
    const double currentMiB = static_cast<double>(counters.WorkingSetSize) / (1024.0 * 1024.0);
    history.emplace_back(now, currentMiB);
    while (!history.empty() && now - history.front().first > 60000) history.pop_front();

    std::wostringstream out;
    out << std::fixed << std::setprecision(1)
        << L"RAM: " << currentMiB << L" MiB WS | ";
    if (history.size() >= 2) {
        double minimum = history.front().second;
        double maximum = minimum;
        double sum = 0.0;
        for (const auto& sample : history) {
            minimum = std::min(minimum, sample.second);
            maximum = std::max(maximum, sample.second);
            sum += sample.second;
        }
        const double average = sum / static_cast<double>(history.size());
        out << L"60 с min " << minimum << L" / avg " << average << L" / max "
            << maximum << L" MiB (n=" << history.size() << L").";
    } else {
        out << L"60 с: сбор истории " << history.size() << L"/12 (каждые 5 с).";
    }
    cachedText = out.str();
    lastSampleTick = now;
    return cachedText;
}

// ---------------------------------------------------------------------------
// Widget framework
// ---------------------------------------------------------------------------

struct Widget {
    D2D1_RECT_F rc{};
    bool visible = true;
    std::vector<std::unique_ptr<Widget>> children;

    virtual ~Widget() = default;

    virtual void Draw(d2d::Renderer& r) {
        for (auto& c : children)
            if (c->visible) c->Draw(r);
    }
    virtual Widget* HitTest(float x, float y) {
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            if ((*it)->visible) {
                auto* h = (*it)->HitTest(x, y);
                if (h) return h;
            }
        }
        if (d2d::InRect(rc, x, y)) return this;
        return nullptr;
    }
    virtual bool Clickable() const { return false; }
    virtual void OnClick(class MainWindow& w) {}
};

struct ScrollViewport final : Widget {
    float contentHeight = 0.0f;
    float offset = 0.0f;

    float MaxOffset() const { return std::max(0.0f, contentHeight - (rc.bottom - rc.top)); }
    void ScrollBy(float delta) {
        const float next = std::clamp(offset + delta, 0.0f, MaxOffset());
        offset = next;
    }

    void Draw(d2d::Renderer& r) override {
        r.PushClip(rc);
        r.PushTranslation(0.0f, -offset);
        for (auto& child : children)
            if (child->visible) child->Draw(r);
        r.PopTransform();
        r.PopClip();

        const float viewHeight = rc.bottom - rc.top;
        if (contentHeight > viewHeight && viewHeight > 0.0f) {
            const float trackX = rc.right - 5.0f;
            const float trackTop = rc.top + 4.0f;
            const float trackBottom = rc.bottom - 4.0f;
            const float trackHeight = trackBottom - trackTop;
            const float thumbHeight = std::max(28.0f, trackHeight * viewHeight / contentHeight);
            const float travel = std::max(0.0f, trackHeight - thumbHeight);
            const float ratio = MaxOffset() > 0.0f ? offset / MaxOffset() : 0.0f;
            const float thumbTop = trackTop + travel * ratio;
            r.FillRoundRect(D2D1::RectF(trackX, trackTop, trackX + 3.0f, trackBottom), 2.0f,
                            d2d::colors::BarTrack());
            r.FillRoundRect(D2D1::RectF(trackX, thumbTop, trackX + 3.0f, thumbTop + thumbHeight), 2.0f,
                            d2d::colors::AccentDim());
        }
    }

    Widget* HitTest(float x, float y) override {
        if (!d2d::InRect(rc, x, y)) return nullptr;
        if (x >= rc.right - 10.0f) return this;
        const float contentY = y + offset;
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            if ((*it)->visible) {
                if (auto* hit = (*it)->HitTest(x, contentY)) return hit;
            }
        }
        return this;
    }
};

struct Label : Widget {
    std::wstring text;
    d2d::TextOptions opt;
    std::function<std::wstring()> dynamic;

    void Draw(d2d::Renderer& r) override {
        std::wstring t = dynamic ? dynamic() : text;
        r.Text(t, rc, opt);
    }
};

struct Card : Widget {
    std::wstring title;
    void Draw(d2d::Renderer& r) override {
        D2D1_RECT_F shadow = rc;
        shadow.top += 3.0f; shadow.bottom += 3.0f;
        r.FillRoundRect(shadow, 13.0f, d2d::colors::Shadow());
        r.FillRoundRect(rc, 13.0f, d2d::colors::CardBg());
        r.StrokeRoundRect(rc, 13.0f, 1.0f, d2d::colors::CardStroke());
        if (!title.empty()) {
            d2d::TextOptions to;
            to.size = 14.0f;
            to.weight = DWRITE_FONT_WEIGHT_SEMI_BOLD;
            to.color = d2d::colors::TextSub();
            D2D1_RECT_F trc = rc;
            trc.left += 17; trc.right -= 17;
            trc.top += 10; trc.bottom = trc.top + 22;
            r.Text(title, trc, to);
            r.Line(D2D1::Point2F(rc.left + 16, rc.top + 36),
                   D2D1::Point2F(rc.right - 16, rc.top + 36), 1.0f,
                   d2d::colors::Divider());
        }
        Widget::Draw(r);
    }
};

struct Button : Widget {
    enum Style { Primary, Normal, Danger, Subtle } style = Normal;
    std::wstring text;
    std::wstring glyph; // optional Segoe MDL2 Assets icon, drawn separately from the label
    std::function<void(MainWindow&)> onClick;
    bool disabled = false;
    bool hover = false;

    bool Clickable() const override { return !disabled; }
    void OnClick(MainWindow& w) override { if (onClick) onClick(w); }
    void Draw(d2d::Renderer& r) override {
        D2D1_COLOR_F fill, txt;
        switch (style) {
            case Primary: fill = (hover && !disabled) ? d2d::colors::PrimaryButtonHover() : d2d::colors::PrimaryButton();
                          txt = d2d::colors::PrimaryText(); break;
            case Danger:  fill = (hover && !disabled) ? d2d::colors::Danger() : d2d::colors::DangerDim();
                          txt = d2d::colors::C(255, 255, 255); break;
            case Normal:  fill = (hover && !disabled) ? d2d::colors::CardHover() : d2d::colors::ButtonBg();
                          txt = d2d::colors::Text(); break;
            case Subtle:  fill = (hover && !disabled) ? d2d::colors::CardHover() : d2d::colors::SubtleBg();
                          txt = d2d::colors::TextSub(); break;
        }
        if (disabled) { fill = d2d::colors::DisabledBg(); txt = d2d::colors::TextDim(); }
        r.FillRoundRect(rc, 6.0f, fill);
        r.StrokeRoundRect(rc, 6.0f, 1.0f, d2d::colors::CardStroke());
        d2d::TextOptions to;
        to.size = 13.0f;
        to.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        to.weight = DWRITE_FONT_WEIGHT_SEMI_BOLD;
        to.color = txt;
        if (!glyph.empty()) {
            d2d::TextOptions iconOptions;
            iconOptions.fontFamily = L"Segoe MDL2 Assets";
            iconOptions.size = 16.0f;
            iconOptions.color = txt;
            iconOptions.align = DWRITE_TEXT_ALIGNMENT_CENTER;
            D2D1_RECT_F iconRect = D2D1::RectF(rc.left + 8, rc.top, rc.left + 40, rc.bottom);
            r.Text(glyph, iconRect, iconOptions);
            to.align = DWRITE_TEXT_ALIGNMENT_LEADING;
            D2D1_RECT_F textRect = D2D1::RectF(rc.left + 44, rc.top, rc.right - 8, rc.bottom);
            r.Text(text, textRect, to);
        } else {
            r.Text(text, rc, to);
        }
    }
};

struct Toggle : Widget {
    std::wstring text;
    std::function<bool()> get;
    std::function<void(bool)> set;
    bool hover = false;
    float displayedOn = -1.0f;

    bool TargetOn() const { return (get && get()) ? 1.0f : 0.0f; }
    bool NeedsAnimation() {
        const float target = TargetOn();
        if (displayedOn < 0.0f) displayedOn = target;
        return std::fabs(target - displayedOn) > 0.012f;
    }
    bool Clickable() const override { return get != nullptr; }
    void OnClick(MainWindow& w) override { if (set) set(!get()); }
    void Draw(d2d::Renderer& r) override {
        const float target = TargetOn();
        if (displayedOn < 0.0f) displayedOn = target;
        displayedOn += (target - displayedOn) * 0.34f;
        if (std::fabs(target - displayedOn) < 0.012f) displayedOn = target;
        const float t = std::clamp(displayedOn, 0.0f, 1.0f);

        D2D1_RECT_F sw = rc;
        sw.left = rc.right - 44;
        sw.top = rc.top + (rc.bottom - rc.top) / 2 - 11;
        sw.bottom = sw.top + 22;
        const D2D1_COLOR_F off = d2d::colors::ToggleOff();
        const D2D1_COLOR_F on = d2d::colors::Accent();
        D2D1_COLOR_F fill{
            off.r + (on.r - off.r) * t,
            off.g + (on.g - off.g) * t,
            off.b + (on.b - off.b) * t,
            off.a + (on.a - off.a) * t
        };
        if (hover) fill.a = std::min(1.0f, fill.a + 0.10f);
        r.FillRoundRect(sw, 11.0f, fill);
        const float cx = sw.left + 11.0f + (sw.right - sw.left - 22.0f) * t;
        const float cy = (sw.top + sw.bottom) / 2;
        r.FillCircle(D2D1::Point2F(cx, cy), 8.0f, d2d::colors::Text());

        d2d::TextOptions to;
        to.size = 13.0f;
        to.color = d2d::colors::Text();
        D2D1_RECT_F trc = rc;
        trc.right = sw.left - 10;
        r.Text(text, trc, to);
    }
};

// Rounded background for a real EDIT control positioned on top
struct EditHost : Widget {
    HWND edit = nullptr;
    void Draw(d2d::Renderer& r) override {
        r.FillRoundRect(rc, 6.0f, d2d::colors::EditBg());
        r.StrokeRoundRect(rc, 6.0f, 1.0f, d2d::colors::CardStroke());
    }
};

// Status chip (colored dot + text)
struct Chip : Widget {
    std::function<std::wstring()> text;
    std::function<D2D1_COLOR_F()> color;
    void Draw(d2d::Renderer& r) override {
        D2D1_POINT_2F c{ rc.left + 8, (rc.top + rc.bottom) / 2 };
        r.FillCircle(c, 5.0f, color ? color() : d2d::colors::TextDim());
        d2d::TextOptions to;
        to.size = 13.0f;
        to.color = d2d::colors::Text();
        D2D1_RECT_F trc = rc;
        trc.left += 18;
        r.Text(text ? text() : L"", trc, to);
    }
};

// Usage bar (0..100)
struct Bar : Widget {
    std::function<float()> value;
    std::function<D2D1_COLOR_F()> color;
    float displayedValue = 0.0f;
    bool initialized = false;
    float TargetValue() const {
        float target = value ? value() : 0.0f;
        return std::max(0.0f, std::min(100.0f, target));
    }
    bool NeedsAnimation() {
        const float target = TargetValue();
        return !initialized ? target > 0.25f : std::fabs(target - displayedValue) > 0.35f;
    }
    void Draw(d2d::Renderer& r) override {
        const float target = TargetValue();
        if (!initialized) initialized = true;
        displayedValue += (target - displayedValue) * 0.30f;
        if (std::fabs(target - displayedValue) < 0.20f) displayedValue = target;
        const float v = std::max(0.0f, std::min(100.0f, displayedValue));
        r.FillRoundRect(rc, 4.0f, d2d::colors::BarTrack());
        if (v > 0.5f) {
            D2D1_RECT_F frc = rc;
            frc.right = frc.left + (frc.right - frc.left) * v / 100.0f;
            r.FillRoundRect(frc, 4.0f, color ? color() : d2d::colors::Accent());
        }
    }
};

// ---------------------------------------------------------------------------
// Main window
// ---------------------------------------------------------------------------

enum class Page { Dashboard, TgApi, Security, Wol, Settings, About };

class MainWindow {
public:
    bool Create(HINSTANCE hInst);
    void Show(int nCmdShow);
    void Tick();
    void ShowPairDialog(const bot::PairRequest& req);
    void OnTestResult(bool ok, const std::wstring& msg);
    HWND Hwnd() const { return hwnd_; }
    bool TrayAvailable() const { return trayAdded_; }

    // used by widget callbacks
    void SwitchPage(Page p);
    void RequestRebuild();
    void RequestUninstall();
    void RebuildPage();
    void ToggleTokenVisibility();
    void ChangeTheme(int theme);
    std::wstring GetEditText(HWND edit) const;

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT Proc(HWND, UINT, WPARAM, LPARAM);
    void OnPaint();
    void LayoutEdits();
    void ApplyPage(Page p);
    void StartPageFade();
    void UpdateTrayTip();
    void AddTrayIcon();
    void RemoveTrayIcon();

    void BuildDashboard(std::vector<std::unique_ptr<Widget>>& out, const D2D1_RECT_F& area);
    void BuildTgApi(std::vector<std::unique_ptr<Widget>>& out, const D2D1_RECT_F& area);
    void BuildSecurity(std::vector<std::unique_ptr<Widget>>& out, const D2D1_RECT_F& area);
    void BuildWol(std::vector<std::unique_ptr<Widget>>& out, const D2D1_RECT_F& area);
    void BuildSettings(std::vector<std::unique_ptr<Widget>>& out, const D2D1_RECT_F& area);
    void BuildAbout(std::vector<std::unique_ptr<Widget>>& out, const D2D1_RECT_F& area);

    HWND hwnd_ = nullptr;
    d2d::Renderer renderer_;
    NOTIFYICONDATAW tray_{};
    bool trayAdded_ = false;
    bool trayIconOwned_ = false;
    bool balloonShown_ = false;

    Page page_ = Page::Dashboard;
    std::vector<std::unique_ptr<Widget>> widgets_;

    HWND tokenEdit_ = nullptr, apiBaseEdit_ = nullptr;
    HWND macEdit_ = nullptr, bcastEdit_ = nullptr, portEdit_ = nullptr;
    HFONT editFont_ = nullptr;
    bool tokenVisible_ = false;
    Button* tokenVisibilityButton_ = nullptr; // non-owning pointer into widgets_; cleared before rebuild

    Widget* hover_ = nullptr;
    Widget* pressed_ = nullptr;
    std::wstring testMsg_;
    bool testOk_ = false;
    bool inWidgetCallback_ = false;
    bool pendingRebuild_ = false;
    float pageFadeAlpha_ = 0.0f;
    unsigned barAnimationTicks_ = 0;
    uint64_t lastTrayTipTick_ = 0;

    float S() const { return renderer_.DpiScale(); }
};

static MainWindow* g_main = nullptr;

// ---------------------------------------------------------------------------
// Marshaling helpers
// ---------------------------------------------------------------------------

void PostPairRequest(const bot::PairRequest& req) {
    if (g_main && g_main->Hwnd() && IsWindow(g_main->Hwnd())) {
        auto* copy = new bot::PairRequest(req);
        if (!PostMessageW(g_main->Hwnd(), kMsgPairReq, 0, (LPARAM)copy)) delete copy;
    }
}

void PostTestResult(bool ok, const std::wstring& message) {
    if (g_main && g_main->Hwnd() && IsWindow(g_main->Hwnd())) {
        auto* copy = new std::wstring(message);
        if (!PostMessageW(g_main->Hwnd(), kMsgTestRes, ok ? 1 : 0, (LPARAM)copy)) delete copy;
    }
}

bool CreateMainWindowInternal(HINSTANCE hInst) {
    if (!g_main) {
        g_main = new MainWindow();
        if (!g_main->Create(hInst)) {
            delete g_main;
            g_main = nullptr;
            return false;
        }
    }
    return true;
}

void CreateMainWindow(bool startHidden) {
    if (!g_main) return;
    auto cfg = config::StoreInstance().Snapshot();
    // A normal launch follows the explicit preference only; startHidden is
    // independent from close-to-tray behavior and defaults to false.
    // Hidden startup is only safe when a tray entry point is available.
    bool hide = (startHidden || cfg.startHidden) && cfg.showTrayIcon && g_main->TrayAvailable();
    g_main->Show(hide ? SW_HIDE : SW_SHOWNORMAL);
    if (!cfg.firstRunDone) {
        cfg.firstRunDone = true;
        if (!config::StoreInstance().Update(cfg))
            logger::Warn("ui", "could not persist firstRunDone flag; setup may be shown again");
    }
}

// ---------------------------------------------------------------------------
// MainWindow core
// ---------------------------------------------------------------------------

bool MainWindow::Create(HINSTANCE hInst) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &MainWindow::WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"NexusPCControlMainWindow";
    wc.hbrBackground = nullptr;
    RegisterClassExW(&wc);

    UINT initialDpi = GetDpiForSystem();
    if (initialDpi == 0) initialDpi = 96;
    RECT wr{ 0, 0, MulDiv(1180, (int)initialDpi, 96), MulDiv(780, (int)initialDpi, 96) };
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    hwnd_ = CreateWindowExW(0, wc.lpszClassName, L"Nexus PC Control | ZCode",
                            WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                            wr.right - wr.left, wr.bottom - wr.top,
                            nullptr, nullptr, hInst, this);
    if (!hwnd_) return false;

    if (!renderer_.Init(hwnd_)) {
        // WM_NCCREATE has already stored this in GWLP_USERDATA. Destroy the
        // HWND while this object is still alive so it cannot outlive MainWindow.
        HWND failedWindow = hwnd_;
        hwnd_ = nullptr;
        if (failedWindow) DestroyWindow(failedWindow);
        return false;
    }

    auto mkEdit = [&](HWND& out, bool password) {
        DWORD style = WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | (password ? ES_PASSWORD : 0);
        out = CreateWindowExW(0, L"EDIT", L"", style, 0, 0, 100, 24, hwnd_, nullptr,
                              GetModuleHandleW(nullptr), nullptr);
        if (password) SendMessageW(out, EM_SETPASSWORDCHAR, 0x25CF, 0);
        return out;
    };
    mkEdit(tokenEdit_, true);
    mkEdit(apiBaseEdit_, false);
    mkEdit(macEdit_, false);
    mkEdit(bcastEdit_, false);
    mkEdit(portEdit_, false);
    editFont_ = CreateFontW((int)(14 * S()), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    for (HWND e : { tokenEdit_, apiBaseEdit_, macEdit_, bcastEdit_, portEdit_ })
        SendMessageW(e, WM_SETFONT, (WPARAM)editFont_, TRUE);

    auto cfg = config::StoreInstance().Snapshot();
    d2d::SetThemeMode(static_cast<d2d::ThemeMode>(std::clamp(cfg.uiTheme, 0, 2)));
    SetWindowTextW(apiBaseEdit_, cfg.apiBase.c_str());
    SetWindowTextW(macEdit_, cfg.wol.mac.c_str());
    SetWindowTextW(bcastEdit_, cfg.wol.broadcast.c_str());
    SetWindowTextW(portEdit_, util::Fmt(L"%u", cfg.wol.port).c_str());

    if (!gTaskbarCreatedMessage) gTaskbarCreatedMessage = RegisterWindowMessageW(L"TaskbarCreated");
    AddTrayIcon();
    SetTimer(hwnd_, kUiTimerId, 1000, nullptr);
    RebuildPage();
    logger::InfoW(MOD, L"main window created; hwnd=" + std::to_wstring(reinterpret_cast<uintptr_t>(hwnd_)) +
                  L"; thread=" + std::to_wstring(GetCurrentThreadId()));

    // Do not change HKCU\Run here. If config loading failed, the defaults
    // are intentionally untrusted and must not be interpreted as a request to
    // delete an existing autostart entry. Explicit user toggles update it.
    return true;
}

void MainWindow::Show(int nCmdShow) {
    ShowWindow(hwnd_, nCmdShow);
    if (nCmdShow != SW_HIDE) SetForegroundWindow(hwnd_);
}

std::wstring MainWindow::GetEditText(HWND edit) const {
    wchar_t buf[1024]{};
    int n = GetWindowTextW(edit, buf, 1024);
    return std::wstring(buf, (size_t)n);
}

void MainWindow::ChangeTheme(int theme) {
    if (theme < 0 || theme > 2) return;
    auto& store = config::StoreInstance();
    auto cfg = store.Snapshot();
    if (cfg.uiTheme == theme) return;
    cfg.uiTheme = theme;
    if (!store.Update(cfg)) {
        app::MessageBoxInfo(hwnd_, L"Внешний вид",
            L"Не удалось сохранить тему. Предыдущее оформление оставлено без изменений.", MB_ICONERROR);
        return;
    }
    d2d::SetThemeMode(static_cast<d2d::ThemeMode>(theme));
    StartPageFade();
    RequestRebuild();
    for (HWND edit : { tokenEdit_, apiBaseEdit_, macEdit_, bcastEdit_, portEdit_ })
        if (edit && IsWindow(edit)) InvalidateRect(edit, nullptr, TRUE);
    if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
    logger::Info(MOD, "UI theme changed and saved: " + std::to_string(theme));
}

static const wchar_t* PageName(Page p) {
    switch (p) {
        case Page::Dashboard: return L"Dashboard";
        case Page::TgApi: return L"Telegram";
        case Page::Security: return L"Security";
        case Page::Wol: return L"Wake-on-LAN";
        case Page::Settings: return L"Settings";
        case Page::About: return L"About";
    }
    return L"Unknown";
}

void MainWindow::SwitchPage(Page p) {
    // Never destroy the widget whose std::function callback is currently running.
    if (!hwnd_ || !IsWindow(hwnd_)) return;
    if (!PostMessageW(hwnd_, kMsgSwitchPage, static_cast<WPARAM>(p), 0)) {
        logger::Error(MOD, "failed to queue page switch; Win32 error=" + std::to_string(GetLastError()));
    }
}

void MainWindow::RequestRebuild() {
    if (!hwnd_ || !IsWindow(hwnd_)) return;
    if (!PostMessageW(hwnd_, kMsgRebuildPage, 0, 0))
        logger::Error(MOD, "failed to queue page rebuild; Win32 error=" + std::to_string(GetLastError()));
}

void MainWindow::ApplyPage(Page p) {
    const Page previous = page_;
    if (p == previous) return;
    logger::InfoW(MOD, std::wstring(L"page transition begin: ") + PageName(previous) +
                  L" -> " + PageName(p) + L"; thread=" + std::to_wstring(GetCurrentThreadId()));
    page_ = p;
    RebuildPage();
    StartPageFade();
    InvalidateRect(hwnd_, nullptr, FALSE);
    logger::InfoW(MOD, std::wstring(L"page transition complete: ") + PageName(page_));
}

void MainWindow::StartPageFade() {
    pageFadeAlpha_ = 0.12f;
    barAnimationTicks_ = (page_ == Page::Dashboard) ? 14u : 0u;
    if (hwnd_) SetTimer(hwnd_, kPageFadeTimerId, 16, nullptr);
}

void MainWindow::RequestUninstall() {
    if (!hwnd_) return;
    std::vector<wchar_t> path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) {
        app::MessageBoxInfo(hwnd_, L"Удаление Nexus PC Control",
            L"Не удалось определить путь установленного приложения.", MB_ICONERROR);
        return;
    }
    std::wstring exe(path.data(), length);
    const size_t slash = exe.find_last_of(L"\\/");
    const std::wstring dir = slash == std::wstring::npos ? L"." : exe.substr(0, slash);
    const std::wstring uninstaller = dir + L"\\unins000.exe";
    if (GetFileAttributesW(uninstaller.c_str()) == INVALID_FILE_ATTRIBUTES) {
        app::MessageBoxInfo(hwnd_, L"Удаление Nexus PC Control",
            L"Не найден unins000.exe. Похоже, запущена portable-копия или установка повреждена. "
            L"Для установленной версии используйте пункт «Удалить» в параметрах Windows.", MB_ICONWARNING);
        return;
    }
    const int answer = MessageBoxW(hwnd_,
        L"Удалить Nexus PC Control с этого компьютера?\n\n"
        L"Будут удалены приложение, ярлыки и запись автозапуска. После запуска деинсталлятора "
        L"он отдельно предложит удалить или сохранить настройки, журнал и токен Telegram.\n\n"
        L"Продолжить?",
        L"Полное удаление Nexus PC Control", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
    if (answer != IDYES) return;

    HINSTANCE launched = ShellExecuteW(hwnd_, L"open", uninstaller.c_str(), nullptr,
                                       dir.c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(launched) <= 32) {
        app::MessageBoxInfo(hwnd_, L"Удаление Nexus PC Control",
            L"Не удалось запустить деинсталлятор. Проверьте права доступа и файл unins000.exe.", MB_ICONERROR);
        logger::Error(MOD, "failed to start uninstaller; ShellExecute code=" +
                           std::to_string(reinterpret_cast<INT_PTR>(launched)));
        return;
    }
    logger::Info(MOD, "uninstaller launched from About page; exiting application");
    PostMessageW(hwnd_, kMsgUninstallExit, 0, 0);
}

void MainWindow::AddTrayIcon() {
    const auto cfg = config::StoreInstance().Snapshot();
    if (!cfg.showTrayIcon) { RemoveTrayIcon(); return; }
    if (trayAdded_) return;
    // LoadImage without LR_SHARED returns an owned HICON. Release any icon
    // left from a failed registration or an Explorer restart before reload.
    if (trayIconOwned_ && tray_.hIcon) DestroyIcon(tray_.hIcon);
    tray_.hIcon = nullptr;
    trayIconOwned_ = false;
    memset(&tray_, 0, sizeof(tray_));
    tray_.cbSize = sizeof(tray_);
    tray_.hWnd = hwnd_;
    tray_.uID = 1;
    tray_.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    tray_.uCallbackMessage = kMsgTray;
    HICON loadedIcon = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1),
                                         IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    tray_.hIcon = loadedIcon ? loadedIcon : LoadIconW(nullptr, IDI_APPLICATION);
    trayIconOwned_ = loadedIcon != nullptr;
    wcscpy_s(tray_.szTip, L"Nexus PC Control");
    trayAdded_ = Shell_NotifyIconW(NIM_ADD, &tray_) != FALSE;
    if (!trayAdded_) {
        logger::Warn(MOD, "Shell_NotifyIcon(NIM_ADD) failed; tray icon is unavailable");
        if (trayIconOwned_ && tray_.hIcon) DestroyIcon(tray_.hIcon);
        tray_.hIcon = nullptr;
        trayIconOwned_ = false;
    } else {
        logger::Info(MOD, "tray icon registered");
    }
}

void MainWindow::RemoveTrayIcon() {
    if (trayAdded_) Shell_NotifyIconW(NIM_DELETE, &tray_);
    trayAdded_ = false;
    // LoadImage handles are owned; the LoadIcon system fallback is shared.
    if (trayIconOwned_ && tray_.hIcon) DestroyIcon(tray_.hIcon);
    tray_.hIcon = nullptr;
    trayIconOwned_ = false;
}

void MainWindow::UpdateTrayTip() {
    if (!config::StoreInstance().Snapshot().showTrayIcon) { RemoveTrayIcon(); return; }
    if (!trayAdded_) { AddTrayIcon(); if (!trayAdded_) return; }
    auto st = app::Instance().BotRef().GetState();
    wchar_t tip[128];
    std::swprintf(tip, 128, L"Nexus PC Control — %ls", bot::StateName(st));
    wcscpy_s(tray_.szTip, tip);
    if (!Shell_NotifyIconW(NIM_MODIFY, &tray_)) {
        trayAdded_ = false;
        AddTrayIcon();
    }
}

void MainWindow::ToggleTokenVisibility() {
    if (!tokenEdit_ || !IsWindow(tokenEdit_)) {
        logger::Error(MOD, "token visibility toggle requested without a valid edit HWND");
        return;
    }
    tokenVisible_ = !tokenVisible_;
    LONG_PTR style = GetWindowLongPtrW(tokenEdit_, GWL_STYLE);
    if (tokenVisible_) {
        style &= ~ES_PASSWORD;
        SendMessageW(tokenEdit_, EM_SETPASSWORDCHAR, 0, 0);
    } else {
        style |= ES_PASSWORD;
        SendMessageW(tokenEdit_, EM_SETPASSWORDCHAR, 0x25CF, 0);
    }
    SetWindowLongPtrW(tokenEdit_, GWL_STYLE, style);
    SetWindowPos(tokenEdit_, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    InvalidateRect(tokenEdit_, nullptr, TRUE);
    if (tokenVisibilityButton_)
        tokenVisibilityButton_->text = tokenVisible_ ? L"Скрыть" : L"Показать";
    // A hidden/minimized window is served by the tray and does not need
    // periodic painting. The timer still refreshes tray state above.
    if (hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_))
        InvalidateRect(hwnd_, nullptr, FALSE);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

static void BuildSidebar(std::vector<std::unique_ptr<Widget>>& out,
                         const D2D1_RECT_F& area, Page active);

void MainWindow::RebuildPage() {
    // Nested modal loops can dispatch WM_SIZE or queued refreshes while an onClick
    // callback is still on the stack. Defer destruction until that callback returns.
    if (inWidgetCallback_) {
        pendingRebuild_ = true;
        return;
    }
    pendingRebuild_ = false;
    // All pointers into widgets_ must be cleared before destroying the tree.
    tokenVisibilityButton_ = nullptr;
    hover_ = nullptr;
    pressed_ = nullptr;
    if (hwnd_ && GetCapture() == hwnd_) ReleaseCapture();
    widgets_.clear();
    RECT rc;
    GetClientRect(hwnd_, &rc);
    float s = S();
    float W = (rc.right - rc.left) / s;
    float H = (rc.bottom - rc.top) / s;
    float sidebarW = 220;

    auto sidebar = std::make_unique<Widget>();
    sidebar->rc = D2D1::RectF(0, 0, sidebarW, H);
    BuildSidebar(sidebar->children, sidebar->rc, page_);

    D2D1_RECT_F area = D2D1::RectF(sidebarW + 24, 16, W - 24, H - 16);
    switch (page_) {
        case Page::Dashboard: BuildDashboard(widgets_, area); break;
        case Page::TgApi:     BuildTgApi(widgets_, area); break;
        case Page::Security:  BuildSecurity(widgets_, area); break;
        case Page::Wol:       BuildWol(widgets_, area); break;
        case Page::Settings:  BuildSettings(widgets_, area); break;
        case Page::About:     BuildAbout(widgets_, area); break;
    }

    widgets_.push_back(std::move(sidebar));
    LayoutEdits();
}

static void BuildSidebar(std::vector<std::unique_ptr<Widget>>& out,
                         const D2D1_RECT_F& area, Page active) {
    // background drawn first
    struct BgWidget : Widget {
        void Draw(d2d::Renderer& r) override {
            r.FillRect(rc, d2d::colors::SidebarBg());
            r.FillRect(D2D1::RectF(rc.right - 1, 0, rc.right, rc.bottom),
                       d2d::colors::CardStroke());
        }
    };
    auto bgw = std::make_unique<BgWidget>();
    bgw->rc = area;
    out.push_back(std::move(bgw));

    auto logo = std::make_unique<Label>();
    logo->rc = D2D1::RectF(16, 20, area.right - 8, 46);
    logo->text = L"Nexus PC Control";
    logo->opt.size = 16;
    logo->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
    logo->opt.color = d2d::colors::Brand();
    out.push_back(std::move(logo));

    auto sub = std::make_unique<Label>();
    sub->rc = D2D1::RectF(16, 44, area.right - 8, 62);
    sub->text = L"Управление ПК через Telegram";
    sub->opt.size = 10.5f;
    sub->opt.color = d2d::colors::TextDim();
    out.push_back(std::move(sub));

    struct Item { Page page; const wchar_t* label; const wchar_t* glyph; };
    Item items[] = {
        { Page::Dashboard, L"Главная",      L"\uE80F" },
        { Page::TgApi,     L"Telegram",     L"\uE774" },
        { Page::Security,  L"Безопасность", L"\uE72E" },
        { Page::Wol,       L"Wake-on-LAN",  L"\uE7E8" },
        { Page::Settings,  L"Настройки",    L"\uE713" },
        { Page::About,     L"О программе",  L"\uE946" },
    };
    float y = 84;
    for (auto& it : items) {
        bool isActive = it.page == active;
        auto nav = std::make_unique<Button>();
        nav->rc = D2D1::RectF(10, y, area.right - 10, y + 38);
        nav->text = it.label;
        nav->glyph = it.glyph;
        nav->style = isActive ? Button::Primary : Button::Subtle;
        nav->onClick = [p = it.page](MainWindow& w) { w.SwitchPage(p); };
        out.push_back(std::move(nav));
        y += 42;
    }
}

void MainWindow::LayoutEdits() {
    struct Found { HWND edit = nullptr; D2D1_RECT_F rc{}; };
    std::function<Found(const std::unique_ptr<Widget>&, HWND)> rec =
        [&](const std::unique_ptr<Widget>& wgt, HWND target) -> Found {
        if (!wgt->visible) return {};
        if (auto* eh = dynamic_cast<EditHost*>(wgt.get())) {
            if (eh->edit == target) return { eh->edit, eh->rc };
        }
        for (auto& c : wgt->children) {
            auto f = rec(c, target);
            if (f.edit) return f;
        }
        return {};
    };
    auto findHost = [&](HWND target) -> Found {
        for (auto& w : widgets_) {
            auto f = rec(w, target);
            if (f.edit) return f;
        }
        return {};
    };
    auto place = [&](HWND edit, bool show) {
        if (!edit) return;
        if (!show) { ShowWindow(edit, SW_HIDE); return; }
        auto f = findHost(edit);
        if (!f.edit) { ShowWindow(edit, SW_HIDE); return; }
        float s = S();
        SetWindowPos(edit, HWND_TOP,
                     (int)(f.rc.left * s), (int)(f.rc.top * s),
                     (int)((f.rc.right - f.rc.left) * s),
                     (int)((f.rc.bottom - f.rc.top) * s),
                     SWP_NOACTIVATE);
        ShowWindow(edit, SW_SHOW);
    };

    bool tokenPage = page_ == Page::TgApi;
    bool wolPage = page_ == Page::Wol;
    place(tokenEdit_,   tokenPage);
    place(apiBaseEdit_, tokenPage);
    place(macEdit_,     wolPage);
    place(bcastEdit_,   wolPage);
    place(portEdit_,    wolPage);
}

// ---------------------------------------------------------------------------
// Page builders
// ---------------------------------------------------------------------------

static bool QuerySystemDriveUsage(uint64_t& freeBytesOut, uint64_t& totalBytesOut) {
    wchar_t windowsDir[MAX_PATH]{};
    const UINT length = GetWindowsDirectoryW(windowsDir, MAX_PATH);
    if (length < 3 || length >= MAX_PATH) return false;
    const std::wstring root(windowsDir, windowsDir + 3);
    ULARGE_INTEGER freeBytes{}, totalBytes{};
    if (!GetDiskFreeSpaceExW(root.c_str(), &freeBytes, &totalBytes, nullptr) || !totalBytes.QuadPart)
        return false;
    freeBytesOut = freeBytes.QuadPart;
    totalBytesOut = totalBytes.QuadPart;
    return true;
}

void MainWindow::BuildDashboard(std::vector<std::unique_ptr<Widget>>& out,
                                const D2D1_RECT_F& area) {
    float W = area.right - area.left;
    const float gap = 16.0f;
    const float cardTop = area.top + 62.0f;
    const float cardW = (W - gap * 2.0f) / 3.0f;
    const float cardH1 = 198.0f;
    const float cardH2 = 156.0f;

    // Dashboard hero: stronger hierarchy without adding another heavyweight framework.
    auto hero = std::make_unique<Label>();
    hero->rc = D2D1::RectF(area.left, area.top - 2.0f, area.left + W * 0.62f, area.top + 30.0f);
    hero->text = L"Обзор системы";
    hero->opt.size = 23.0f;
    hero->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
    hero->opt.color = d2d::colors::Text();
    out.push_back(std::move(hero));

    auto subtitle = std::make_unique<Label>();
    subtitle->rc = D2D1::RectF(area.left + 1.0f, area.top + 31.0f, area.left + W * 0.75f, area.top + 52.0f);
    subtitle->text = L"Производительность, подключение и состояние фонового агента";
    subtitle->opt.size = 11.5f;
    subtitle->opt.color = d2d::colors::TextDim();
    out.push_back(std::move(subtitle));

    auto live = std::make_unique<Chip>();
    live->rc = D2D1::RectF(area.right - 174.0f, area.top + 5.0f, area.right - 8.0f, area.top + 31.0f);
    live->text = []() { return sysmon::MonitorInstance().Get().agentHealthy ? std::wstring(L"Мониторинг активен") : std::wstring(L"Ожидание мониторинга"); };
    live->color = []() { return sysmon::MonitorInstance().Get().agentHealthy ? d2d::colors::Success() : d2d::colors::Warning(); };
    out.push_back(std::move(live));

    auto bigLabel = [](std::function<std::wstring()> t, D2D1_RECT_F rc, D2D1_COLOR_F c) {
        auto l = std::make_unique<Label>();
        l->rc = rc;
        l->dynamic = std::move(t);
        l->opt.size = 34;
        l->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
        l->opt.align = DWRITE_TEXT_ALIGNMENT_CENTER;
        l->opt.color = c;
        return l;
    };

    // --- Card 1: PC status ---
    auto c1 = std::make_unique<Card>();
    c1->rc = D2D1::RectF(area.left, cardTop, area.left + cardW, cardTop + cardH1);
    c1->title = L"Состояние ПК";
    {
        auto chip = std::make_unique<Chip>();
        chip->rc = D2D1::RectF(area.left + 16, cardTop + 44, area.left + cardW - 16, cardTop + 70);
        chip->text = []() {
            auto s = sysmon::MonitorInstance().Get();
            if (s.agentHealthy && s.tg == sysmon::TgState::Online) return std::wstring(L"Онлайн");
            if (s.net == sysmon::NetState::Offline) return std::wstring(L"Нет сети");
            return std::wstring(L"Неизвестно");
        };
        chip->color = []() {
            auto s = sysmon::MonitorInstance().Get();
            if (s.agentHealthy && s.tg == sysmon::TgState::Online) return d2d::colors::Success();
            if (s.net == sysmon::NetState::Offline) return d2d::colors::Danger();
            return d2d::colors::Warning();
        };
        c1->children.push_back(std::move(chip));

        auto up = std::make_unique<Label>();
        up->rc = D2D1::RectF(area.left + 16, cardTop + 76, area.left + cardW - 16, cardTop + 120);
        up->dynamic = []() {
            auto s = sysmon::MonitorInstance().Get();
            return L"Время работы: " + util::FormatUptime(s.uptimeSec);
        };
        up->opt.size = 13;
        up->opt.color = d2d::colors::TextSub();
        c1->children.push_back(std::move(up));

        auto ag = std::make_unique<Label>();
        ag->rc = D2D1::RectF(area.left + 16, cardTop + 118, area.left + cardW - 16, cardTop + 160);
        ag->dynamic = []() {
            auto s = sysmon::MonitorInstance().Get();
            if (!s.lastPollOkTick) return std::wstring(L"Агент: ожидание...");
            uint64_t delta = (GetTickCount64() - s.lastPollOkTick) / 1000;
            wchar_t b[80];
            std::swprintf(b, 80, L"Агент активен, опрос %llu с назад", (unsigned long long)delta);
            return std::wstring(b);
        };
        ag->opt.size = 12;
        ag->opt.color = d2d::colors::TextDim();
        c1->children.push_back(std::move(ag));
    }
    out.push_back(std::move(c1));

    // --- Card 2: CPU ---
    auto c2 = std::make_unique<Card>();
    c2->rc = D2D1::RectF(area.left + cardW + gap, cardTop,
                         area.left + cardW * 2 + gap, cardTop + cardH1);
    c2->title = L"Процессор";
    {
        D2D1_RECT_F crc = c2->rc;
        auto pct = bigLabel([]() {
            wchar_t b[32]; std::swprintf(b, 32, L"%.0f%%", sysmon::MonitorInstance().Get().cpuPercent);
            return std::wstring(b);
        }, D2D1::RectF(crc.left + 16, crc.top + 48, crc.right - 16, crc.top + 110),
           d2d::colors::Accent());
        c2->children.push_back(std::move(pct));

        auto bar = std::make_unique<Bar>();
        bar->rc = D2D1::RectF(crc.left + 16, crc.top + 122, crc.right - 16, crc.top + 134);
        bar->value = []() { return (float)sysmon::MonitorInstance().Get().cpuPercent; };
        bar->color = []() { return d2d::colors::Accent(); };
        c2->children.push_back(std::move(bar));

        auto note = std::make_unique<Label>();
        note->rc = D2D1::RectF(crc.left + 16, crc.top + 140, crc.right - 16, crc.top + 168);
        note->dynamic = []() { return L"Всего логических процессоров: " + std::to_wstring(util::NumProcessors()); };
        note->opt.size = 11.5f;
        note->opt.color = d2d::colors::TextDim();
        c2->children.push_back(std::move(note));
    }
    out.push_back(std::move(c2));

    // --- Card 3: RAM ---
    auto c3 = std::make_unique<Card>();
    c3->rc = D2D1::RectF(area.left + (cardW + gap) * 2, cardTop,
                         area.left + cardW * 3 + gap * 2, cardTop + cardH1);
    c3->title = L"Оперативная память";
    {
        D2D1_RECT_F crc = c3->rc;
        auto pct = bigLabel([]() {
            wchar_t b[32]; std::swprintf(b, 32, L"%.0f%%", sysmon::MonitorInstance().Get().ramPercent);
            return std::wstring(b);
        }, D2D1::RectF(crc.left + 16, crc.top + 48, crc.right - 16, crc.top + 110),
           d2d::colors::TgBlue());
        c3->children.push_back(std::move(pct));

        auto bar = std::make_unique<Bar>();
        bar->rc = D2D1::RectF(crc.left + 16, crc.top + 122, crc.right - 16, crc.top + 134);
        bar->value = []() { return (float)sysmon::MonitorInstance().Get().ramPercent; };
        bar->color = []() { return d2d::colors::TgBlue(); };
        c3->children.push_back(std::move(bar));

        auto note = std::make_unique<Label>();
        note->rc = D2D1::RectF(crc.left + 16, crc.top + 140, crc.right - 16, crc.top + 168);
        note->dynamic = []() {
            auto s = sysmon::MonitorInstance().Get();
            return util::FormatBytesGB(s.ramUsedBytes) + L" из " + util::FormatBytesGB(s.ramTotalBytes);
        };
        note->opt.size = 11.5f;
        note->opt.color = d2d::colors::TextDim();
        c3->children.push_back(std::move(note));
    }
    out.push_back(std::move(c3));

    // --- Row 2: Telegram + Network ---
    float y2 = cardTop + cardH1 + gap;
    float halfW = (W - gap) / 2;

    auto c4 = std::make_unique<Card>();
    c4->rc = D2D1::RectF(area.left, y2, area.left + halfW, y2 + cardH2);
    c4->title = L"Telegram";
    {
        auto chip = std::make_unique<Chip>();
        chip->rc = D2D1::RectF(area.left + 16, y2 + 40, area.left + halfW - 16, y2 + 66);
        chip->text = []() {
            auto& b = app::Instance().BotRef();
            auto st = b.GetState();
            std::wstring s = bot::StateName(st);
            if (st == bot::State::Connected && !b.GetBotUsername().empty())
                s += L"  ·  @" + b.GetBotUsername();
            return s;
        };
        chip->color = []() {
            auto st = app::Instance().BotRef().GetState();
            if (st == bot::State::Connected) return d2d::colors::Success();
            if (st == bot::State::AuthError) return d2d::colors::Danger();
            if (st == bot::State::Paused) return d2d::colors::Warning();
            return d2d::colors::TextDim();
        };
        c4->children.push_back(std::move(chip));

        auto hint = std::make_unique<Label>();
        hint->rc = D2D1::RectF(area.left + 16, y2 + 72, area.left + halfW - 16, y2 + 98);
        hint->dynamic = []() {
            auto& b = app::Instance().BotRef();
            auto st = b.GetState();
            std::wstring err = b.GetStateError();
            if (!err.empty()) return err;
            switch (st) {
                case bot::State::Connected: return std::wstring(L"Длинный опрос активен (25 с)");
                case bot::State::NoToken:   return std::wstring(L"Введите токен в разделе «Telegram»");
                case bot::State::Paused:    return std::wstring(L"Бот приостановлен через меню трея");
                default:                    return std::wstring(L"Ожидание соединения...");
            }
        };
        hint->opt.size = 12;
        hint->opt.color = d2d::colors::TextDim();
        c4->children.push_back(std::move(hint));

        auto btn = std::make_unique<Button>();
        btn->rc = D2D1::RectF(area.left + 16, y2 + 106, area.left + 146, y2 + 132);
        btn->text = L"Настроить";
        btn->style = Button::Subtle;
        btn->onClick = [](MainWindow& w) { w.SwitchPage(Page::TgApi); };
        c4->children.push_back(std::move(btn));
    }
    out.push_back(std::move(c4));

    auto c5 = std::make_unique<Card>();
    float x5 = area.left + halfW + gap;
    c5->rc = D2D1::RectF(x5, y2, x5 + halfW, y2 + cardH2);
    c5->title = L"Сеть";
    {
        auto chip = std::make_unique<Chip>();
        chip->rc = D2D1::RectF(x5 + 16, y2 + 40, x5 + halfW - 16, y2 + 66);
        chip->text = []() {
            auto s = sysmon::MonitorInstance().Get();
            switch (s.net) {
                case sysmon::NetState::Online:  return std::wstring(L"Интернет доступен");
                case sysmon::NetState::Offline: return std::wstring(L"Нет интернета");
                default:                        return std::wstring(L"Проверка...");
            }
        };
        chip->color = []() {
            auto s = sysmon::MonitorInstance().Get();
            switch (s.net) {
                case sysmon::NetState::Online:  return d2d::colors::Success();
                case sysmon::NetState::Offline: return d2d::colors::Danger();
                default:                        return d2d::colors::TextDim();
            }
        };
        c5->children.push_back(std::move(chip));

        auto note1 = std::make_unique<Label>();
        note1->rc = D2D1::RectF(x5 + 16, y2 + 74, x5 + halfW - 16, y2 + 96);
        note1->text = L"Интернет и бот проверяются отдельно.";
        note1->opt.size = 11.0f;
        note1->opt.color = d2d::colors::TextDim();
        c5->children.push_back(std::move(note1));

        auto note2 = std::make_unique<Label>();
        note2->rc = D2D1::RectF(x5 + 16, y2 + 98, x5 + halfW - 16, y2 + 120);
        note2->text = L"Интернет может работать, даже если бот не подключён.";
        note2->opt.size = 11.0f;
        note2->opt.color = d2d::colors::TextDim();
        c5->children.push_back(std::move(note2));
    }
    out.push_back(std::move(c5));

    // --- Row 3: storage, hardware summary, agent diagnostics ---
    const float y3 = y2 + cardH2 + gap;
    const float thirdW = (W - gap * 2.0f) / 3.0f;
    const float thirdH = 138.0f;

    // System drive: useful capacity information without scanning the disk.
    auto disk = std::make_unique<Card>();
    disk->rc = D2D1::RectF(area.left, y3, area.left + thirdW, y3 + thirdH);
    disk->title = L"Диск C:";
    {
        auto detail = std::make_unique<Label>();
        detail->rc = D2D1::RectF(area.left + 16, y3 + 42, area.left + thirdW - 16, y3 + 68);
        detail->dynamic = []() {
            uint64_t freeBytes = 0, totalBytes = 0;
            if (!QuerySystemDriveUsage(freeBytes, totalBytes))
                return std::wstring(L"Нет данных о системном диске");
            const uint64_t used = totalBytes - freeBytes;
            return util::FormatBytesGB(used) + L" занято из " + util::FormatBytesGB(totalBytes);
        };
        detail->opt.size = 12.0f;
        detail->opt.color = d2d::colors::TextSub();
        disk->children.push_back(std::move(detail));
        auto bar = std::make_unique<Bar>();
        bar->rc = D2D1::RectF(area.left + 16, y3 + 78, area.left + thirdW - 16, y3 + 90);
        bar->value = []() {
            uint64_t freeBytes = 0, totalBytes = 0;
            if (!QuerySystemDriveUsage(freeBytes, totalBytes) || !totalBytes) return 0.0f;
            return static_cast<float>(100.0 * static_cast<double>(totalBytes - freeBytes) /
                                      static_cast<double>(totalBytes));
        };
        bar->color = []() { return d2d::colors::TgBlue(); };
        disk->children.push_back(std::move(bar));
        auto free = std::make_unique<Label>();
        free->rc = D2D1::RectF(area.left + 16, y3 + 96, area.left + thirdW - 16, y3 + 116);
        free->dynamic = []() {
            uint64_t freeBytes = 0, totalBytes = 0;
            if (!QuerySystemDriveUsage(freeBytes, totalBytes)) return std::wstring(L"Свободно: нет данных");
            return L"Свободно: " + util::FormatBytesGB(freeBytes);
        };
        free->opt.size = 11.0f;
        free->opt.color = d2d::colors::TextDim();
        disk->children.push_back(std::move(free));
    }
    out.push_back(std::move(disk));

    // Hardware summary. Process count is cached to avoid enumerating processes on every paint.
    auto system = std::make_unique<Card>();
    system->rc = D2D1::RectF(area.left + thirdW + gap, y3,
                             area.left + thirdW * 2.0f + gap, y3 + thirdH);
    system->title = L"Система";
    {
        auto host = std::make_unique<Label>();
        host->rc = D2D1::RectF(area.left + thirdW + gap + 16, y3 + 42,
                               area.left + thirdW * 2.0f + gap - 16, y3 + 66);
        host->dynamic = []() {
            wchar_t name[MAX_COMPUTERNAME_LENGTH + 1]{};
            DWORD length = MAX_COMPUTERNAME_LENGTH + 1;
            if (!GetComputerNameW(name, &length)) return std::wstring(L"Имя ПК недоступно");
            return std::wstring(name);
        };
        host->opt.size = 14.0f;
        host->opt.weight = DWRITE_FONT_WEIGHT_SEMI_BOLD;
        host->opt.color = d2d::colors::Text();
        system->children.push_back(std::move(host));
        auto cores = std::make_unique<Label>();
        cores->rc = D2D1::RectF(area.left + thirdW + gap + 16, y3 + 72,
                                area.left + thirdW * 2.0f + gap - 16, y3 + 94);
        cores->dynamic = []() {
            return L"Общая загрузка · " + std::to_wstring(util::NumProcessors()) + L" логических потоков";
        };
        cores->opt.size = 11.5f;
        cores->opt.color = d2d::colors::TextSub();
        system->children.push_back(std::move(cores));
        auto procCount = std::make_unique<Label>();
        procCount->rc = D2D1::RectF(area.left + thirdW + gap + 16, y3 + 98,
                                    area.left + thirdW * 2.0f + gap - 16, y3 + 118);
        procCount->dynamic = []() {
            static uint64_t lastSample = 0;
            static size_t count = 0;
            const uint64_t now = GetTickCount64();
            if (!lastSample || now - lastSample >= 5000) {
                count = sysproc::Enumerate().size();
                lastSample = now;
            }
            return L"Процессов: " + std::to_wstring(count);
        };
        procCount->opt.size = 11.0f;
        procCount->opt.color = d2d::colors::TextDim();
        system->children.push_back(std::move(procCount));
    }
    out.push_back(std::move(system));

    // Agent health separates local monitoring from Telegram connectivity.
    auto agent = std::make_unique<Card>();
    float ax = area.left + (thirdW + gap) * 2.0f;
    agent->rc = D2D1::RectF(ax, y3, ax + thirdW, y3 + thirdH);
    agent->title = L"Фоновый агент";
    {
        auto state = std::make_unique<Chip>();
        state->rc = D2D1::RectF(ax + 16, y3 + 42, ax + thirdW - 16, y3 + 66);
        state->text = []() {
            const auto s = sysmon::MonitorInstance().Get();
            return s.agentHealthy ? std::wstring(L"Агент активен") : std::wstring(L"Ожидание опроса");
        };
        state->color = []() {
            return sysmon::MonitorInstance().Get().agentHealthy ? d2d::colors::Success() : d2d::colors::Warning();
        };
        agent->children.push_back(std::move(state));
        auto poll = std::make_unique<Label>();
        poll->rc = D2D1::RectF(ax + 16, y3 + 72, ax + thirdW - 16, y3 + 96);
        poll->dynamic = []() {
            const auto s = sysmon::MonitorInstance().Get();
            if (!s.lastPollOkTick) return std::wstring(L"Успешных опросов пока нет");
            const uint64_t seconds = (GetTickCount64() - s.lastPollOkTick) / 1000;
            return L"Последний опрос: " + std::to_wstring(seconds) + L" с назад";
        };
        poll->opt.size = 11.0f;
        poll->opt.color = d2d::colors::TextSub();
        agent->children.push_back(std::move(poll));
        auto net = std::make_unique<Label>();
        net->rc = D2D1::RectF(ax + 16, y3 + 98, ax + thirdW - 16, y3 + 118);
        net->dynamic = []() {
            const auto s = sysmon::MonitorInstance().Get();
            if (s.net == sysmon::NetState::Online) return std::wstring(L"Сеть: доступна");
            if (s.net == sysmon::NetState::Offline) return std::wstring(L"Сеть: нет соединения");
            return std::wstring(L"Сеть: проверка");
        };
        net->opt.size = 11.0f;
        net->opt.color = d2d::colors::TextDim();
        agent->children.push_back(std::move(net));
    }
    out.push_back(std::move(agent));
}

void MainWindow::BuildTgApi(std::vector<std::unique_ptr<Widget>>& out,
                            const D2D1_RECT_F& area) {
    float W = area.right - area.left;
    float y = area.top;

    auto title = std::make_unique<Label>();
    title->rc = D2D1::RectF(area.left, y, area.right, y + 34);
    title->text = L"Tg API — подключение к Telegram";
    title->opt.size = 20;
    title->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
    out.push_back(std::move(title));
    y += 48;

    auto card = std::make_unique<Card>();
    card->rc = D2D1::RectF(area.left, y, area.right, y + 252);
    card->title = L"Токен бота";
    float cx = area.left + 16;
    float cw = W - 32;
    {
        auto lbl = std::make_unique<Label>();
        lbl->rc = D2D1::RectF(cx, y + 40, cx + cw, y + 62);
        lbl->text = L"Токен от @BotFather (хранится локально, шифруется DPAPI):";
        lbl->opt.size = 12.5f;
        lbl->opt.color = d2d::colors::TextSub();
        card->children.push_back(std::move(lbl));

        auto host = std::make_unique<EditHost>();
        host->edit = tokenEdit_;
        host->rc = D2D1::RectF(cx, y + 66, cx + cw - 110, y + 96);
        card->children.push_back(std::move(host));

        auto eye = std::make_unique<Button>();
        eye->rc = D2D1::RectF(cx + cw - 104, y + 66, cx + cw, y + 96);
        eye->text = tokenVisible_ ? L"Скрыть" : L"Показать";
        eye->style = Button::Subtle;
        eye->onClick = [](MainWindow& w) { w.ToggleTokenVisibility(); };
        tokenVisibilityButton_ = eye.get();
        card->children.push_back(std::move(eye));

        auto bConnect = std::make_unique<Button>();
        bConnect->rc = D2D1::RectF(cx, y + 108, cx + 150, y + 140);
        bConnect->text = L"Подключить";
        bConnect->style = Button::Primary;
        bConnect->onClick = [](MainWindow& w) {
            std::wstring tok = w.GetEditText(w.tokenEdit_);
            if (tok.empty()) {
                app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                                    L"Введите токен бота перед подключением.", MB_ICONWARNING);
                return;
            }
            const bool connected = app::Instance().Connect(tok);
            if (!tok.empty()) SecureZeroMemory(tok.data(), tok.size() * sizeof(wchar_t));
            tok.clear();
            if (connected) {
                SetWindowTextW(w.tokenEdit_, L"");
                app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                                    L"Токен сохранён (шифрование DPAPI). Подключение запущено — "
                                    L"статус обновится через несколько секунд.", MB_ICONINFORMATION);
                w.RequestRebuild();
            } else {
                app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                                    L"Не удалось безопасно сохранить токен. Проверьте доступ к папке данных и журнал.",
                                    MB_ICONERROR);
            }
        };
        card->children.push_back(std::move(bConnect));

        auto bDisc = std::make_unique<Button>();
        bDisc->rc = D2D1::RectF(cx + 160, y + 108, cx + 275, y + 140);
        bDisc->text = L"Отключить";
        bDisc->style = Button::Normal;
        bDisc->onClick = [](MainWindow& w) {
            const bool removed = app::Instance().Disconnect();
            app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                removed ? L"Бот отключён, сохранённый токен удалён."
                        : L"Бот остановлен, но удалить токен из конфигурации не удалось. Не запускайте приложение повторно до проверки журнала и отзыва токена в @BotFather.",
                removed ? MB_ICONINFORMATION : MB_ICONERROR);
            w.RequestRebuild();
        };
        card->children.push_back(std::move(bDisc));

        auto bTest = std::make_unique<Button>();
        bTest->rc = D2D1::RectF(cx + 285, y + 108, cx + 445, y + 140);
        bTest->text = L"Проверить связь";
        bTest->style = Button::Normal;
        bTest->onClick = [](MainWindow&) { app::Instance().TestConnectionAsync(); };
        card->children.push_back(std::move(bTest));

        auto chip = std::make_unique<Chip>();
        chip->rc = D2D1::RectF(cx, y + 152, cx + cw, y + 180);
        chip->text = [this]() -> std::wstring {
            if (!testMsg_.empty()) return (testOk_ ? L"✓ " : L"✗ ") + testMsg_;
            auto& b = app::Instance().BotRef();
            auto st = b.GetState();
            std::wstring s = bot::StateName(st);
            if (st == bot::State::Connected && !b.GetBotUsername().empty())
                s += L"  ·  бот: @" + b.GetBotUsername();
            return s;
        };
        chip->color = [this]() {
            if (!testMsg_.empty()) return testOk_ ? d2d::colors::Success() : d2d::colors::Danger();
            auto st = app::Instance().BotRef().GetState();
            if (st == bot::State::Connected) return d2d::colors::Success();
            if (st == bot::State::AuthError) return d2d::colors::Danger();
            return d2d::colors::TextDim();
        };
        card->children.push_back(std::move(chip));

        auto advLbl = std::make_unique<Label>();
        advLbl->rc = D2D1::RectF(cx, y + 192, cx + cw, y + 212);
        advLbl->text = L"API-сервер (только для локального тестового сервера; обычно не меняйте):";
        advLbl->opt.size = 11.5f;
        advLbl->opt.color = d2d::colors::TextDim();
        card->children.push_back(std::move(advLbl));

        auto host2 = std::make_unique<EditHost>();
        host2->edit = apiBaseEdit_;
        host2->rc = D2D1::RectF(cx, y + 214, cx + 300, y + 240);
        card->children.push_back(std::move(host2));

        auto bSaveApi = std::make_unique<Button>();
        bSaveApi->rc = D2D1::RectF(cx + 310, y + 214, cx + 430, y + 240);
        bSaveApi->text = L"Сохранить";
        bSaveApi->style = Button::Subtle;
        bSaveApi->onClick = [](MainWindow& w) {
            std::wstring base = w.GetEditText(w.apiBaseEdit_);
            if (base.empty()) base = L"https://api.telegram.org";
            auto cfg = config::StoreInstance().Snapshot();
            cfg.apiBase = base;
            if (!config::StoreInstance().Update(cfg)) {
                app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                                    L"Не удалось сохранить адрес API. Предыдущая настройка оставлена без изменений.",
                                    MB_ICONERROR);
                return;
            }
            app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                                L"Адрес API сохранён. Если бот был подключён — нажмите «Подключить» заново.",
                                MB_ICONINFORMATION);
        };
        card->children.push_back(std::move(bSaveApi));
    }
    out.push_back(std::move(card));
    y += 266;

    // Instructions
    auto inst = std::make_unique<Card>();
    inst->rc = D2D1::RectF(area.left, y, area.right, y + 246);
    inst->title = L"Как получить токен (@BotFather)";
    {
        const wchar_t* lines[] = {
            L"1. Откройте Telegram и найдите официального бота @BotFather.",
            L"2. Отправьте команду /newbot.",
            L"3. Введите отображаемое имя бота (например, «Мой ПК»).",
            L"4. Введите имя пользователя бота — оно должно заканчиваться на «bot».",
            L"5. BotFather пришлёт токен вида 123456789:AAEhkT...gkM — скопируйте его целиком.",
            L"6. Вставьте токен в поле выше и нажмите «Подключить».",
            L"",
            L"Порты открывать и пробрасывать не нужно: приложение само подключается к Telegram",
            L"исходящим HTTPS-соединением (длинный опрос getUpdates).",
        };
        float ly = y + 42;
        for (auto* t : lines) {
            auto l = std::make_unique<Label>();
            l->rc = D2D1::RectF(cx, ly, cx + cw, ly + 20);
            l->text = t;
            l->opt.size = 12.5f;
            l->opt.color = d2d::colors::TextSub();
            inst->children.push_back(std::move(l));
            ly += 21;
        }
    }
    out.push_back(std::move(inst));
}

void MainWindow::BuildSecurity(std::vector<std::unique_ptr<Widget>>& out,
                               const D2D1_RECT_F& area) {
    float y = area.top;

    auto title = std::make_unique<Label>();
    title->rc = D2D1::RectF(area.left, y, area.right, y + 34);
    title->text = L"Безопасность";
    title->opt.size = 20;
    title->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
    out.push_back(std::move(title));
    y += 48;

    // Paired account card
    auto card = std::make_unique<Card>();
    card->rc = D2D1::RectF(area.left, y, area.right, y + 196);
    card->title = L"Привязанный аккаунт";
    {
        auto chip = std::make_unique<Chip>();
        chip->rc = D2D1::RectF(area.left + 16, y + 42, area.right - 16, y + 70);
        chip->text = []() {
            auto c = config::StoreInstance().Snapshot();
            if (c.authorizedUserId != 0)
                return L"Привязан: " + c.authorizedUserName +
                       L"  ·  ID: " + std::to_wstring(c.authorizedUserId);
            return std::wstring(L"Не привязан — доступ не выдан ни одному аккаунту");
        };
        chip->color = []() {
            auto c = config::StoreInstance().Snapshot();
            return c.authorizedUserId != 0 ? d2d::colors::Success() : d2d::colors::Warning();
        };
        card->children.push_back(std::move(chip));

        auto codeLbl = std::make_unique<Label>();
        codeLbl->rc = D2D1::RectF(area.left + 16, y + 82, area.left + 150, y + 110);
        codeLbl->text = L"Код сопряжения:";
        codeLbl->opt.size = 13;
        codeLbl->opt.color = d2d::colors::TextSub();
        card->children.push_back(std::move(codeLbl));

        auto codeVal = std::make_unique<Label>();
        codeVal->rc = D2D1::RectF(area.left + 150, y + 76, area.left + 300, y + 114);
        codeVal->dynamic = []() {
            auto pc = app::Instance().BotRef().GetPairCode();
            return pc.empty() ? std::wstring(L"(не создан)") : pc;
        };
        codeVal->opt.size = 18;
        codeVal->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
        codeVal->opt.color = d2d::colors::Accent();
        card->children.push_back(std::move(codeVal));

        auto bGen = std::make_unique<Button>();
        bGen->rc = D2D1::RectF(area.left + 310, y + 78, area.left + 490, y + 110);
        bGen->text = L"Создать код";
        bGen->style = Button::Normal;
        bGen->onClick = [](MainWindow& w) {
            app::Instance().BotRef().GeneratePairCode();
            w.RequestRebuild();
        };
        card->children.push_back(std::move(bGen));

        auto pend = std::make_unique<Label>();
        pend->rc = D2D1::RectF(area.left + 16, y + 118, area.right - 16, y + 146);
        pend->dynamic = []() -> std::wstring {
            auto& b = app::Instance().BotRef();
            if (!b.HasPendingPairRequest()) return L"";
            auto req = b.GetPendingPairRequest();
            std::wstring who = req.firstName;
            if (!req.username.empty()) who += L" (@" + req.username + L")";
            return L"⏳ Запрос доступа от: " + who + L" (ID " +
                   std::to_wstring(req.userId) + L") — подтвердите в диалоге на экране";
        };
        pend->opt.size = 12.5f;
        pend->opt.color = d2d::colors::Warning();
        card->children.push_back(std::move(pend));

        auto bRevoke = std::make_unique<Button>();
        bRevoke->rc = D2D1::RectF(area.left + 16, y + 150, area.left + 240, y + 182);
        bRevoke->text = L"Сбросить привязку";
        bRevoke->style = Button::Danger;
        bRevoke->onClick = [](MainWindow& w) {
            int r = MessageBoxW(w.Hwnd(),
                L"Отвязать текущий Telegram-аккаунт? После этого новые пользователи "
                L"смогут получить доступ только через подтверждение на этом ПК или код сопряжения.",
                L"Сброс привязки", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
            if (r == IDYES) {
                if (!app::Instance().BotRef().RevokeAuthorization()) {
                    app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                        L"Не удалось сохранить сброс привязки. Привязка осталась без изменений.", MB_ICONERROR);
                }
                w.RequestRebuild();
            }
        };
        card->children.push_back(std::move(bRevoke));
    }
    out.push_back(std::move(card));
    y += 210;

    // Emergency card
    auto ecard = std::make_unique<Card>();
    ecard->rc = D2D1::RectF(area.left, y, area.right, y + 120);
    ecard->title = L"Аварийное отключение";
    {
        auto note = std::make_unique<Label>();
        note->rc = D2D1::RectF(area.left + 16, y + 40, area.right - 16, y + 66);
        note->text = L"Мгновенно останавливает бота и удаляет сохранённый токен с этого компьютера.";
        note->opt.size = 12.5f;
        note->opt.color = d2d::colors::TextSub();
        ecard->children.push_back(std::move(note));

        auto bEmg = std::make_unique<Button>();
        bEmg->rc = D2D1::RectF(area.left + 16, y + 72, area.left + 300, y + 104);
        bEmg->text = L"⛔ Аварийно отключить";
        bEmg->style = Button::Danger;
        bEmg->onClick = [](MainWindow& w) {
            int r = MessageBoxW(w.Hwnd(),
                L"Остановить бота и удалить сохранённый токен?",
                L"Аварийное отключение", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
            if (r == IDYES) {
                const bool removed = app::Instance().Disconnect();
                if (!removed) {
                    app::MessageBoxInfo(w.Hwnd(), L"Nexus PC Control",
                        L"Бот остановлен, но токен не удалось удалить из конфигурации. Проверьте журнал и отзовите токен в @BotFather.", MB_ICONERROR);
                }
                w.RequestRebuild();
            }
        };
        ecard->children.push_back(std::move(bEmg));
    }
    out.push_back(std::move(ecard));
}

void MainWindow::BuildSettings(std::vector<std::unique_ptr<Widget>>& out,
                               const D2D1_RECT_F& area) {
    const size_t contentStart = out.size();
    float y = area.top;
    auto title = std::make_unique<Label>();
    title->rc = D2D1::RectF(area.left, y, area.right, y + 34);
    title->text = L"Настройки";
    title->opt.size = 20;
    title->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
    out.push_back(std::move(title));
    y += 48;

    auto themeCard = std::make_unique<Card>();
    themeCard->rc = D2D1::RectF(area.left, y, area.right, y + 148);
    themeCard->title = L"Внешний вид";
    {
        auto description = std::make_unique<Label>();
        description->rc = D2D1::RectF(area.left + 16, y + 40, area.right - 16, y + 64);
        description->text = L"Выберите оформление: синий акцент, чёрный или белый. Тема сохраняется для следующего запуска.";
        description->opt.size = 12.5f;
        description->opt.color = d2d::colors::TextSub();
        themeCard->children.push_back(std::move(description));

        const auto current = config::StoreInstance().Snapshot().uiTheme;
        struct ThemeChoice { int id; const wchar_t* text; };
        const ThemeChoice choices[] = {
            { 0, L"Сине-графитовая" },
            { 1, L"Чёрная" },
            { 2, L"Белая / светлая" }
        };
        const float gap = 12.0f;
        const float left = area.left + 16.0f;
        const float total = (area.right - area.left) - 32.0f;
        const float buttonWidth = (total - gap * 2.0f) / 3.0f;
        for (const auto& choice : choices) {
            auto button = std::make_unique<Button>();
            const float x = left + choice.id * (buttonWidth + gap);
            button->rc = D2D1::RectF(x, y + 82, x + buttonWidth, y + 120);
            button->text = choice.text;
            button->style = (current == choice.id) ? Button::Primary : Button::Normal;
            button->onClick = [theme = choice.id](MainWindow& w) { w.ChangeTheme(theme); };
            themeCard->children.push_back(std::move(button));
        }
    }
    out.push_back(std::move(themeCard));
    y += 162;

    // Behaviour card
    auto bcard = std::make_unique<Card>();
    bcard->rc = D2D1::RectF(area.left, y, area.right, y + 310);
    bcard->title = L"Поведение приложения";
    {
        auto addToggle = [&](float top, const wchar_t* label,
                             std::function<bool()> getter, std::function<void(bool)> setter) {
            auto t = std::make_unique<Toggle>();
            t->rc = D2D1::RectF(area.left + 16, y + top, area.right - 16, y + top + 32);
            t->text = label;
            t->get = std::move(getter);
            t->set = std::move(setter);
            bcard->children.push_back(std::move(t));
        };
        addToggle(40, L"Запускать вместе с Windows",
            [] { return app::IsAutostartEnabled(); },
            [](bool on) {
                auto& store = config::StoreInstance();
                auto cfg = store.Snapshot();
                cfg.autostart = on;
                if (!store.Update(cfg) || !app::SetAutostart(on)) {
                    cfg.autostart = !on;
                    store.Update(cfg);
                    app::SetAutostart(!on);
                    app::MessageBoxInfo(nullptr, L"Nexus PC Control",
                        L"Не удалось изменить автозапуск. Проверьте права пользователя и папку данных.", MB_ICONERROR);
                }
            });
        addToggle(82, L"Запускать сразу в фоне, без окна",
            [] { return config::StoreInstance().Snapshot().startHidden; },
            [](bool on) {
                auto& store = config::StoreInstance();
                const auto previous = store.Snapshot();
                auto updated = previous;
                updated.startHidden = on;
                if (on) updated.showTrayIcon = true;
                bool ok = store.Update(updated);
                if (ok && updated.autostart) ok = app::SetAutostart(true);
                if (!ok) {
                    const bool configRestored = store.Update(previous);
                    const bool registryRestored = !previous.autostart || app::SetAutostart(true);
                    app::MessageBoxInfo(nullptr, L"Nexus PC Control",
                        (!configRestored || !registryRestored)
                            ? L"Не удалось сохранить режим фонового запуска и полностью восстановить прежние настройки. Проверьте конфигурацию и автозапуск."
                            : L"Не удалось сохранить режим фонового запуска. Предыдущее значение восстановлено.", MB_ICONERROR);
                }
            });
        addToggle(124, L"При закрытии окна оставаться в фоне",
            [] { return config::StoreInstance().Snapshot().closeToTray; },
            [](bool on) {
                auto& store = config::StoreInstance();
                auto cfg = store.Snapshot();
                cfg.closeToTray = on;
                if (on) cfg.showTrayIcon = true;
                if (!store.Update(cfg))
                    app::MessageBoxInfo(nullptr, L"Nexus PC Control",
                        L"Не удалось сохранить поведение при закрытии окна.", MB_ICONERROR);
            });
        addToggle(166, L"Показывать значок в системном трее",
            [] { return config::StoreInstance().Snapshot().showTrayIcon; },
            [this](bool on) {
                auto& store = config::StoreInstance();
                const auto previous = store.Snapshot();
                auto updated = previous;
                updated.showTrayIcon = on;
                if (!on) {
                    // Never hide both the window and its only recovery entry point.
                    updated.startHidden = false;
                    updated.closeToTray = false;
                }
                bool ok = store.Update(updated);
                if (ok && updated.autostart) ok = app::SetAutostart(true);
                if (!ok) {
                    const bool configRestored = store.Update(previous);
                    const bool registryRestored = !previous.autostart || app::SetAutostart(true);
                    app::MessageBoxInfo(hwnd_, L"Nexus PC Control",
                        (!configRestored || !registryRestored)
                            ? L"Не удалось изменить видимость значка и полностью восстановить прежние настройки. Проверьте конфигурацию и автозапуск."
                            : L"Не удалось изменить видимость значка. Предыдущие настройки восстановлены.", MB_ICONERROR);
                    return;
                }
                if (on) AddTrayIcon(); else RemoveTrayIcon();
                if (on && !trayAdded_)
                    app::MessageBoxInfo(hwnd_, L"Nexus PC Control",
                        L"Настройка сохранена, но Windows не зарегистрировала значок трея. Окно останется доступным; перезапустите Проводник или приложение.", MB_ICONWARNING);
            });
        addToggle(208, L"Уведомлять о высокой загрузке CPU / RAM",
            [] { return config::StoreInstance().Snapshot().resourceAlertsEnabled; },
            [](bool on) {
                auto& store = config::StoreInstance();
                auto cfg = store.Snapshot();
                cfg.resourceAlertsEnabled = on;
                if (!store.Update(cfg))
                    app::MessageBoxInfo(nullptr, L"Nexus PC Control",
                        L"Не удалось сохранить настройку ресурсных уведомлений.", MB_ICONERROR);
            });
        addToggle(250, L"Уведомлять, когда ПК становится Online, и при штатном завершении Windows",
            [] { return config::StoreInstance().Snapshot().lifecycleNotificationsEnabled; },
            [](bool on) {
                auto& store = config::StoreInstance();
                auto cfg = store.Snapshot();
                cfg.lifecycleNotificationsEnabled = on;
                if (!store.Update(cfg))
                    app::MessageBoxInfo(nullptr, L"Nexus PC Control",
                        L"Не удалось сохранить настройку уведомлений о запуске и выключении.", MB_ICONERROR);
            });
    }
    out.push_back(std::move(bcard));
    y += 322.0f;

    auto perfCard = std::make_unique<Card>();
    perfCard->rc = D2D1::RectF(area.left, y, area.right, y + 202.0f);
    perfCard->title = L"Производительность и потребление памяти";
    {
        const auto current = config::StoreInstance().Snapshot();
        const float left = area.left + 16.0f;
        const float right = area.right - 16.0f;
        const float buttonStart = left + 270.0f;
        const float buttonGap = 8.0f;
        const float buttonWidth = std::max(72.0f, (right - buttonStart - buttonGap * 2.0f) / 3.0f);

        auto addIntervalRow = [&](float rowY, const wchar_t* labelText, int selected,
                                  const std::array<std::pair<int, const wchar_t*>, 3>& options,
                                  bool monitorInterval) {
            auto label = std::make_unique<Label>();
            label->rc = D2D1::RectF(left, rowY + 4.0f, buttonStart - 12.0f, rowY + 30.0f);
            label->text = labelText;
            label->opt.size = 12.0f;
            label->opt.color = d2d::colors::TextSub();
            perfCard->children.push_back(std::move(label));
            for (size_t i = 0; i < options.size(); ++i) {
                auto button = std::make_unique<Button>();
                const float bx = buttonStart + static_cast<float>(i) * (buttonWidth + buttonGap);
                button->rc = D2D1::RectF(bx, rowY, bx + buttonWidth, rowY + 32.0f);
                button->text = options[i].second;
                button->style = (selected == options[i].first) ? Button::Primary : Button::Normal;
                button->onClick = [value = options[i].first, monitorInterval](MainWindow& w) {
                    auto& store = config::StoreInstance();
                    auto cfg = store.Snapshot();
                    if (monitorInterval) cfg.monitorIntervalMs = value;
                    else cfg.internetCheckIntervalMs = value;
                    if (!store.Update(cfg)) {
                        app::MessageBoxInfo(w.Hwnd(), L"Производительность",
                            L"Не удалось сохранить настройки. Предыдущее значение осталось активным.", MB_ICONERROR);
                        return;
                    }
                    sysmon::MonitorInstance().SetIntervals(cfg.monitorIntervalMs, cfg.internetCheckIntervalMs);
                    w.RequestRebuild();
                };
                perfCard->children.push_back(std::move(button));
            }
        };

        addIntervalRow(y + 42.0f, L"Частота CPU / RAM", current.monitorIntervalMs,
            {{{1000, L"1 сек."}, {2000, L"2 сек."}, {5000, L"5 сек."}}}, true);
        addIntervalRow(y + 82.0f, L"Проверка сети", current.internetCheckIntervalMs,
            {{{15000, L"15 сек."}, {30000, L"30 сек."}, {60000, L"60 сек."}}}, false);

        auto memory = std::make_unique<Label>();
        memory->rc = D2D1::RectF(left, y + 126.0f, right, y + 151.0f);
        memory->opt.size = 11.5f;
        memory->opt.color = d2d::colors::Text();
        memory->dynamic = [] { return CurrentProcessMemorySummaryText(); };
        perfCard->children.push_back(std::move(memory));

        auto note = std::make_unique<Label>();
        note->rc = D2D1::RectF(left, y + 153.0f, right, y + 194.0f);
        note->text = L"Редкий опрос уменьшает пробуждения CPU. Working Set измеряется каждые 5 секунд; история RAM хранится в памяти до закрытия. Колесо мыши прокручивает эту страницу.";
        note->opt.size = 10.5f;
        note->opt.color = d2d::colors::TextDim();
        perfCard->children.push_back(std::move(note));
    }
    out.push_back(std::move(perfCard));

    // Keep the entire settings page reachable on smaller laptop screens and
    // at high DPI. The viewport clips rendering and translates hit-testing.
    const float contentBottom = y + 202.0f;
    auto viewport = std::make_unique<ScrollViewport>();
    viewport->rc = area;
    viewport->contentHeight = std::max(area.bottom - area.top, contentBottom - area.top);
    for (size_t i = contentStart; i < out.size(); ++i)
        viewport->children.push_back(std::move(out[i]));
    out.erase(out.begin() + static_cast<std::ptrdiff_t>(contentStart), out.end());
    out.push_back(std::move(viewport));
}

void MainWindow::BuildWol(std::vector<std::unique_ptr<Widget>>& out,
                          const D2D1_RECT_F& area) {
    float W = area.right - area.left;
    float y = area.top;

    auto title = std::make_unique<Label>();
    title->rc = D2D1::RectF(area.left, y, area.right, y + 34);
    title->text = L"Wake-on-LAN";
    title->opt.size = 20;
    title->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
    out.push_back(std::move(title));
    auto subtitle = std::make_unique<Label>();
    subtitle->rc = D2D1::RectF(area.left, y + 32, area.right, y + 52);
    subtitle->text = L"Пробуждение компьютера по Magic Packet в локальной сети.";
    subtitle->opt.size = 12.5f;
    subtitle->opt.color = d2d::colors::TextDim();
    out.push_back(std::move(subtitle));
    y += 62;

    auto card = std::make_unique<Card>();
    card->rc = D2D1::RectF(area.left, y, area.right, y + 158);
    card->title = L"Как работает Wake-on-LAN";
    {
        const wchar_t* lines[] = {
            L"• Выключенный ПК не получает команды Telegram. WoL отправляет отдельный сетевой пакет.",
            L"• Пакет отправляется по локальной сети на MAC-адрес сетевого адаптера.",
            L"• В BIOS/UEFI включите Wake-on-LAN или Power on by PCI-E.",
            L"• В свойствах Ethernet-адаптера включите Wake on Magic Packet.",
            L"• Надёжнее всего работает Ethernet. Поддержка Wi-Fi зависит от адаптера.",
            L"• Из интернета WoL обычно недоступен без отдельной настройки маршрутизатора.",
        };
        float ly = y + 40;
        for (auto* t : lines) {
            auto l = std::make_unique<Label>();
            l->rc = D2D1::RectF(area.left + 16, ly, area.right - 16, ly + 17);
            l->text = t;
            l->opt.size = 12.0f;
            l->opt.color = d2d::colors::TextSub();
            card->children.push_back(std::move(l));
            ly += 18;
        }
    }
    out.push_back(std::move(card));
    y += 172;

    auto cfgCard = std::make_unique<Card>();
    cfgCard->rc = D2D1::RectF(area.left, y, area.right, y + 230);
    cfgCard->title = L"Параметры и отправка Magic Packet";
    float cx = area.left + 16;
    float cw = W - 32;
    {
        auto lbl1 = std::make_unique<Label>();
        lbl1->rc = D2D1::RectF(cx, y + 40, cx + 260, y + 62);
        lbl1->text = L"MAC-адрес для пробуждения:";
        lbl1->opt.size = 12.5f;
        lbl1->opt.color = d2d::colors::TextSub();
        cfgCard->children.push_back(std::move(lbl1));

        auto h1 = std::make_unique<EditHost>();
        h1->edit = macEdit_;
        h1->rc = D2D1::RectF(cx, y + 64, cx + 260, y + 94);
        cfgCard->children.push_back(std::move(h1));

        auto lbl2 = std::make_unique<Label>();
        lbl2->rc = D2D1::RectF(cx + 280, y + 40, cx + 540, y + 62);
        lbl2->text = L"Broadcast IP:";
        lbl2->opt.size = 12.5f;
        lbl2->opt.color = d2d::colors::TextSub();
        cfgCard->children.push_back(std::move(lbl2));

        auto h2 = std::make_unique<EditHost>();
        h2->edit = bcastEdit_;
        h2->rc = D2D1::RectF(cx + 280, y + 64, cx + 540, y + 94);
        cfgCard->children.push_back(std::move(h2));

        auto lbl3 = std::make_unique<Label>();
        lbl3->rc = D2D1::RectF(cx + 560, y + 40, cx + cw, y + 62);
        lbl3->text = L"Порт:";
        lbl3->opt.size = 12.5f;
        lbl3->opt.color = d2d::colors::TextSub();
        cfgCard->children.push_back(std::move(lbl3));

        auto h3 = std::make_unique<EditHost>();
        h3->edit = portEdit_;
        h3->rc = D2D1::RectF(cx + 560, y + 64, cx + 620, y + 94);
        cfgCard->children.push_back(std::move(h3));

        auto bSend = std::make_unique<Button>();
        bSend->rc = D2D1::RectF(cx, y + 106, cx + 360, y + 138);
        bSend->text = L"Сохранить и отправить Magic Packet";
        bSend->style = Button::Primary;
        bSend->onClick = [](MainWindow& w) {
            std::wstring mac = w.GetEditText(w.macEdit_);
            std::wstring bc = w.GetEditText(w.bcastEdit_);
            std::wstring port = w.GetEditText(w.portEdit_);
            auto cfg = config::StoreInstance().Snapshot();
            cfg.wol.mac = mac;
            cfg.wol.broadcast = bc.empty() ? L"255.255.255.255" : bc;
            int p = _wtoi(port.c_str());
            cfg.wol.port = (uint16_t)(p > 0 && p < 65536 ? p : 9);
            if (!config::StoreInstance().Update(cfg)) {
                app::MessageBoxInfo(w.Hwnd(), L"Wake-on-LAN",
                    L"Не удалось сохранить настройки Wake-on-LAN. Пакет не отправлен.", MB_ICONERROR);
                return;
            }

            auto r = wol::SendMagicPacket(util::WideToUtf8(mac),
                                          util::WideToUtf8(cfg.wol.broadcast),
                                          cfg.wol.port);
            if (r.ok)
                app::MessageBoxInfo(w.Hwnd(), L"Wake-on-LAN",
                    L"Пакет отправлен. Если ПК не включился: проверьте настройки BIOS/UEFI "
                    L"и драйвера сетевой карты (Wake on Magic Packet), а также что цель "
                    L"находится в той же локальной сети.", MB_ICONINFORMATION);
            else
                app::MessageBoxInfo(w.Hwnd(), L"Wake-on-LAN", r.error, MB_ICONERROR);
        };
        cfgCard->children.push_back(std::move(bSend));

        auto note1 = std::make_unique<Label>();
        note1->rc = D2D1::RectF(cx, y + 150, cx + cw, y + 174);
        note1->text = L"MAC-адрес: Win+R → cmd → ipconfig /all → выберите Ethernet → «Физический адрес».";
        note1->opt.size = 11.5f;
        note1->opt.color = d2d::colors::TextDim();
        cfgCard->children.push_back(std::move(note1));

        auto note2 = std::make_unique<Label>();
        note2->rc = D2D1::RectF(cx, y + 176, cx + cw, y + 200);
        note2->text = L"Кнопка отправляет настоящий Magic Packet указанному MAC-адресу, а не только проверяет настройки.";
        note2->opt.size = 11.5f;
        note2->opt.color = d2d::colors::TextDim();
        cfgCard->children.push_back(std::move(note2));
    }
    out.push_back(std::move(cfgCard));
}

void MainWindow::BuildAbout(std::vector<std::unique_ptr<Widget>>& out,
                            const D2D1_RECT_F& area) {
    float y = area.top;
    auto title = std::make_unique<Label>();
    title->rc = D2D1::RectF(area.left, y, area.right, y + 34);
    title->text = L"О программе";
    title->opt.size = 20;
    title->opt.weight = DWRITE_FONT_WEIGHT_BOLD;
    out.push_back(std::move(title));
    y += 48;

    auto card = std::make_unique<Card>();
    card->rc = D2D1::RectF(area.left, y, area.right, y + 438);
    card->title = L"Nexus PC Control ZCode 1.7.0";
    {
        const wchar_t* lines[] = {
            L"Управление собственным ПК через личного Telegram-бота.",
            L"",
            L"Приватность и безопасность:",
            L"• Токен бота хранится только на этом ПК, зашифрован DPAPI текущего пользователя.",
            L"• Токен отправляется только на api.telegram.org (HTTPS) и не пишется в журнал.",
            L"• Команды выполняет только привязанный аккаунт; группы и чужие чаты игнорируются.",
            L"• Произвольный запуск команд/скриптов (shell, PowerShell, CMD) отсутствует полностью.",
            L"• Скриншот — только по явному запросу /screenshot, только видимый рабочий стол.",
            L"• Камера и микрофон не используются. Скрытой записи нет. Ключи шифрования — Windows.",
            L"",
            L"Честные ограничения:",
            L"• Выключенный ПК не отвечает — для включения используйте Wake-on-LAN (если поддерживается).",
            L"• При заблокированном сеансе скриншот недоступен; остальные команды работают.",
            L"• Online приходит после первого успешного подключения; для старта с Windows включите автозапуск.",
        };
        float ly = y + 40;
        for (auto* t : lines) {
            auto l = std::make_unique<Label>();
            l->rc = D2D1::RectF(area.left + 16, ly, area.right - 16, ly + 19);
            l->text = t;
            l->opt.size = 12.5f;
            l->opt.color = d2d::colors::TextSub();
            card->children.push_back(std::move(l));
            ly += 19;
        }
        auto openLogs = std::make_unique<Button>();
        openLogs->rc = D2D1::RectF(area.left + 16, y + 310, area.left + 236, y + 342);
        openLogs->text = L"Открыть папку журналов";
        openLogs->onClick = [](MainWindow&) {
            const std::wstring logDir = util::GetLogDir();
            if (logDir.empty() || reinterpret_cast<INT_PTR>(ShellExecuteW(
                    nullptr, L"open", logDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32) {
                app::MessageBoxInfo(nullptr, L"Журналы NexusPC",
                    L"Не удалось открыть папку журналов. Проверьте доступ к каталогу данных приложения.", MB_ICONERROR);
            }
        };
        card->children.push_back(std::move(openLogs));

        auto copyDeviceId = std::make_unique<Button>();
        copyDeviceId->rc = D2D1::RectF(area.left + 248, y + 310, area.left + 464, y + 342);
        copyDeviceId->text = L"Скопировать ID установки";
        copyDeviceId->onClick = [](MainWindow& w) {
            const auto cfg = config::StoreInstance().Snapshot();
            if (cfg.deviceId.empty()) {
                app::MessageBoxInfo(nullptr, L"ID установки",
                    L"ID установки пока недоступен. Перезапустите приложение и повторите попытку.", MB_ICONWARNING);
                return;
            }
            if (!CopyTextToClipboard(w.Hwnd(), util::Utf8ToWide(cfg.deviceId))) {
                app::MessageBoxInfo(w.Hwnd(), L"ID установки",
                    L"Не удалось скопировать ID в буфер обмена.", MB_ICONERROR);
                return;
            }
            app::MessageBoxInfo(w.Hwnd(), L"ID установки",
                L"ID установки скопирован. Это идентификатор устройства, а не секрет и не ключ доступа.", MB_ICONINFORMATION);
        };
        card->children.push_back(std::move(copyDeviceId));

        auto testTelegram = std::make_unique<Button>();
        testTelegram->rc = D2D1::RectF(area.left + 16, y + 354, area.left + 236, y + 386);
        testTelegram->text = L"Проверить Telegram";
        testTelegram->onClick = [](MainWindow&) { app::Instance().TestConnectionAsync(); };
        card->children.push_back(std::move(testTelegram));

        auto uninstall = std::make_unique<Button>();
        uninstall->rc = D2D1::RectF(area.left + 248, y + 354, area.left + 464, y + 386);
        uninstall->text = L"Удалить приложение полностью";
        uninstall->style = Button::Danger;
        uninstall->onClick = [](MainWindow& w) { w.RequestUninstall(); };
        card->children.push_back(std::move(uninstall));

        auto copyDiagnostics = std::make_unique<Button>();
        copyDiagnostics->rc = D2D1::RectF(area.left + 16, y + 394, area.right - 16, y + 426);
        copyDiagnostics->text = L"Скопировать безопасный отчёт диагностики";
        copyDiagnostics->style = Button::Subtle;
        copyDiagnostics->onClick = [](MainWindow& w) {
            if (!CopyTextToClipboard(w.Hwnd(), BuildSupportReport())) {
                app::MessageBoxInfo(w.Hwnd(), L"Диагностика",
                    L"Не удалось скопировать отчёт в буфер обмена.", MB_ICONERROR);
                return;
            }
            app::MessageBoxInfo(w.Hwnd(), L"Диагностика",
                L"Отчёт скопирован. В нём нет Bot Token, Telegram ID, ID установки, имени ПК, путей или журналов.",
                MB_ICONINFORMATION);
        };
        card->children.push_back(std::move(copyDiagnostics));
    }
    out.push_back(std::move(card));
}

// ---------------------------------------------------------------------------
// Painting & input
// ---------------------------------------------------------------------------

void MainWindow::OnPaint() {
    if (!renderer_.BeginDraw()) {
        ValidateRect(hwnd_, nullptr);
        return;
    }
    renderer_.Clear(d2d::colors::WindowBg());
    for (auto& w : widgets_)
        if (w->visible) w->Draw(renderer_);
    if (pageFadeAlpha_ > 0.001f) {
        RECT client{};
        GetClientRect(hwnd_, &client);
        const float scale = S();
        D2D1_COLOR_F veil = d2d::colors::WindowBg();
        veil.a = pageFadeAlpha_;
        renderer_.FillRect(D2D1::RectF(0, 0, client.right / scale, client.bottom / scale), veil);
    }
    renderer_.EndDraw();
}

LRESULT CALLBACK MainWindow::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = (CREATESTRUCTW*)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    auto* self = (MainWindow*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (self) {
        try {
            const LRESULT result = self->Proc(hwnd, msg, wp, lp);
            if (msg == WM_NCDESTROY) SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return result;
        } catch (const std::exception& e) {
            logger::Error(MOD, std::string("exception in WndProc: ") + e.what());
            return DefWindowProcW(hwnd, msg, wp, lp);
        } catch (...) {
            logger::Error(MOD, "unknown exception in WndProc");
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT MainWindow::Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == kMsgSwitchPage) {
        ApplyPage(static_cast<Page>(wp));
        return 0;
    }
    if (msg == kMsgRebuildPage) {
        RebuildPage();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (msg == kMsgUninstallExit) {
        DestroyWindow(hwnd);
        return 0;
    }
    if (gTaskbarCreatedMessage && msg == gTaskbarCreatedMessage) {
        logger::Info(MOD, "Explorer TaskbarCreated broadcast received; restoring tray icon");
        trayAdded_ = false;
        AddTrayIcon();
        return 0;
    }
    switch (msg) {
        case WM_PAINT: {
            OnPaint();
            ValidateRect(hwnd, nullptr);
            return 0;
        }
        case WM_SIZE: {
            if (wp == SIZE_MINIMIZED) return 0;
            RECT rc;
            GetClientRect(hwnd, &rc);
            renderer_.Resize(rc.right - rc.left, rc.bottom - rc.top);
            RebuildPage();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_DPICHANGED: {
            const UINT dpi = HIWORD(wp) ? HIWORD(wp) : LOWORD(wp);
            renderer_.UpdateDpi(dpi);
            const RECT* suggested = reinterpret_cast<const RECT*>(lp);
            if (suggested) {
                SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                    suggested->right - suggested->left, suggested->bottom - suggested->top,
                    SWP_NOZORDER | SWP_NOACTIVATE);
            }
            if (editFont_) {
                HFONT oldFont = editFont_;
                editFont_ = CreateFontW((int)(14 * S()), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
                for (HWND e : { tokenEdit_, apiBaseEdit_, macEdit_, bcastEdit_, portEdit_ })
                    if (e && editFont_) SendMessageW(e, WM_SETFONT, (WPARAM)editFont_, TRUE);
                if (oldFont) DeleteObject(oldFont);
            }
            RECT rc{};
            GetClientRect(hwnd, &rc);
            renderer_.Resize(rc.right - rc.left, rc.bottom - rc.top);
            RebuildPage();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            if (mmi) {
                UINT dpi = GetDpiForWindow(hwnd);
                if (!dpi) dpi = 96;
                mmi->ptMinTrackSize.x = MulDiv(1040, (int)dpi, 96);
                mmi->ptMinTrackSize.y = MulDiv(680, (int)dpi, 96);
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            if (page_ == Page::Settings) {
                const float delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wp)) / 120.0f;
                for (auto& widget : widgets_) {
                    if (auto* viewport = dynamic_cast<ScrollViewport*>(widget.get())) {
                        viewport->ScrollBy(-delta * 56.0f);
                        hover_ = nullptr;
                        pressed_ = nullptr;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    }
                }
            }
            break;
        }
        case WM_MOUSEMOVE: {
            float s = S();
            float x = (float)GET_X_LPARAM(lp) / s;
            float y = (float)GET_Y_LPARAM(lp) / s;
            Widget* h = nullptr;
            for (auto& w : widgets_) {
                if (w->visible) { h = w->HitTest(x, y); if (h) break; }
            }
            if (h != hover_) {
                if (hover_) {
                    if (auto* b = dynamic_cast<Button*>(hover_)) b->hover = false;
                    if (auto* t = dynamic_cast<Toggle*>(hover_)) t->hover = false;
                }
                hover_ = h;
                if (hover_) {
                    if (auto* b = dynamic_cast<Button*>(hover_)) b->hover = true;
                    if (auto* t = dynamic_cast<Toggle*>(hover_)) t->hover = true;
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            return 0;
        }
        case WM_MOUSELEAVE: {
            if (hover_) {
                if (auto* b = dynamic_cast<Button*>(hover_)) b->hover = false;
                if (auto* t = dynamic_cast<Toggle*>(hover_)) t->hover = false;
                hover_ = nullptr;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            float s = S();
            float x = (float)GET_X_LPARAM(lp) / s;
            float y = (float)GET_Y_LPARAM(lp) / s;
            pressed_ = nullptr;
            for (auto& w : widgets_) {
                if (!w->visible) continue;
                Widget* h = w->HitTest(x, y);
                if (h) { pressed_ = h->Clickable() ? h : nullptr; break; }
            }
            SetCapture(hwnd);
            return 0;
        }
        case WM_LBUTTONUP: {
            if (GetCapture() == hwnd) ReleaseCapture();
            float s = S();
            float x = (float)GET_X_LPARAM(lp) / s;
            float y = (float)GET_Y_LPARAM(lp) / s;
            if (pressed_) {
                Widget* clicked = pressed_;
                pressed_ = nullptr;
                bool callbackCompleted = false;
                for (auto& w : widgets_) {
                    if (!w->visible) continue;
                    Widget* h = w->HitTest(x, y);
                    if (h == clicked) {
                        inWidgetCallback_ = true;
                        try {
                            h->OnClick(*this);
                        } catch (...) {
                            inWidgetCallback_ = false;
                            if (pendingRebuild_) RebuildPage();
                            throw;
                        }
                        inWidgetCallback_ = false;
                        callbackCompleted = true;
                        if (auto* toggle = dynamic_cast<Toggle*>(clicked); toggle && toggle->NeedsAnimation()) {
                            // Run a short 16 ms easing loop for the switch knob and track color.
                            SetTimer(hwnd, kPageFadeTimerId, 16, nullptr);
                        }
                        break;
                    }
                    if (h) break;
                }
                if (callbackCompleted && pendingRebuild_) RebuildPage();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC dc = (HDC)wp;
            const auto toColorRef = [](const D2D1_COLOR_F& c) {
                const auto ch = [](float v) { return static_cast<BYTE>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                return RGB(ch(c.r), ch(c.g), ch(c.b));
            };
            const int themeIndex = static_cast<int>(d2d::GetThemeMode());
            static HBRUSH brushes[3] = {
                CreateSolidBrush(RGB(14, 25, 42)),
                CreateSolidBrush(RGB(10, 12, 16)),
                CreateSolidBrush(RGB(255, 255, 255))
            };
            SetTextColor(dc, toColorRef(d2d::colors::Text()));
            SetBkColor(dc, toColorRef(d2d::colors::EditBg()));
            return reinterpret_cast<LRESULT>(brushes[std::clamp(themeIndex, 0, 2)]);
        }
        case WM_TIMER: {
            if (wp == kUiTimerId) Tick();
            else if (wp == kPageFadeTimerId) {
                pageFadeAlpha_ = std::max(0.0f, pageFadeAlpha_ - 0.025f);
                if (barAnimationTicks_ > 0) --barAnimationTicks_;
                bool toggleNeedsAnimation = false;
                std::function<void(Widget*)> inspect = [&](Widget* widget) {
                    if (!widget || toggleNeedsAnimation) return;
                    if (auto* toggle = dynamic_cast<Toggle*>(widget))
                        toggleNeedsAnimation = toggle->NeedsAnimation();
                    for (auto& child : widget->children) inspect(child.get());
                };
                for (auto& widget : widgets_) inspect(widget.get());
                if (pageFadeAlpha_ <= 0.001f && barAnimationTicks_ == 0 && !toggleNeedsAnimation) {
                    pageFadeAlpha_ = 0.0f;
                    KillTimer(hwnd, kPageFadeTimerId);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_ENDSESSION: {
            // ENDSESSION_LOGOFF is a user logoff, not a machine shutdown/reboot.
            // Only report the latter so the bot does not label a logoff as PC offline.
            const bool confirmedPowerTransition = wp != 0 && (lp & ENDSESSION_LOGOFF) == 0;
            if (confirmedPowerTransition) {
                logger::Info(MOD, "Windows confirmed shutdown/restart; sending best-effort Telegram notice");
                app::Instance().NotifySystemShutdown();
            }
            return 0;
        }
        case WM_CLOSE: {
            auto cfg = config::StoreInstance().Snapshot();
            if (cfg.closeToTray && cfg.showTrayIcon && trayAdded_) {
                logger::Info(MOD, "WM_CLOSE routed to tray; application remains running");
                ShowWindow(hwnd, SW_HIDE);
                if (trayAdded_ && !balloonShown_) {
                    balloonShown_ = true;
                    NOTIFYICONDATAW nid{};
                    nid.cbSize = sizeof(nid);
                    nid.hWnd = hwnd;
                    nid.uID = 1;
                    nid.uFlags = NIF_INFO;
                    nid.dwInfoFlags = NIIF_INFO;
                    wcscpy_s(nid.szInfoTitle, L"Nexus PC Control");
                    wcscpy_s(nid.szInfo, L"Приложение продолжает работать в фоне. "
                                         L"Открыть панель можно из трея или повторным запуском.");
                    Shell_NotifyIconW(NIM_MODIFY, &nid);
                }
                logger::Info(MOD, "dashboard hidden; background agent remains active");
            } else {
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_DESTROY: {
            logger::InfoW(MOD, L"main window WM_DESTROY; thread=" + std::to_wstring(GetCurrentThreadId()));
            KillTimer(hwnd, kUiTimerId);
            KillTimer(hwnd, kPageFadeTimerId);
            RemoveTrayIcon();
            hwnd_ = nullptr;
            logger::Info(MOD, "posting WM_QUIT after main window destruction");
            PostQuitMessage(0);
            return 0;
        }
        default: {
            if (msg == kMsgPairReq) {
                auto* req = (bot::PairRequest*)lp;
                ShowPairDialog(*req);
                delete req;
                return 0;
            }
            if (msg == kMsgTestRes) {
                auto* m = (std::wstring*)lp;
                OnTestResult(wp != 0, *m);
                delete m;
                return 0;
            }
            if (msg == kMsgTray) {
                if (lp == WM_LBUTTONUP || lp == WM_LBUTTONDBLCLK) {
                    ShowWindow(hwnd, SW_RESTORE);
                    SetForegroundWindow(hwnd);
                } else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
                    HMENU menu = CreatePopupMenu();
                    bool autostart = app::IsAutostartEnabled();
                    auto st = app::Instance().BotRef().GetState();
                    AppendMenuW(menu, MF_STRING, 1, L"Открыть панель управления");
                    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(menu, MF_STRING | (autostart ? MF_CHECKED : 0), 2, L"Запускать с Windows");
                    AppendMenuW(menu, MF_STRING | (st == bot::State::Paused ? MF_CHECKED : 0), 3, L"Пауза бота");
                    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(menu, MF_STRING, 4, L"Выход");
                    POINT pt;
                    GetCursorPos(&pt);
                    SetForegroundWindow(hwnd);
                    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                            pt.x, pt.y, 0, hwnd, nullptr);
                    DestroyMenu(menu);
                    switch (id) {
                        case 1:
                            ShowWindow(hwnd, SW_SHOWNORMAL);
                            SetForegroundWindow(hwnd);
                            break;
                        case 2: {
                            auto& store = config::StoreInstance();
                            auto previous = store.Snapshot();
                            auto updated = previous;
                            updated.autostart = !autostart;
                            if (!store.Update(updated) || !app::SetAutostart(!autostart)) {
                                // Keep JSON configuration and HKCU\Run consistent on failure.
                                const bool configRestored = store.Update(previous);
                                const bool registryRestored = app::SetAutostart(autostart);
                                const std::wstring detail = L"Не удалось изменить автозапуск." +
                                    std::wstring((!configRestored || !registryRestored)
                                        ? L" Не удалось полностью восстановить прежние настройки; проверьте параметры автозапуска."
                                        : L" Настройки возвращены к предыдущим значениям.");
                                app::MessageBoxInfo(hwnd, L"Nexus PC Control", detail, MB_ICONERROR);
                            }
                            break;
                        }
                        case 3:
                            if (st == bot::State::Paused) app::Instance().BotRef().Resume();
                            else app::Instance().BotRef().Pause();
                            UpdateTrayTip();
                            break;
                        case 4:
                            DestroyWindow(hwnd);
                            break;
                    }
                }
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
    }
}

void MainWindow::Tick() {
    // Dynamic labels read fresh snapshots during Draw(); rebuilding the widget tree
    // here used to invalidate hover/pressed pointers every second.
    const uint64_t now = GetTickCount64();
    if (now - lastTrayTipTick_ >= 3000) {
        UpdateTrayTip();
        lastTrayTipTick_ = now;
    }
    if (hwnd_ && page_ == Page::Dashboard) {
        bool barsNeedAnimation = false;
        std::function<void(Widget*)> inspect = [&](Widget* widget) {
            if (!widget || barsNeedAnimation) return;
            if (auto* bar = dynamic_cast<Bar*>(widget))
                barsNeedAnimation = bar->NeedsAnimation();
            for (auto& child : widget->children) inspect(child.get());
        };
        for (auto& widget : widgets_) inspect(widget.get());
        if (barsNeedAnimation) {
            barAnimationTicks_ = 14u;
            SetTimer(hwnd_, kPageFadeTimerId, 16, nullptr);
        }
    }
    // A hidden/minimized window is served by the tray and does not need
    // periodic painting. The timer still refreshes tray state above.
    if (hwnd_ && IsWindowVisible(hwnd_) && !IsIconic(hwnd_))
        InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::ShowPairDialog(const bot::PairRequest& req) {
    std::wstring who = req.firstName;
    if (!req.username.empty()) who += L" (@" + req.username + L")";
    std::wstring text =
        L"Пользователь " + who + L"\nID: " + std::to_wstring(req.userId) +
        L"\n\nзапрашивает доступ к управлению этим компьютером через Telegram.\n\n"
        L"Разрешить доступ?\n\n(Альтернатива: пользователь может ввести код сопряжения "
        L"из раздела «Безопасность» командой /pair КОД)";
    FlashWindow(hwnd_, TRUE);
    HWND owner = IsWindowVisible(hwnd_) ? hwnd_ : nullptr;
    int r = MessageBoxW(owner, text.c_str(),
                        L"Nexus PC Control — запрос доступа",
                        MB_YESNO | MB_ICONQUESTION | MB_TOPMOST | MB_SETFOREGROUND);
    if (r == IDYES) {
        if (app::Instance().BotRef().ApprovePendingPair(req)) {
            logger::Info(MOD, "pair approved via dialog");
        } else {
            MessageBoxW(hwnd_, L"Не удалось подтвердить сопряжение. Возможно, запрос истёк или настройки не удалось сохранить. Проверьте журнал и повторите запрос.",
                        L"Nexus PC Control", MB_OK | MB_ICONWARNING | MB_TOPMOST);
            logger::Info(MOD, "expired pair request approval rejected");
        }
    } else {
        app::Instance().BotRef().DenyPendingPair(req);
        logger::Info(MOD, "pair denied via dialog");
    }
    if (page_ == Page::Security) RequestRebuild();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void MainWindow::OnTestResult(bool ok, const std::wstring& m) {
    testOk_ = ok;
    testMsg_ = m;
    if (page_ == Page::TgApi) RequestRebuild();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

} // namespace ui
