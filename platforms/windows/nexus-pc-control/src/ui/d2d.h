// Nexus PC Control - Direct2D/DirectWrite rendering helpers
#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <map>
#include <string>
#include <memory>
#include <vector>
#include <cstdint>

namespace d2d {

enum class ThemeMode : int { Blue = 0, Black = 1, Light = 2 };
void SetThemeMode(ThemeMode mode);
ThemeMode GetThemeMode();

// Runtime palettes. Theme changes are applied on the UI thread and affect
// all subsequent Direct2D draws without recreating the render target.
namespace colors {
    inline D2D1_COLOR_F C(float r, float g, float b, float a = 1.0f) {
        return D2D1_COLOR_F{ r / 255.0f, g / 255.0f, b / 255.0f, a };
    }
    D2D1_COLOR_F WindowBg();
    D2D1_COLOR_F SidebarBg();
    D2D1_COLOR_F CardBg();
    D2D1_COLOR_F CardHover();
    D2D1_COLOR_F CardStroke();
    D2D1_COLOR_F Accent();
    D2D1_COLOR_F AccentDim();
    D2D1_COLOR_F TgBlue();
    D2D1_COLOR_F Danger();
    D2D1_COLOR_F DangerDim();
    D2D1_COLOR_F Success();
    D2D1_COLOR_F Warning();
    D2D1_COLOR_F Text();
    D2D1_COLOR_F TextSub();
    D2D1_COLOR_F TextDim();
    D2D1_COLOR_F EditBg();
    D2D1_COLOR_F BarTrack();
    D2D1_COLOR_F Divider();
    D2D1_COLOR_F Shadow();
    D2D1_COLOR_F ButtonBg();
    D2D1_COLOR_F SubtleBg();
    D2D1_COLOR_F ToggleOff();
    D2D1_COLOR_F DisabledBg();
    D2D1_COLOR_F PrimaryButton();
    D2D1_COLOR_F PrimaryButtonHover();
    D2D1_COLOR_F PrimaryText();
    D2D1_COLOR_F Brand();
}

struct TextOptions {
    float size = 14.0f;             // DIP
    std::wstring fontFamily = L"Segoe UI";
    D2D1_COLOR_F color = colors::Text();
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING;
    DWRITE_PARAGRAPH_ALIGNMENT valign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
    DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_REGULAR;
};

class Renderer {
public:
    ~Renderer();

    bool Init(HWND hwnd);
    void Resize(UINT w, UINT h);
    void UpdateDpi(UINT dpi);
    bool BeginDraw();
    void EndDraw();
    void PushClip(const D2D1_RECT_F& rect);
    void PopClip();
    void PushTranslation(float x, float y);
    void PopTransform();
    HWND Hwnd() const { return hwnd_; }

    // --- primitives ---------------------------------------------------------
    void FillRoundRect(const D2D1_RECT_F& rc, float radius, const D2D1_COLOR_F& c);
    void StrokeRoundRect(const D2D1_RECT_F& rc, float radius, float strokeW, const D2D1_COLOR_F& c);
    void FillRect(const D2D1_RECT_F& rc, const D2D1_COLOR_F& c);
    void FillCircle(const D2D1_POINT_2F& center, float radius, const D2D1_COLOR_F& c);
    void FillEllipse(const D2D1_POINT_2F& center, float rx, float ry, const D2D1_COLOR_F& c);
    void Line(const D2D1_POINT_2F& a, const D2D1_POINT_2F& b, float w, const D2D1_COLOR_F& c);

    // --- text ---------------------------------------------------------------
    // Draws single-line text within rect. size is in DIP (scaled for DPI).
    void Text(const std::wstring& text, const D2D1_RECT_F& rc, const TextOptions& opt);
    // Measures single-line text width/height in DIP
    D2D1_SIZE_F MeasureText(const std::wstring& text, const TextOptions& opt);

    // Clears whole target with color
    void Clear(const D2D1_COLOR_F& c);

    float DpiScale() const { return dpiScale_; }

private:
    bool CreateRenderTarget();
    void ReleaseTargetResources();
    ID2D1SolidColorBrush* Brush(const D2D1_COLOR_F& c);
    IDWriteTextFormat* Format(const TextOptions& opt);

    HWND hwnd_ = nullptr;
    ID2D1Factory* factory_ = nullptr;
    ID2D1HwndRenderTarget* rt_ = nullptr;
    IDWriteFactory* dwrite_ = nullptr;
    std::map<uint32_t, ID2D1SolidColorBrush*> brushes_;
    std::map<uint32_t, IDWriteTextFormat*> formats_;
    std::vector<D2D1_MATRIX_3X2_F> transformStack_;
    float dpiScale_ = 1.0f;
};

// Rect helpers
inline bool InRect(const D2D1_RECT_F& rc, float x, float y) {
    return x >= rc.left && x <= rc.right && y >= rc.top && y <= rc.bottom;
}

} // namespace d2d
