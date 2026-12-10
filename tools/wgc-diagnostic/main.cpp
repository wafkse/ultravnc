// SPDX-License-Identifier: GPL-3.0-or-later
// Local diagnostic: capture only this program's visible synthetic test window.
// No desktop capture, display-affinity changes, or VNC integration.
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <chrono>
#include <iostream>

using namespace winrt;
using namespace Windows::Graphics::Capture;
using namespace Windows::Graphics::DirectX;
using namespace Windows::Graphics::DirectX::Direct3D11;

namespace {
constexpr wchar_t windowClass[] = L"UltraVNC.WgcDiagnostic";
LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        RECT rect{};
        GetClientRect(window, &rect);
        FillRect(dc, &rect, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));
        DrawTextW(dc, L"WGC diagnostic: local test window", -1, &rect,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        EndPaint(window, &ps);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

struct Apartment {
    Apartment() { init_apartment(apartment_type::multi_threaded); }
    ~Apartment() { uninit_apartment(); }
};

struct TestWindow {
    HWND handle{};
    ~TestWindow() { if (handle && IsWindow(handle)) DestroyWindow(handle); }
};

int run()
{
    Apartment apartment;
    if (!GraphicsCaptureSession::IsSupported()) {
        std::cerr << "WGC is unavailable in this Windows session.\n";
        return 2;
    }
    const auto instance = GetModuleHandleW(nullptr);
    WNDCLASSW cls{};
    cls.hInstance = instance;
    cls.lpszClassName = windowClass;
    cls.lpfnWndProc = windowProc;
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&cls)) throw_last_error();
    TestWindow window{CreateWindowExW(0, windowClass, L"UltraVNC WGC diagnostic",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT,
        560, 240, nullptr, nullptr, instance, nullptr)};
    if (!window.handle) throw_last_error();
    ShowWindow(window.handle, SW_SHOWNORMAL);
    UpdateWindow(window.handle);

    com_ptr<ID3D11Device> d3d;
    check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
        d3d.put(), nullptr, nullptr));
    auto dxgi = d3d.as<IDXGIDevice>();
    com_ptr<::IInspectable> inspectable;
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgi.get(), inspectable.put()));
    auto device = inspectable.as<IDirect3DDevice>();
    auto interop = get_activation_factory<GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    GraphicsCaptureItem item{nullptr};
    check_hresult(interop->CreateForWindow(window.handle, guid_of<IGraphicsCaptureItem>(),
        put_abi(item)));
    const auto size = item.Size();
    if (size.Width <= 0 || size.Height <= 0) {
        std::cerr << "Invalid test window size.\n";
        return 3;
    }
    auto pool = Direct3D11CaptureFramePool::CreateFreeThreaded(device,
        DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, size);
    auto session = pool.CreateCaptureSession(item);
    // Keep the operating system's standard capture indication.
    session.StartCapture();
    bool success = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (IsWindow(window.handle) && std::chrono::steady_clock::now() < deadline) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        auto frame = pool.TryGetNextFrame();
        if (frame) {
            const auto actual = frame.ContentSize();
            success = actual.Width > 0 && actual.Height > 0 && bool(frame.Surface());
            std::cout << "WGC frame: " << actual.Width << " x " << actual.Height << '\n';
            frame.Close();
            if (success) break;
        }
        Sleep(15);
    }
    session.Close();
    pool.Close();
    if (!success) {
        std::cerr << "No valid frame received within the test interval.\n";
        return 4;
    }
    std::cout << "PASS: WGC returned a surface for the local test window.\n";
    return 0;
}
} // namespace

int main()
{
    try {
        return run();
    } catch (const winrt::hresult_error& e) {
        std::wcerr << L"WGC diagnostic failed: " << e.message().c_str() << L" (0x"
                   << std::hex << static_cast<unsigned long>(e.code().value) << L")\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
