#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>
#include <atomic>
#include <cstdio>
#include <vector>
#include <string>
#include <shobjidl.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "ole32.lib")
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
    if (argc == 2 && std::string(argv[1]) != "border") {
        for (auto c : {L"KuroCatOverlayWindowClass", L"KuroCatChromeOverlayWindowClass"}) if (HWND h = FindWindowW(c, 0)) capture(argv[1], h, 0);
        return 0;
    }
    WNDCLASSW w{}; w.lpfnWndProc = DefWindowProcW; w.lpszClassName = L"WgcProbe"; w.hInstance = GetModuleHandleW(0); RegisterClassW(&w);
    if (std::string(argv[1]) == "border") {
        // Captures one window with the border left on, then looks for border pixels on the desktop and in the frame.
        const DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT;
        struct { const char* n; int x, y; DWORD top; } t[] = { {"on screen", 300, 300, WS_EX_TOPMOST}, {"off screen left", -3000, 300, 0}, {"off screen, 1 px inside", -199, 300, 0}, {"far off screen", -20000, -20000, 0} };
        for (auto& x : t) for (bool wanted : {true, false}) {
            HWND own = CreateWindowExW(0, L"STATIC", 0, WS_POPUP, 0, 0, 0, 0, 0, 0, w.hInstance, 0);
            HWND h = CreateWindowExW(ex | x.top, L"WgcProbe", L"probe", WS_POPUP, x.x, x.y, 200, 200, own, 0, w.hInstance, 0);
            ulw(h, 0); ShowWindow(h, SW_SHOWNOACTIVATE); pump(400);
            auto yellow = [] { int W = GetSystemMetrics(SM_CXSCREEN), H = GetSystemMetrics(SM_CYSCREEN), n = 0; HDC s = GetDC(0), m = CreateCompatibleDC(s);
                BITMAPINFO b{{sizeof(BITMAPINFOHEADER), W, -H, 1, 32}}; DWORD* p; HBITMAP bm = CreateDIBSection(s, &b, 0, (void**)&p, 0, 0); SelectObject(m, bm); BitBlt(m, 0, 0, W, H, s, 0, 0, SRCCOPY | CAPTUREBLT); GdiFlush();
                for (int i = 0; i < W * H; i++) { int r = p[i] >> 16 & 255, g = p[i] >> 8 & 255, c = p[i] & 255; n += r > 200 && g > 130 && g < 230 && c < 110; } DeleteDC(m); DeleteObject(bm); ReleaseDC(0, s); return n; };
            int before = yellow();
            try {
                auto f = winrt::get_activation_factory<C::GraphicsCaptureItem, IGraphicsCaptureItemInterop>(); C::GraphicsCaptureItem item{nullptr};
                HRESULT hr = f->CreateForWindow(h, winrt::guid_of<C::GraphicsCaptureItem>(), winrt::put_abi(item));
                if (FAILED(hr)) { printf("%s: refused %08lx\n", x.n, hr); DestroyWindow(h); continue; }
                auto pool = C::Direct3D11CaptureFramePool::Create(rt, D::DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, item.Size()); auto s = pool.CreateCaptureSession(item);
                if (!wanted) { C::GraphicsCaptureAccess::RequestAccessAsync(C::GraphicsCaptureAccessKind::Borderless); pump(500); s.IsBorderRequired(false); }
                s.StartCapture(); int n = 0, yel = 0, clear = 0; UINT fw = 0, fh = 0;
                for (int i = 0; i < 40; i++) { ulw(h, i); pump(40); while (auto fr = pool.TryGetNextFrame()) { n++; winrt::com_ptr<ID3D11Texture2D> tx, st;
                    fr.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>()->GetInterface(IID_PPV_ARGS(tx.put())); D3D11_TEXTURE2D_DESC d; tx->GetDesc(&d); fw = d.Width; fh = d.Height;
                    d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0; dev->CreateTexture2D(&d, 0, st.put()); ctx->CopyResource(st.get(), tx.get()); D3D11_MAPPED_SUBRESOURCE m;
                    if (SUCCEEDED(ctx->Map(st.get(), 0, D3D11_MAP_READ, 0, &m))) { yel = clear = 0; for (UINT y = 0; y < fh; y++) for (UINT q = 0; q < fw; q++) { DWORD p = ((DWORD*)((BYTE*)m.pData + y * m.RowPitch))[q]; clear += !(p >> 24); yel += (p >> 16 & 255) > 200 && (p >> 8 & 255) > 130 && (p & 255) < 110; } ctx->Unmap(st.get(), 0); } } }
                printf("%s, border %s: frames %d %ux%u clear %d%% yellow in frame %d; yellow on the desktop %d -> %d\n", x.n, wanted ? "left on" : "turned off", n, fw, fh, fw ? clear * 100 / int(fw * fh) : 0, yel, before, yellow());
                s.Close(); pool.Close();
            } catch (winrt::hresult_error const& e) { printf("%s: error %08x\n", x.n, (unsigned)e.code().value); }
            DestroyWindow(h); DestroyWindow(own); pump(300);
        }
        return 0;
    }
    // hold: one window in the given style until killed. argv: hold <name>
    const DWORD base = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST, NA = WS_EX_NOACTIVATE, AW = WS_EX_APPWINDOW;
    std::string n = argv[2]; bool owned = n != "na-app" && n != "na-app-deltab" && n != "bare";
    HWND own = owned ? CreateWindowExW(0, L"STATIC", 0, WS_POPUP, 0, 0, 0, 0, 0, 0, w.hInstance, 0) : 0;
    static bool handOver = n == "owner-handover"; static UINT tab = RegisterWindowMessageW(L"TaskbarButtonCreated"); static bool del = n == "na-app-deltab";
    WNDCLASSW q = w; q.lpszClassName = L"WgcHold"; q.lpfnWndProc = [](HWND h, UINT m, WPARAM a, LPARAM b) -> LRESULT {
        if (m == tab && del) { winrt::com_ptr<ITaskbarList> t; CoCreateInstance(CLSID_TaskbarList, 0, CLSCTX_ALL, IID_PPV_ARGS(t.put())); t->HrInit(); t->DeleteTab(h); puts("   deleted the taskbar button"); }
        if (m == WM_ACTIVATE && LOWORD(a) != WA_INACTIVE && handOver) PostMessageW(h, WM_APP, 0, 0);
        if (m == WM_APP) for (HWND x = GetWindow(h, GW_HWNDNEXT); x; x = GetWindow(x, GW_HWNDNEXT)) {
            DWORD cl = 0; DwmGetWindowAttribute(x, DWMWA_CLOAKED, &cl, 4);
            if (IsWindowVisible(x) && IsWindowEnabled(x) && !IsIconic(x) && !cl && !(GetWindowLongPtrW(x, GWL_EXSTYLE) & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW))) { SetForegroundWindow(x); break; } }
        return DefWindowProcW(h, m, a, b); }; RegisterClassW(&q);
    HWND h = CreateWindowExW(base | (n.rfind("na-app", 0) == 0 ? NA | AW : 0), L"WgcHold", L"HeldCat", WS_POPUP, 600, 300, 200, 200, own, 0, w.hInstance, 0);
    ulw(h, 0); ShowWindow(h, SW_SHOWNOACTIVATE); pump(500);
    capture(n.c_str(), h, [](HWND h, int i) { ulw(h, i); LONG_PTR e = GetWindowLongPtrW(h, GWL_EXSTYLE);
        if (i == 7) SetWindowLongPtrW(h, GWL_EXSTYLE, (e | WS_EX_NOACTIVATE) & ~WS_EX_TRANSPARENT);
        if (i == 14 && !(e & WS_EX_APPWINDOW)) SetWindowLongPtrW(h, GWL_EXSTYLE, (e & ~WS_EX_NOACTIVATE) | WS_EX_TRANSPARENT); });
    puts("ready"); for (;;) pump(1000);
}
