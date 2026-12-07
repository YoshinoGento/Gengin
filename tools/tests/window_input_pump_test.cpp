#include "base/WinApp.h"
#include <cstdio>

int main() {
    WinApp app;
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpfnWndProc=WinApp::WindowProc;
    wc.lpszClassName=L"FarmInputPumpTest";
    if (!RegisterClassW(&wc)) return 1;
    HWND window=CreateWindowW(wc.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,wc.hInstance,nullptr);
    if (!window) return 1;
    SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(&app));
    const auto post=[&](UINT msg,WPARAM key=0,LPARAM lp=0){return PostMessageW(window,msg,key,lp)!=0;};
    if (!post(WM_KEYDOWN,'W')) return 1;
    for (int i=0;i<32 && !app.WindowKeyHeld('W');++i) app.ProcessMessage();
    if (!app.WindowKeyHeld('W')) return 1;
    for (int i=0;i<24;++i) if (!post(WM_NULL)) return 1;
    if (!post(WM_KEYUP,'W')) return 1;
    int stale=0;
    while (stale<128) {
        app.ProcessMessage();
        if (!app.WindowKeyHeld('W')) break;
        ++stale;
    }
    std::printf("updates still holding W with release already queued: %d\n",stale);
    if (stale) return 1;
    if (!post(WM_KEYDOWN,'W')) return 1;
    app.ProcessMessage();
    if (!app.WindowKeyHeld('W')) return 1;
    for (int i=0;i<24;++i) if (!post(WM_NULL)) return 1;
    if (!post(WM_KEYUP,'W') || !post(WM_KEYDOWN,'D')) return 1;
    app.ProcessMessage();
    if (app.WindowKeyHeld('W') || !app.WindowKeyHeld('D')) return 1;
    if (!post(WM_KEYUP,'D')) return 1;
    app.ProcessMessage();
    if (app.WindowKeyHeld('D')) return 1;
    if (!post(WM_KEYDOWN,'T') || !post(WM_KEYUP,'T') ||
        !post(WM_LBUTTONDOWN,0,MAKELPARAM(12,14)) || !post(WM_LBUTTONUP,0,MAKELPARAM(20,22))) return 1;
    app.ProcessMessage();
    auto click=app.ReadLeftDrag();
    if (!app.WindowKeyPressed('T') || app.WindowKeyHeld('T') || !click.began || !click.ended ||
        click.down || click.press.x!=12 || click.release.y!=22) return 1;
    app.ProcessMessage();
    if (app.WindowKeyPressed('T') || app.ReadLeftDrag().began || app.ReadLeftDrag().ended) return 1;
    if (!post(WM_KEYDOWN,'W') || !post(WM_SYSKEYUP,'W')) return 1;
    app.ProcessMessage();
    if (app.WindowKeyHeld('W')) return 1;
    if (!post(WM_KEYDOWN,'W') || !post(WM_KILLFOCUS) || !post(WM_KEYDOWN,'W',1L<<30)) return 1;
    app.ProcessMessage();
    if (app.WindowKeyHeld('W') || app.WindowKeyPressed('W')) return 1;
    DestroyWindow(window);
    return app.ProcessMessage() ? 0 : 1;
}
