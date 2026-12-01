// Nexus PC Control - Direct2D renderer implementation
#include "d2d.h"
#include <algorithm>
#include <cmath>
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

namespace d2d {

namespace {
ThemeMode g_themeMode = ThemeMode::Blue;
}

void SetThemeMode(ThemeMode mode) {
    switch (mode) {
        case ThemeMode::Blue:
        case ThemeMode::Black:
        case ThemeMode::Light:
            g_themeMode = mode;
            break;
        default:
            g_themeMode = ThemeMode::Blue;
            break;
    }
}

ThemeMode GetThemeMode() { return g_themeMode; }

namespace colors {
D2D1_COLOR_F WindowBg()   { return g_themeMode == ThemeMode::Light ? C(0xF1,0xF4,0xF8) : (g_themeMode == ThemeMode::Black ? C(0x08,0x09,0x0C) : C(0x09,0x10,0x1D)); }
D2D1_COLOR_F SidebarBg()  { return g_themeMode == ThemeMode::Light ? C(0xE8,0xEE,0xF5) : (g_themeMode == ThemeMode::Black ? C(0x04,0x05,0x08) : C(0x07,0x0D,0x18)); }
D2D1_COLOR_F CardBg()     { return g_themeMode == ThemeMode::Light ? C(0xFF,0xFF,0xFF) : (g_themeMode == ThemeMode::Black ? C(0x11,0x13,0x18) : C(0x13,0x20,0x33)); }
D2D1_COLOR_F CardHover()  { return g_themeMode == ThemeMode::Light ? C(0xEE,0xF4,0xFA) : (g_themeMode == ThemeMode::Black ? C(0x1F,0x23,0x2B) : C(0x1B,0x2F,0x49)); }
D2D1_COLOR_F CardStroke() { return g_themeMode == ThemeMode::Light ? C(0xC9,0xD4,0xE1) : (g_themeMode == ThemeMode::Black ? C(0x2D,0x32,0x3B) : C(0x2A,0x41,0x5E)); }
D2D1_COLOR_F Accent()     { return g_themeMode == ThemeMode::Light ? C(0x16,0x77,0xC8) : (g_themeMode == ThemeMode::Black ? C(0x51,0xC5,0xF5) : C(0x4A,0xD0,0xF5)); }
D2D1_COLOR_F AccentDim()  { return g_themeMode == ThemeMode::Light ? C(0x17,0x6B,0xB0) : (g_themeMode == ThemeMode::Black ? C(0x1F,0x70,0xA0) : C(0x28,0x89,0xBB)); }
D2D1_COLOR_F TgBlue()     { return g_themeMode == ThemeMode::Light ? C(0x27,0x88,0xD8) : C(0x35,0xA8,0xF2); }
D2D1_COLOR_F Danger()     { return g_themeMode == ThemeMode::Light ? C(0xC4,0x3D,0x44) : C(0xE5,0x48,0x4D); }
D2D1_COLOR_F DangerDim()  { return g_themeMode == ThemeMode::Light ? C(0x9C,0x30,0x36) : C(0xA6,0x33,0x36); }
D2D1_COLOR_F Success()    { return g_themeMode == ThemeMode::Light ? C(0x17,0x86,0x5C) : C(0x5D,0xC1,0xA1); }
D2D1_COLOR_F Warning()    { return g_themeMode == ThemeMode::Light ? C(0xB7,0x7A,0x17) : C(0xE6,0xB4,0x50); }
D2D1_COLOR_F Text()       { return g_themeMode == ThemeMode::Light ? C(0x17,0x22,0x34) : C(0xF4,0xF7,0xFA); }
D2D1_COLOR_F TextSub()    { return g_themeMode == ThemeMode::Light ? C(0x3D,0x4D,0x63) : C(0xC0,0xCF,0xE2); }
D2D1_COLOR_F TextDim()    { return g_themeMode == ThemeMode::Light ? C(0x66,0x75,0x8B) : (g_themeMode == ThemeMode::Black ? C(0x86,0x91,0xA0) : C(0x91,0xA6,0xC0)); }
D2D1_COLOR_F EditBg()     { return g_themeMode == ThemeMode::Light ? C(0xFF,0xFF,0xFF) : (g_themeMode == ThemeMode::Black ? C(0x0A,0x0C,0x10) : C(0x0E,0x19,0x2A)); }
D2D1_COLOR_F BarTrack()   { return g_themeMode == ThemeMode::Light ? C(0xE1,0xE7,0xEF) : (g_themeMode == ThemeMode::Black ? C(0x14,0x17,0x1D) : C(0x18,0x25,0x36)); }
D2D1_COLOR_F Divider()    { return g_themeMode == ThemeMode::Light ? C(0xD5,0xDD,0xE7) : (g_themeMode == ThemeMode::Black ? C(0x22,0x26,0x2D) : C(0x26,0x36,0x4B)); }
D2D1_COLOR_F Shadow()     { return C(0x00,0x00,0x00, g_themeMode == ThemeMode::Light ? 0.10f : (g_themeMode == ThemeMode::Black ? 0.48f : 0.30f)); }
D2D1_COLOR_F ButtonBg()   { return g_themeMode == ThemeMode::Light ? C(0xE9,0xEF,0xF6) : (g_themeMode == ThemeMode::Black ? C(0x20,0x24,0x2C) : C(0x18,0x27,0x3B)); }
D2D1_COLOR_F SubtleBg()   { return g_themeMode == ThemeMode::Light ? C(0xF3,0xF6,0xFA) : (g_themeMode == ThemeMode::Black ? C(0x15,0x19,0x1F) : C(0x12,0x1E,0x2F)); }
D2D1_COLOR_F ToggleOff()  { return g_themeMode == ThemeMode::Light ? C(0xAE,0xB9,0xC7) : C(0x55,0x55,0x55); }
D2D1_COLOR_F DisabledBg() { return g_themeMode == ThemeMode::Light ? C(0xE5,0xE9,0xEF) : C(0x30,0x30,0x30); }
D2D1_COLOR_F PrimaryButton() { return g_themeMode == ThemeMode::Light ? C(0x16,0x77,0xC8) : (g_themeMode == ThemeMode::Black ? C(0x2B,0x84,0xB8) : C(0x2B,0x84,0xB8)); }
D2D1_COLOR_F PrimaryButtonHover() { return g_themeMode == ThemeMode::Light ? C(0x13,0x68,0xB5) : (g_themeMode == ThemeMode::Black ? C(0x53,0xBE,0xE8) : C(0x52,0xC3,0xF5)); }
D2D1_COLOR_F PrimaryText() { return g_themeMode == ThemeMode::Light ? C(0xFF,0xFF,0xFF) : C(0x07,0x14,0x20); }
D2D1_COLOR_F Brand() { return g_themeMode == ThemeMode::Blue ? C(0x65,0xD5,0xFA) : Text(); }
} // namespace colors

Renderer::~Renderer() {
    ReleaseTargetResources();
    for (auto& kv : formats_) if (kv.second) kv.second->Release();
    formats_.clear();
    if (dwrite_) { dwrite_->Release(); dwrite_ = nullptr; }
    if (factory_) { factory_->Release(); factory_ = nullptr; }
}

void Renderer::ReleaseTargetResources() {
    for (auto& kv : brushes_) if (kv.second) kv.second->Release();
    brushes_.clear();
    if (rt_) { rt_->Release(); rt_ = nullptr; }
}

bool Renderer::CreateRenderTarget() {
    if (rt_) return true;
    if (!factory_ || !hwnd_ || !IsWindow(hwnd_)) return false;

    RECT rc{};
    if (!GetClientRect(hwnd_, &rc)) return false;
    const UINT width = static_cast<UINT>(std::max<LONG>(1, rc.right - rc.left));
    const UINT height = static_cast<UINT>(std::max<LONG>(1, rc.bottom - rc.top));
    const D2D1_SIZE_U size = D2D1::SizeU(width, height);
    const HRESULT hr = factory_->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(hwnd_, size, D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS),
        &rt_);
    if (FAILED(hr) || !rt_) {
        if (rt_) { rt_->Release(); rt_ = nullptr; }
        OutputDebugStringW(L"NexusPC: Direct2D render-target creation failed.\n");
        return false;
    }
    return true;
}

bool Renderer::Init(HWND hwnd) {
    hwnd_ = hwnd;
    if (!factory_) {
        const HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory_);
        if (FAILED(hr) || !factory_) return false;
    }
    if (!dwrite_) {
        const HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                               reinterpret_cast<IUnknown**>(&dwrite_));
        if (FAILED(hr) || !dwrite_) return false;
    }

    UINT dpi = GetDpiForWindow(hwnd_);
    if (dpi == 0) dpi = 96;
    dpiScale_ = static_cast<float>(dpi) / 96.0f;
    return CreateRenderTarget();
}

void Renderer::Resize(UINT w, UINT h) {
    if (!rt_) {
        CreateRenderTarget();
        return;
    }
    const HRESULT hr = rt_->Resize(D2D1::SizeU(std::max<UINT>(1, w), std::max<UINT>(1, h)));
    if (hr == D2DERR_RECREATE_TARGET) {
        ReleaseTargetResources();
        if (!CreateRenderTarget())
            OutputDebugStringW(L"NexusPC: Direct2D target recreation after resize failed.\n");
    }
}

void Renderer::UpdateDpi(UINT dpi) {
    if (dpi < 48 || dpi > 768) dpi = 96;
    dpiScale_ = static_cast<float>(dpi) / 96.0f;
    // Text formats include the scaled font size, so they must be recreated.
    for (auto& kv : formats_) if (kv.second) kv.second->Release();
    formats_.clear();
}

bool Renderer::BeginDraw() {
    if (!rt_ && !CreateRenderTarget()) return false;
    rt_->BeginDraw();
    return true;
}

void Renderer::PushClip(const D2D1_RECT_F& rect) {
    if (rt_) rt_->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
}

void Renderer::PopClip() {
    if (rt_) rt_->PopAxisAlignedClip();
}

void Renderer::PushTranslation(float x, float y) {
    if (!rt_) return;
    D2D1_MATRIX_3X2_F current{};
    rt_->GetTransform(&current);
    transformStack_.push_back(current);
    current._31 += x;
    current._32 += y;
    rt_->SetTransform(current);
}

void Renderer::PopTransform() {
    if (!rt_ || transformStack_.empty()) return;
    rt_->SetTransform(transformStack_.back());
    transformStack_.pop_back();
}

void Renderer::EndDraw() {
    if (!rt_) return;
    const HRESULT hr = rt_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        // Factory/DirectWrite objects outlive the target. Only target-bound
        // brushes and the HWND render target are discarded and recreated.
        ReleaseTargetResources();
        if (!CreateRenderTarget())
            OutputDebugStringW(L"NexusPC: Direct2D target recovery failed; retrying on next paint.\n");
    } else if (FAILED(hr)) {
        OutputDebugStringW(L"NexusPC: Direct2D EndDraw returned an error.\n");
    }
}

void Renderer::Clear(const D2D1_COLOR_F& c) {
    if (rt_) rt_->Clear(c);
}

ID2D1SolidColorBrush* Renderer::Brush(const D2D1_COLOR_F& c) {
    if (!rt_) return nullptr;
    const auto channel = [](float value) -> uint32_t {
        if (!std::isfinite(value)) value = 0.0f;
        return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
    };
    const uint32_t key = (channel(c.a) << 24) | (channel(c.r) << 16) |
                         (channel(c.g) << 8) | channel(c.b);
    auto it = brushes_.find(key);
    if (it != brushes_.end()) return it->second;
    ID2D1SolidColorBrush* brush = nullptr;
    const HRESULT hr = rt_->CreateSolidColorBrush(c, &brush);
    if (FAILED(hr) || !brush) return nullptr;
    brushes_.emplace(key, brush);
    return brush;
}

static uint32_t FormatKey(const TextOptions& o) {
    uint32_t k = (uint32_t)(o.size * 4) & 0xFFFF;
    k |= (uint32_t)o.weight << 16;
    k |= (uint32_t)o.align << 28;
    k |= (uint32_t)o.valign << 30;
    // Fold font family into the key (MDL2 icons and Segoe UI text need distinct formats).
    for (wchar_t ch : o.fontFamily) k = (k ^ static_cast<uint32_t>(ch)) * 16777619u;
    return k;
}

IDWriteTextFormat* Renderer::Format(const TextOptions& opt) {
    if (!dwrite_) return nullptr;
    uint32_t key = FormatKey(opt);
    auto it = formats_.find(key);
    if (it != formats_.end()) return it->second;
    IDWriteTextFormat* f = nullptr;
    const HRESULT hr = dwrite_->CreateTextFormat(opt.fontFamily.c_str(), nullptr, opt.weight,
                              DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                              opt.size * dpiScale_, L"ru-RU", &f);
    if (FAILED(hr) || !f) return nullptr;
    f->SetTextAlignment(opt.align);
    f->SetParagraphAlignment(opt.valign);
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    formats_.emplace(key, f);
    return f;
}

void Renderer::Text(const std::wstring& text, const D2D1_RECT_F& rc, const TextOptions& opt) {
    if (!rt_) return;
    auto* fmt = Format(opt);
    if (!fmt) return;
    D2D1_RECT_F scaled = D2D1::RectF(rc.left * dpiScale_, rc.top * dpiScale_,
                                     rc.right * dpiScale_, rc.bottom * dpiScale_);
    auto* brush = Brush(opt.color);
    if (brush) rt_->DrawText(text.c_str(), (UINT32)text.size(), fmt, scaled, brush);
}

D2D1_SIZE_F Renderer::MeasureText(const std::wstring& text, const TextOptions& opt) {
    D2D1_SIZE_F out{};
    if (!rt_) return out;
    auto* fmt = Format(opt);
    if (!fmt) return out;
    IDWriteTextLayout* layout = nullptr;
    dwrite_->CreateTextLayout(text.c_str(), (UINT32)text.size(), fmt, 10000.0f, 100.0f, &layout);
    if (layout) {
        DWRITE_TEXT_METRICS tm{};
        layout->GetMetrics(&tm);
        out.width = tm.width / dpiScale_;
        out.height = tm.height / dpiScale_;
        layout->Release();
    }
    return out;
}

void Renderer::FillRoundRect(const D2D1_RECT_F& rc, float radius, const D2D1_COLOR_F& c) {
    if (!rt_) return;
    D2D1_RECT_F scaled = D2D1::RectF(rc.left * dpiScale_, rc.top * dpiScale_,
                                     rc.right * dpiScale_, rc.bottom * dpiScale_);
    float r = radius * dpiScale_;
    if (auto* brush = Brush(c)) rt_->FillRoundedRectangle(D2D1::RoundedRect(scaled, r, r), brush);
}

void Renderer::StrokeRoundRect(const D2D1_RECT_F& rc, float radius, float strokeW,
                               const D2D1_COLOR_F& c) {
    if (!rt_) return;
    D2D1_RECT_F scaled = D2D1::RectF(rc.left * dpiScale_, rc.top * dpiScale_,
                                     rc.right * dpiScale_, rc.bottom * dpiScale_);
    float r = radius * dpiScale_;
    if (auto* brush = Brush(c)) rt_->DrawRoundedRectangle(D2D1::RoundedRect(scaled, r, r), brush, strokeW * dpiScale_);
}

void Renderer::FillRect(const D2D1_RECT_F& rc, const D2D1_COLOR_F& c) {
    if (!rt_) return;
    D2D1_RECT_F scaled = D2D1::RectF(rc.left * dpiScale_, rc.top * dpiScale_,
                                     rc.right * dpiScale_, rc.bottom * dpiScale_);
    if (auto* brush = Brush(c)) rt_->FillRectangle(scaled, brush);
}

void Renderer::FillCircle(const D2D1_POINT_2F& center, float radius, const D2D1_COLOR_F& c) {
    FillEllipse(center, radius, radius, c);
}

void Renderer::FillEllipse(const D2D1_POINT_2F& center, float rx, float ry, const D2D1_COLOR_F& c) {
    if (!rt_) return;
    D2D1_ELLIPSE e = D2D1::Ellipse(
        D2D1::Point2F(center.x * dpiScale_, center.y * dpiScale_),
        rx * dpiScale_, ry * dpiScale_);
    if (auto* brush = Brush(c)) rt_->FillEllipse(e, brush);
}

void Renderer::Line(const D2D1_POINT_2F& a, const D2D1_POINT_2F& b, float w, const D2D1_COLOR_F& c) {
    if (!rt_) return;
    if (auto* brush = Brush(c)) {
        rt_->DrawLine(D2D1::Point2F(a.x * dpiScale_, a.y * dpiScale_),
                      D2D1::Point2F(b.x * dpiScale_, b.y * dpiScale_),
                      brush, w * dpiScale_);
    }
}

} // namespace d2d
