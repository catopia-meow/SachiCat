#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>
#include <atomic>
#include <cstdio>
#include <vector>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "windowsapp.lib")
namespace C = winrt::Windows::Graphics::Capture;
namespace D = winrt::Windows::Graphics::DirectX;
winrt::com_ptr<ID3D11Device> dev; winrt::com_ptr<ID3D11DeviceContext> ctx; D::Direct3D11::IDirect3DDevice rt{nullptr};
void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); Sleep(5); } }
void capture(const char* tag, HWND h, void (*paint)(HWND, int)) {
    RECT r{}, c{}, f{}; GetWindowRect(h, &r); GetClientRect(h, &c); DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &f, sizeof f);
    DWORD cloaked = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, 4);
    printf("%s: visible %d cloaked %lu ex %08lx rect %ld,%ld %ldx%ld client %ldx%ld frame %ld,%ld %ldx%ld\n", tag, IsWindowVisible(h), cloaked, (DWORD)GetWindowLongPtrW(h, GWL_EXSTYLE),
        r.left, r.top, r.right-r.left, r.bottom-r.top, c.right, c.bottom, f.left, f.top, f.right-f.left, f.bottom-f.top);
    try {
        auto factory = winrt::get_activation_factory<C::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
        C::GraphicsCaptureItem item{nullptr};
        HRESULT hr = factory->CreateForWindow(h, winrt::guid_of<C::GraphicsCaptureItem>(), winrt::put_abi(item));
        if (FAILED(hr)) { printf("   CreateForWindow failed %08lx\n", hr); return; }
        auto pool = C::Direct3D11CaptureFramePool::Create(rt, D::DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, item.Size());
        auto s = pool.CreateCaptureSession(item); s.StartCapture();
        int n = 0; D3D11_TEXTURE2D_DESC d{}; int clear = 0, black = 0, green = 0, partial = 0, total = 0; auto size = item.Size();
        for (int i = 0; i < 20; i++) {
            if (paint) paint(h, i); pump(50);
            while (auto fr = pool.TryGetNextFrame()) {
                n++; winrt::com_ptr<ID3D11Texture2D> t;
                fr.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>()->GetInterface(IID_PPV_ARGS(t.put()));
                t->GetDesc(&d); auto q = d; q.Usage = D3D11_USAGE_STAGING; q.BindFlags = 0; q.CPUAccessFlags = D3D11_CPU_ACCESS_READ; q.MiscFlags = 0;
                winrt::com_ptr<ID3D11Texture2D> st; if (FAILED(dev->CreateTexture2D(&q, 0, st.put()))) continue; ctx->CopyResource(st.get(), t.get());
                D3D11_MAPPED_SUBRESOURCE m; if (FAILED(ctx->Map(st.get(), 0, D3D11_MAP_READ, 0, &m))) continue;
                clear = black = green = partial = total = 0;
                for (UINT y = 0; y < d.Height; y++) for (UINT x = 0; x < d.Width; x++) { DWORD p = ((DWORD*)((BYTE*)m.pData + y*m.RowPitch))[x]; total++; DWORD a = p >> 24; clear += a == 0; black += p == 0xff000000; green += p == 0xff00ff00; partial += a && a < 255; }
                ctx->Unmap(st.get(), 0);
            }
        }
        printf("   item %dx%d frames %d texture %ux%u", size.Width, size.Height, n, d.Width, d.Height);
        if (total) printf(" clear %d%% opaque-black %d%% green %d%% part-clear %d%%", clear*100/total, black*100/total, green*100/total, partial*100/total);
        puts(""); s.Close(); pool.Close();
    } catch (winrt::hresult_error const& e) { printf("   error %08x %ls\n", (unsigned)e.code().value, e.message().c_str()); }
}
void ulw(HWND h, int i) {
    HDC s = GetDC(0), m = CreateCompatibleDC(s); BITMAPINFO b{{sizeof(BITMAPINFOHEADER), 200, -200, 1, 32}}; DWORD* p; HBITMAP bm = CreateDIBSection(s, &b, 0, (void**)&p, 0, 0); auto o = SelectObject(m, bm);
    for (int y = 0; y < 200; y++) for (int x = 0; x < 200; x++) p[y*200+x] = (x > 50 && x < 150) ? 0xffff0000 + i : 0;
    SIZE z{200, 200}; POINT q{0, 0}; BLENDFUNCTION f{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA}; UpdateLayeredWindow(h, s, 0, &z, m, &q, 0, &f, ULW_ALPHA);
    SelectObject(m, o); DeleteObject(bm); DeleteDC(m); ReleaseDC(0, s);
}
void fill(HWND h, int i) { HDC d = GetDC(h); RECT r{0, 0, 200, 200}; HBRUSH b = CreateSolidBrush(RGB(0, 255, i)); FillRect(d, &r, b); DeleteObject(b); ReleaseDC(h, d); }
int main(int argc, char** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); winrt::init_apartment(winrt::apartment_type::single_threaded); setvbuf(stdout, 0, _IONBF, 0);
    // The frame pool made by Create needs a dispatcher queue on this thread.
    struct Opt { DWORD size; int thread, apt; } opt{sizeof(Opt), 2, 0}; void* ctl = nullptr;
    ((HRESULT(WINAPI*)(Opt, void**))GetProcAddress(LoadLibraryW(L"CoreMessaging.dll"), "CreateDispatcherQueueController"))(opt, &ctl);
    if (FAILED(D3D11CreateDevice(0, D3D_DRIVER_TYPE_WARP, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, 0, 0, D3D11_SDK_VERSION, dev.put(), 0, ctx.put()))) return puts("no D3D"), 1;
    winrt::com_ptr<::IInspectable> in; CreateDirect3D11DeviceFromDXGIDevice(dev.as<IDXGIDevice>().get(), in.put()); rt = in.as<D::Direct3D11::IDirect3DDevice>();
    if (argc > 1) {
        for (auto c : {L"KuroCatOverlayWindowClass", L"KuroCatChromeOverlayWindowClass"}) if (HWND h = FindWindowW(c, 0)) capture(argv[1], h, 0);
        return 0;
    }
    WNDCLASSW w{}; w.lpfnWndProc = DefWindowProcW; w.lpszClassName = L"WgcProbe"; w.hInstance = GetModuleHandleW(0); RegisterClassW(&w);
    WNDCLASSW o{}; o.lpfnWndProc = DefWindowProcW; o.lpszClassName = L"WgcOwner"; o.hInstance = w.hInstance; RegisterClassW(&o);
    static UINT hook = RegisterWindowMessageW(L"SHELLHOOK"); static std::vector<std::pair<int, HWND>> seen;
    WNDCLASSW k{}; k.lpszClassName = L"WgcShell"; k.hInstance = w.hInstance;
    k.lpfnWndProc = [](HWND h, UINT m, WPARAM a, LPARAM b) -> LRESULT { if (m == hook) seen.push_back({(int)a & 0x7fff, (HWND)b}); return DefWindowProcW(h, m, a, b); }; RegisterClassW(&k);
    HWND shell = CreateWindowExW(0, L"WgcShell", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, w.hInstance, 0); RegisterShellHookWindow(shell);
    const DWORD base = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST, NA = WS_EX_NOACTIVATE, AW = WS_EX_APPWINDOW, TW = WS_EX_TOOLWINDOW;
    struct { const char* n; DWORD ex; int owner; DWORD ownerEx; } v[] = { {"base", base, 0, 0}, {"base+owner", base, 1, 0}, {"base+tool owner", base, 1, TW},
        {"NA", base | NA, 0, 0}, {"NA+owner", base | NA, 1, 0}, {"NA+tool owner", base | NA, 1, TW}, {"NA+APP", base | NA | AW, 0, 0}, {"NA+APP+owner", base | NA | AW, 1, 0}, {"tool", base | TW, 0, 0}, {"tool+NA", base | TW | NA, 0, 0}, {"tool+APP", base | TW | AW, 0, 0} };
    for (auto& x : v) {
        HWND own = x.owner ? CreateWindowExW(x.ownerEx, L"WgcOwner", L"owner", WS_POPUP, 0, 0, 0, 0, 0, 0, w.hInstance, 0) : 0;
        HWND h = CreateWindowExW(x.ex, L"WgcProbe", L"probe", WS_POPUP, 100, 100, 200, 200, own, 0, w.hInstance, 0);
        seen.clear(); ulw(h, 0); ShowWindow(h, SW_SHOWNOACTIVATE); pump(600);
        bool taskbar = false; for (auto& e : seen) taskbar |= e.first == HSHELL_WINDOWCREATED && e.second == h;
        capture(x.n, h, ulw);
        // Another program is in front and closes: does Windows hand the keyboard to the cat?
        STARTUPINFOW si{sizeof si}; PROCESS_INFORMATION pi{}; wchar_t cmd[] = L"charmap.exe"; CreateProcessW(0, cmd, 0, 0, 0, 0, 0, 0, &si, &pi); pump(2000);
        HWND c = FindWindowW(L"MyUniClass", 0); if (!c) c = FindWindowW(0, L"Character Map"); if (c) { SwitchToThisWindow(c, TRUE); pump(500); }
        bool wasFront = c && GetForegroundWindow() == c; if (c) PostMessageW(c, WM_CLOSE, 0, 0); pump(1000);
        printf("   taskbar button %d; front app closed (was front %d): cat got focus %d\n", taskbar, wasFront, GetForegroundWindow() == h);
        TerminateProcess(pi.hProcess, 0); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); DestroyWindow(h); if (own) DestroyWindow(own); pump(200);
    }
}
