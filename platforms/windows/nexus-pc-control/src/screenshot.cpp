// Nexus PC Control - screenshot capture implementation (GDI -> WIC PNG)
#include "screenshot.h"
#include "log.h"
#include "util.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincodec.h>
#include <oleauto.h>
#include <algorithm>
#include <climits>
#include <cstring>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace screenshot {

static const char* MOD = "shot";

static bool IsDefaultInputDesktop(HDESK desktop) {
    if (!desktop) return false;
    wchar_t name[128]{};
    DWORD needed = 0;
    return GetUserObjectInformationW(desktop, UOI_NAME, name, sizeof(name), &needed) != FALSE &&
           _wcsicmp(name, L"Default") == 0;
}

bool IsWorkstationLocked() {
    HDESK h = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!h) return true;
    const bool unavailable = !IsDefaultInputDesktop(h);
    CloseDesktop(h);
    return unavailable;
}

namespace {

struct WipePixels {
    std::vector<uint8_t>& pixels;
    ~WipePixels() {
        if (!pixels.empty()) SecureZeroMemory(pixels.data(), pixels.size());
    }
};

bool GrabVirtualScreen(std::vector<uint8_t>& pixels, int& w, int& h, int& xOff, int& yOff) {
    xOff = GetSystemMetrics(SM_XVIRTUALSCREEN);
    yOff = GetSystemMetrics(SM_YVIRTUALSCREEN);
    w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (w <= 0 || h <= 0 || w > 16384 || h > 16384 ||
        static_cast<uint64_t>(w) * static_cast<uint64_t>(h) > 40000000ULL ||
        static_cast<uint64_t>(w) + static_cast<uint64_t>(h) > 10000ULL) return false;

    HDC screenDc = GetDC(nullptr);
    if (!screenDc) return false;
    HDC memDc = CreateCompatibleDC(screenDc);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;      // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(screenDc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool ok = false;
    if (bmp && memDc && bits) {
        HGDIOBJ old = SelectObject(memDc, bmp);
        if (old && old != HGDI_ERROR) {
            if (BitBlt(memDc, 0, 0, w, h, screenDc, xOff, yOff, SRCCOPY)) {
                const size_t size = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
                try {
                    pixels.resize(size);
                    memcpy(pixels.data(), bits, size);
                    ok = true;
                } catch (...) {
                    pixels.clear();
                }
            }
            SelectObject(memDc, old);
        }
    }
    if (bits) {
        const size_t dibBytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
        SecureZeroMemory(bits, dibBytes);
    }
    if (bmp) DeleteObject(bmp);
    if (memDc) DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);
    return ok;
}

bool GetFileSize64(const std::wstring& path, uint64_t& sizeOut) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    const bool ok = GetFileSizeEx(file, &size) != FALSE && size.QuadPart >= 0;
    CloseHandle(file);
    if (!ok) return false;
    sizeOut = static_cast<uint64_t>(size.QuadPart);
    return true;
}

bool EncodeImage(const std::vector<uint8_t>& bgra, int w, int h,
                 const GUID& encoderClsid, int jpegQuality,
                 const std::wstring& outPath) {
    if (w <= 0 || h <= 0) return false;
    const bool jpeg = IsEqualGUID(encoderClsid, GUID_ContainerFormatJpeg) != FALSE;
    const bool png = IsEqualGUID(encoderClsid, GUID_ContainerFormatPng) != FALSE;
    if (!jpeg && !png) return false;

    const uint64_t expectedInput = static_cast<uint64_t>(w) *
                                   static_cast<uint64_t>(h) * 4ULL;
    if (expectedInput != bgra.size() || expectedInput > UINT_MAX) return false;

    bool ok = false;
    IWICImagingFactory* factory = nullptr;
    IWICBitmap* source = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    IWICBitmapLock* lock = nullptr;
    IWICFormatConverter* converter = nullptr;

    do {
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&factory)))) break;
        if (FAILED(factory->CreateBitmap(static_cast<UINT>(w), static_cast<UINT>(h),
                                         GUID_WICPixelFormat32bppBGRA,
                                         WICBitmapCacheOnLoad, &source))) break;
        if (FAILED(source->Lock(nullptr, WICBitmapLockWrite, &lock))) break;

        BYTE* sourceData = nullptr;
        UINT sourceSize = 0;
        if (FAILED(lock->GetDataPointer(&sourceSize, &sourceData)) || !sourceData ||
            sourceSize < expectedInput) break;
        memcpy(sourceData, bgra.data(), static_cast<size_t>(expectedInput));
        lock->Release();
        lock = nullptr;

        if (FAILED(factory->CreateStream(&stream))) break;
        if (FAILED(stream->InitializeFromFilename(outPath.c_str(), GENERIC_WRITE))) break;
        if (FAILED(factory->CreateEncoder(encoderClsid, nullptr, &encoder))) break;
        if (FAILED(encoder->Initialize(stream, WICBitmapEncoderNoCache))) break;
        if (FAILED(encoder->CreateNewFrame(&frame, &props))) break;

        if (jpeg && props) {
            PROPBAG2 option{};
            option.pstrName = const_cast<wchar_t*>(L"ImageQuality");
            VARIANT value{};
            VariantInit(&value);
            value.vt = VT_R4;
            value.fltVal = static_cast<float>(std::clamp(jpegQuality, 1, 100)) / 100.0f;
            const HRESULT propertyResult = props->Write(1, &option, &value);
            VariantClear(&value);
            if (FAILED(propertyResult)) break;
        }
        if (FAILED(frame->Initialize(props))) break;

        // SetPixelFormat negotiates the encoder's target format; it does not
        // convert BGRA input. Convert explicitly before passing pixels to WIC.
        WICPixelFormatGUID targetFormat = jpeg
            ? GUID_WICPixelFormat24bppBGR
            : GUID_WICPixelFormat32bppBGRA;
        if (FAILED(frame->SetPixelFormat(&targetFormat))) break;
        if (jpeg && !IsEqualGUID(targetFormat, GUID_WICPixelFormat24bppBGR)) break;
        if (png && !IsEqualGUID(targetFormat, GUID_WICPixelFormat32bppBGRA)) break;
        if (FAILED(factory->CreateFormatConverter(&converter))) break;
        if (FAILED(converter->Initialize(source, targetFormat,
                                         WICBitmapDitherTypeNone, nullptr,
                                         0.0, WICBitmapPaletteTypeCustom))) break;

        const UINT bytesPerPixel = jpeg ? 3u : 4u;
        const uint64_t stride64 = static_cast<uint64_t>(w) * bytesPerPixel;
        const uint64_t bufferSize64 = stride64 * static_cast<uint64_t>(h);
        if (stride64 > UINT_MAX || bufferSize64 > UINT_MAX) break;
        const UINT stride = static_cast<UINT>(stride64);
        const UINT bufferSize = static_cast<UINT>(bufferSize64);
        std::vector<BYTE> converted;
        struct ConvertedWipe {
            std::vector<BYTE>& bytes;
            ~ConvertedWipe() { if (!bytes.empty()) SecureZeroMemory(bytes.data(), bytes.size()); }
        } convertedWipe{converted};
        try {
            converted.resize(bufferSize);
        } catch (...) {
            break;
        }
        if (FAILED(converter->CopyPixels(nullptr, stride, bufferSize, converted.data()))) break;
        if (FAILED(frame->SetSize(static_cast<UINT>(w), static_cast<UINT>(h)))) break;
        if (FAILED(frame->WritePixels(static_cast<UINT>(h), stride, bufferSize,
                                      converted.data()))) break;
        if (FAILED(frame->Commit())) break;
        if (FAILED(encoder->Commit())) break;
        ok = true;
    } while (false);

    if (converter) converter->Release();
    if (lock) lock->Release();
    if (props) props->Release();
    if (frame) frame->Release();
    if (encoder) encoder->Release();
    if (stream) stream->Release();
    if (source) source->Release();
    if (factory) factory->Release();
    if (!ok) DeleteFileW(outPath.c_str());
    return ok;
}

} // namespace

#ifdef NEXUS_ENABLE_TEST_CLI
bool RunEncoderSelfTest(std::wstring& details) {
    HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool comOwned = SUCCEEDED(comHr);
    if (FAILED(comHr) && comHr != RPC_E_CHANGED_MODE) {
        details = L"COM initialization failed";
        return false;
    }
    struct ComGuard { bool owned; ~ComGuard() { if (owned) CoUninitialize(); } } comGuard{comOwned};

    const std::wstring tempDir = util::GetTempDir();
    if (tempDir.empty()) {
        details = L"temporary directory unavailable";
        return false;
    }
    std::wstring base = tempDir;
    if (base.back() != L'\\' && base.back() != L'/') base.push_back(L'\\');
    base += L"NexusPC_WIC_selftest_" + std::to_wstring(GetCurrentProcessId()) +
            L"_" + std::to_wstring(GetTickCount64());
    const std::wstring pngPath = base + L".png";
    const std::wstring jpgPath = base + L".jpg";

    std::vector<uint8_t> pixels;
    bool ok = false;
    try {
        constexpr int width = 64;
        constexpr int height = 48;
        pixels.resize(static_cast<size_t>(width) * height * 4u);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const size_t i = (static_cast<size_t>(y) * width + x) * 4u;
                pixels[i + 0] = static_cast<uint8_t>(x * 3);       // B
                pixels[i + 1] = static_cast<uint8_t>(y * 5);       // G
                pixels[i + 2] = static_cast<uint8_t>((x + y) * 2); // R
                pixels[i + 3] = 255;                               // A
            }
        }
        auto hasSignature = [](const std::wstring& path, bool jpeg) {
            HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE) return false;
            BYTE head[8]{};
            DWORD read = 0;
            bool valid = ReadFile(file, head, jpeg ? 2u : 8u, &read, nullptr) != FALSE &&
                         read == (jpeg ? 2u : 8u);
            if (valid && jpeg) {
                LARGE_INTEGER end{};
                LARGE_INTEGER minusTwo{};
                minusTwo.QuadPart = -2;
                BYTE tail[2]{};
                valid = head[0] == 0xFF && head[1] == 0xD8 &&
                        SetFilePointerEx(file, end, nullptr, FILE_END) &&
                        SetFilePointerEx(file, minusTwo, nullptr, FILE_CURRENT) &&
                        ReadFile(file, tail, 2, &read, nullptr) && read == 2 &&
                        tail[0] == 0xFF && tail[1] == 0xD9;
            } else if (valid) {
                static constexpr BYTE signature[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
                valid = memcmp(head, signature, sizeof(signature)) == 0;
            }
            CloseHandle(file);
            return valid;
        };
        auto decodesAsExpected = [](const std::wstring& path, const GUID& expectedContainer) {
            IWICImagingFactory* decoderFactory = nullptr;
            IWICBitmapDecoder* decoder = nullptr;
            IWICBitmapFrameDecode* decodedFrame = nullptr;
            bool valid = false;
            if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                           IID_PPV_ARGS(&decoderFactory))) &&
                SUCCEEDED(decoderFactory->CreateDecoderFromFilename(path.c_str(), nullptr,
                    GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) &&
                SUCCEEDED(decoder->GetFrame(0, &decodedFrame))) {
                UINT decodedWidth = 0, decodedHeight = 0;
                GUID decodedContainer{};
                valid = SUCCEEDED(decodedFrame->GetSize(&decodedWidth, &decodedHeight)) &&
                    SUCCEEDED(decoder->GetContainerFormat(&decodedContainer)) &&
                    decodedWidth == 64 && decodedHeight == 48 &&
                    IsEqualGUID(decodedContainer, expectedContainer) != FALSE;
            }
            if (decodedFrame) decodedFrame->Release();
            if (decoder) decoder->Release();
            if (decoderFactory) decoderFactory->Release();
            return valid;
        };
        const bool pngOk = EncodeImage(pixels, 64, 48, GUID_ContainerFormatPng, 0, pngPath) &&
                           hasSignature(pngPath, false) &&
                           decodesAsExpected(pngPath, GUID_ContainerFormatPng);
        const bool jpgOk = EncodeImage(pixels, 64, 48, GUID_ContainerFormatJpeg, 75, jpgPath) &&
                           hasSignature(jpgPath, true) &&
                           decodesAsExpected(jpgPath, GUID_ContainerFormatJpeg);
        ok = pngOk && jpgOk;
        details = ok ? L"WIC PNG/JPEG encoding, signatures, decoding and dimensions verified"
                     : L"WIC PNG/JPEG encoding, signature or decode validation failed";
    } catch (...) {
        details = L"allocation or encoder self-test exception";
        ok = false;
    }
    DeleteFileW(pngPath.c_str());
    DeleteFileW(jpgPath.c_str());
    return ok;
}
#endif

Result CaptureToTempFile() {
    Result res;

    if (IsWorkstationLocked()) {
        res.status = Status::Locked;
        res.error = L"Рабочий стол заблокирован — скриншот недоступен. Разблокируйте ПК и повторите.";
        logger::Warn(MOD, "capture refused: workstation locked");
        return res;
    }

    // Attach this thread to the interactive input desktop for the capture
    HDESK inputDesk = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS | DESKTOP_SWITCHDESKTOP);
    HDESK prevDesk = GetThreadDesktop(GetCurrentThreadId());
    bool switched = false;
    struct DesktopGuard {
        HDESK input;
        HDESK previous;
        bool& switched;
        ~DesktopGuard() {
            if (switched && previous) SetThreadDesktop(previous);
            if (input) CloseDesktop(input);
        }
    } desktopGuard{inputDesk, prevDesk, switched};
    if (inputDesk && IsDefaultInputDesktop(inputDesk)) {
        switched = SetThreadDesktop(inputDesk) != FALSE;
    }

    do {
        if (!switched) {
            // If the desktop switched between our check and now, treat as locked
            res.status = Status::Locked;
            res.error = L"Не удалось получить доступ к видимому рабочему столу (возможно, сеанс заблокирован).";
            break;
        }
        std::vector<uint8_t> bgra;
        WipePixels wipeBgra{bgra};
        int w = 0, h = 0, xOff = 0, yOff = 0;
        if (!GrabVirtualScreen(bgra, w, h, xOff, yOff)) {
            res.status = Status::CaptureFailed;
            res.error = L"Не удалось снять изображение рабочего стола.";
            break;
        }
        if (IsWorkstationLocked()) {
            res.status = Status::Locked;
            res.error = L"Скриншот отменён: во время захвата рабочий стол переключился на защищённый экран.";
            break;
        }

        (void)xOff; (void)yOff;

        // WIC needs COM. If this thread already has an MTA (bot thread),
        // APARTMENTTHREADED fails with RPC_E_CHANGED_MODE - fine, MTA works
        // for WIC and must NOT be uninitialized by us.
        HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        const bool comOwned = SUCCEEDED(comHr);   // S_OK or S_FALSE
        if (FAILED(comHr) && comHr != RPC_E_CHANGED_MODE) {
            res.status = Status::EncodeFailed;
            res.error = L"Не удалось инициализировать COM для создания скриншота.";
            break;
        }
        struct ComGuard { bool owned; ~ComGuard() { if (owned) CoUninitialize(); } } comGuard{comOwned};

        std::wstring tempDir = util::GetTempDir();
        if (tempDir.empty()) {
            res.status = Status::EncodeFailed;
            res.error = L"Не удалось определить временную папку Windows.";
            break;
        }
        if (tempDir.back() != L'\\' && tempDir.back() != L'/') tempDir.push_back(L'\\');
        std::wstring path = tempDir + L"nexus_shot_" +
            std::to_wstring(GetCurrentProcessId()) + L"_" +
            std::to_wstring(GetTickCount64()) + L".png";

        if (EncodeImage(bgra, w, h, GUID_ContainerFormatPng, 0, path)) {
            // Telegram sendPhoto accepts up to 10 MiB. Keep a margin for
            // consistency and retry JPEG compression before giving up.
            constexpr uint64_t kMaxUploadBytes = 9ULL * 1024ULL * 1024ULL + 512ULL * 1024ULL;
            uint64_t pngSize = 0;
            if (!GetFileSize64(path, pngSize)) {
                DeleteFileW(path.c_str());
                res.status = Status::EncodeFailed;
                res.error = L"Не удалось проверить размер скриншота.";
                break;
            }
            if (pngSize > kMaxUploadBytes) {
                std::wstring jpg = path.substr(0, path.size() - 4) + L".jpg";
                bool compressed = false;
                const int qualities[] = { 85, 75, 65, 55, 45 };
                for (int quality : qualities) {
                    DeleteFileW(jpg.c_str());
                    uint64_t jpgSize = 0;
                    if (EncodeImage(bgra, w, h, GUID_ContainerFormatJpeg, quality, jpg) &&
                        GetFileSize64(jpg, jpgSize) && jpgSize <= kMaxUploadBytes) {
                        compressed = true;
                        break;
                    }
                }
                if (compressed) {
                    DeleteFileW(path.c_str());
                    path = jpg;
                } else if (pngSize > kMaxUploadBytes) {
                    DeleteFileW(path.c_str());
                    DeleteFileW(jpg.c_str());
                    res.status = Status::EncodeFailed;
                    res.error = L"Скриншот не удалось сжать до лимита Telegram (10 МБ).";
                    break;
                } else {
                    DeleteFileW(jpg.c_str());
                }
            }
            res.status = Status::Ok;
            res.filePath = path;
            logger::InfoW(MOD, util::Fmt(L"captured %dx%d -> %s", w, h, util::WideToUtf8(path).c_str()));
        } else {
            DeleteFileW(path.c_str());
            res.status = Status::EncodeFailed;
            res.error = L"Не удалось сохранить скриншот (кодек).";
        }
    } while (false);

    return res;
}

} // namespace screenshot
