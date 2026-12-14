// Core Guard - Developer: Radwan Almsora
#ifndef UNICODE
#define UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>
#include <algorithm>
using Microsoft::WRL::ComPtr;

enum Screen { MENU, LEVELS, PLAY, PAUSE, WIN, LOSE, PRIVACY, ABOUT };
struct Enemy { float a, d, v; bool fast, passed, dead; };
struct Particle { float x, y, vx, vy, life; UINT32 c; };
struct Button { D2D1_RECT_F r; int id; };
const float PI = 3.14159265f, CENTER_X = 640, CENTER_Y = 380, SHIELD = 95;
const int LEVEL_COUNT = 12;

HWND hwnd;
ComPtr<ID3D11Device> d3d;
ComPtr<IDXGISwapChain1> swapChain;
ComPtr<ID2D1DeviceContext> dc;
ComPtr<ID2D1SolidColorBrush> brush;
ComPtr<IDWriteTextFormat> fontBig, fontMid, fontSmall;

Screen screen = MENU;
std::vector<Enemy> enemies;
std::vector<Particle> parts;
std::vector<Button> buttons;
int level = 1, unlocked = 1, hp = 5, spawned = 0, total = 0, blocked = 0, score = 0;
float shieldAngle = -PI / 2, spawnTimer = 0, clockT = 0, mx = 0, my = 0, viewScale = 1, ox = 0, oy = 0;

std::wstring SavePath() {
    wchar_t p[MAX_PATH] = L".";
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, p);
    std::wstring dir = std::wstring(p) + L"\\CoreGuard";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\save.dat";
}
void Save(bool write) {
    HANDLE f = CreateFileW(SavePath().c_str(), write ? GENERIC_WRITE : GENERIC_READ, 0, nullptr,
                           write ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD n = 0; int v = unlocked;
    if (write) WriteFile(f, &v, sizeof v, &n, nullptr);
    else if (ReadFile(f, &v, sizeof v, &n, nullptr) && n == sizeof v) unlocked = std::max(1, std::min(v, LEVEL_COUNT));
    CloseHandle(f);
}

bool CreateTarget() {
    ComPtr<IDXGISurface> surface;
    ComPtr<ID2D1Bitmap1> bmp;
    if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&surface)))) return false;
    auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96);
    if (FAILED(dc->CreateBitmapFromDxgiSurface(surface.Get(), &props, &bmp))) return false;
    dc->SetTarget(bmp.Get());
    return true;
}
bool InitGraphics() {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr);
    if (FAILED(hr)) hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr);
    if (FAILED(hr)) return false;
    ComPtr<IDXGIDevice> dxgi; ComPtr<IDXGIAdapter> adapter; ComPtr<IDXGIFactory2> factory;
    if (FAILED(d3d.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) || FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) return false;
    DXGI_SWAP_CHAIN_DESC1 sd = {};
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM; sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if (FAILED(factory->CreateSwapChainForHwnd(d3d.Get(), hwnd, &sd, nullptr, nullptr, &swapChain))) return false;
    ComPtr<ID2D1Factory1> d2f; ComPtr<ID2D1Device> d2d;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr, (void**)d2f.GetAddressOf()))) return false;
    if (FAILED(d2f->CreateDevice(dxgi.Get(), &d2d)) || FAILED(d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc))) return false;
    if (FAILED(dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1), &brush))) return false;
    ComPtr<IDWriteFactory> dw;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)dw.GetAddressOf()))) return false;
    auto make = [&](float size, ComPtr<IDWriteTextFormat>& f) {
        dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                             DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
        if (f) { f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); }
    };
    make(68, fontBig); make(28, fontMid); make(19, fontSmall);
    return fontBig && fontMid && fontSmall && CreateTarget();
}

void Color(UINT32 c, float a = 1) { brush->SetColor(D2D1::ColorF(c, a)); }
void Disc(float x, float y, float r, UINT32 c, float a = 1) { Color(c, a); dc->FillEllipse(D2D1::Ellipse({x, y}, r, r), brush.Get()); }
void Ring(float x, float y, float r, UINT32 c, float w, float a = 1) { Color(c, a); dc->DrawEllipse(D2D1::Ellipse({x, y}, r, r), brush.Get(), w); }
void Text(const std::wstring& s, float y, IDWriteTextFormat* f, UINT32 c, float x = 640, float w = 1100, float h = 90) {
    Color(c);
    dc->DrawText(s.c_str(), (UINT32)s.size(), f, D2D1::RectF(x - w / 2, y - h / 2, x + w / 2, y + h / 2), brush.Get());
}
void Btn(int id, const std::wstring& label, float x, float y, float w = 280, bool on = true) {
    D2D1_RECT_F r = D2D1::RectF(x - w / 2, y - 27, x + w / 2, y + 27);
    bool hot = on && mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom;
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, 14, 14);
    Color(hot ? 0x12B8D6 : 0x14213D); dc->FillRoundedRectangle(rr, brush.Get());
    Color(on ? 0x22D3EE : 0x334155); dc->DrawRoundedRectangle(rr, brush.Get(), 2);
    Text(label, y, fontMid.Get(), on ? 0xFFFFFF : 0x64748B, x, w, 54);
    if (on) buttons.push_back({r, id});
}

void Start(int n) {
    level = n; hp = 5; spawned = blocked = 0; total = 10 + n * 4; spawnTimer = 1;
    enemies.clear(); parts.clear(); shieldAngle = -PI / 2; screen = PLAY;
}
void Burst(float x, float y, UINT32 c) {
    for (int i = 0; i < 16; i++) {
        float a = (rand() % 628) / 100.f, v = 60.f + rand() % 180;
        parts.push_back({x, y, cosf(a) * v, sinf(a) * v, .6f, c});
    }
}
float HalfArc() { return .70f - level * .025f; }

void Update(float dt) {
    clockT += dt;
    if (screen != PLAY) return;
    if (GetAsyncKeyState(VK_LEFT) < 0 || GetAsyncKeyState('A') < 0) shieldAngle -= 4.5f * dt;
    if (GetAsyncKeyState(VK_RIGHT) < 0 || GetAsyncKeyState('D') < 0) shieldAngle += 4.5f * dt;
    spawnTimer -= dt;
    if (spawned < total && spawnTimer <= 0) {
        bool fast = level >= 3 && rand() % 100 < level * 4;
        float v = (105.f + level * 14) * (fast ? 1.45f : 1.f);
        enemies.push_back({(rand() % 628) / 100.f, 430.f, v, fast, false, false});
        spawned++;
        spawnTimer = std::max(.42f, 1.35f - level * .08f);
    }
    for (auto& e : enemies) {
        e.d -= e.v * dt;
        float x = CENTER_X + cosf(e.a) * e.d, y = CENTER_Y + sinf(e.a) * e.d;
        if (!e.passed && e.d <= SHIELD + 12) {
            e.passed = true;
            float diff = atan2f(sinf(e.a - shieldAngle), cosf(e.a - shieldAngle));
            if (fabsf(diff) <= HalfArc() + .08f) { e.dead = true; blocked++; score += e.fast ? 20 : 10; Burst(x, y, 0x22D3EE); }
        }
        if (!e.dead && e.d <= 50) { e.dead = true; hp--; Burst(x, y, 0xF43F5E); }
    }
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& e) { return e.dead; }), enemies.end());
    for (auto& p : parts) { p.x += p.vx * dt; p.y += p.vy * dt; p.life -= dt; }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& p) { return p.life <= 0; }), parts.end());
    if (hp <= 0) screen = LOSE;
    else if (spawned == total && enemies.empty()) {
        screen = WIN;
        if (level < LEVEL_COUNT && level + 1 > unlocked) { unlocked = level + 1; Save(true); }
    }
}

void Logo(float x, float y, float s) {
    for (int i = 0; i < 6; i++) {
        float a = i * PI / 3 - PI / 2, b = a + PI / 3;
        Color(0x22D3EE);
        dc->DrawLine({x + cosf(a) * s, y + sinf(a) * s}, {x + cosf(b) * s, y + sinf(b) * s}, brush.Get(), s * .09f);
    }
    Disc(x, y, s * .55f, 0xF59E0B, .2f); Disc(x, y, s * .35f, 0xFBBF24); Disc(x, y, s * .16f, 0xFFF7D6);
}

void DrawGame() {
    Ring(CENTER_X, CENTER_Y, SHIELD, 0x1E3A5F, 2);
    Ring(CENTER_X, CENTER_Y, 230, 0x15233F, 1);
    float pulse = 1 + .05f * sinf(clockT * 4);
    Disc(CENTER_X, CENTER_Y, 58 * pulse, 0xF59E0B, .15f); Disc(CENTER_X, CENTER_Y, 38 * pulse, 0xFBBF24); Disc(CENTER_X, CENTER_Y, 17, 0xFFF7D6);
    float h = HalfArc();
    for (int i = 0; i < 24; i++) {
        float a = shieldAngle - h + i * h / 12, b = a + h / 12;
        Color(0x22D3EE);
        dc->DrawLine({CENTER_X + cosf(a) * SHIELD, CENTER_Y + sinf(a) * SHIELD}, {CENTER_X + cosf(b) * SHIELD, CENTER_Y + sinf(b) * SHIELD}, brush.Get(), 10);
    }
    for (auto& e : enemies) {
        float x = CENTER_X + cosf(e.a) * e.d, y = CENTER_Y + sinf(e.a) * e.d;
        UINT32 c = e.fast ? 0xC084FC : 0xF43F5E;
        Disc(x, y, 19, c, .25f); Disc(x, y, e.fast ? 9.f : 12.f, c);
    }
    for (auto& p : parts) Disc(p.x, p.y, 3, p.c, p.life / .6f);
    Text(L"LEVEL " + std::to_wstring(level), 36, fontMid.Get(), 0xFFFFFF, 130, 240);
    Text(L"BLOCKED " + std::to_wstring(blocked) + L"   LEFT " + std::to_wstring(total - spawned + (int)enemies.size()), 36, fontSmall.Get(), 0x94A3B8);
    Text(L"SCORE " + std::to_wstring(score), 36, fontMid.Get(), 0xFFFFFF, 1130, 260);
    for (int i = 0; i < 5; i++) Disc(72.f + i * 28, 74, 9, i < hp ? 0xFBBF24 : 0x334155);
}

void Draw() {
    buttons.clear();
    RECT rc; GetClientRect(hwnd, &rc);
    viewScale = std::min(rc.right / 1280.f, rc.bottom / 720.f);
    ox = (rc.right - 1280 * viewScale) / 2; oy = (rc.bottom - 720 * viewScale) / 2;
    dc->BeginDraw();
    dc->SetTransform(D2D1::Matrix3x2F::Identity());
    dc->Clear(D2D1::ColorF(0x070B17));
    dc->SetTransform(D2D1::Matrix3x2F::Scale(viewScale, viewScale) * D2D1::Matrix3x2F::Translation(ox, oy));
    for (int i = 0; i < 90; i++) Disc((float)((i * 193) % 1280), (float)((i * 97) % 720), 1.4f, 0x94A3B8, .25f + .2f * sinf(clockT + i));
    switch (screen) {
    case MENU:
        Logo(640, 130, 72);
        Text(L"CORE GUARD", 260, fontBig.Get(), 0xFFFFFF);
        Text(L"Defend the core. Block every threat.", 318, fontSmall.Get(), 0x94A3B8);
        Btn(1, L"PLAY", 640, 385); Btn(2, L"LEVELS", 640, 450); Btn(3, L"PRIVACY POLICY", 640, 515);
        Btn(4, L"ABOUT", 640, 580); Btn(5, L"EXIT", 640, 645);
        break;
    case LEVELS:
        Text(L"SELECT LEVEL", 130, fontBig.Get(), 0xFFFFFF);
        for (int i = 0; i < LEVEL_COUNT; i++)
            Btn(100 + i, i < unlocked ? std::to_wstring(i + 1) : L"LOCKED", 370.f + (i % 4) * 180, 270.f + (i / 4) * 100, 150, i < unlocked);
        Btn(9, L"BACK", 640, 620);
        break;
    case PLAY: DrawGame(); break;
    case PAUSE:
        Text(L"PAUSED", 220, fontBig.Get(), 0xFFFFFF);
        Btn(6, L"RESUME", 640, 340); Btn(7, L"RESTART", 640, 410); Btn(9, L"MAIN MENU", 640, 480);
        break;
    case WIN: case LOSE:
        Text(screen == LOSE ? L"CORE DESTROYED" : level == LEVEL_COUNT ? L"ALL LEVELS CLEARED!" : L"LEVEL COMPLETE", 220, fontBig.Get(), screen == WIN ? 0x22D3EE : 0xF43F5E);
        Text(L"Score " + std::to_wstring(score), 300, fontMid.Get(), 0xFFFFFF);
        if (screen == WIN && level < LEVEL_COUNT) Btn(8, L"NEXT LEVEL", 640, 390);
        else Btn(7, L"PLAY AGAIN", 640, 390);
        Btn(9, L"MAIN MENU", 640, 460);
        break;
    case PRIVACY:
        Text(L"PRIVACY POLICY", 120, fontBig.Get(), 0xFFFFFF);
        Text(L"Core Guard works fully offline.\n\nWe do not collect, transmit, sell or share any personal data.\nThe game has no ads, analytics, accounts or network features.\n\nOnly your level progress is saved, locally on this device:\n%LOCALAPPDATA%\\CoreGuard\\save.dat\nDelete that file to reset your progress.\n\nDeveloper: Radwan Almsora", 370, fontSmall.Get(), 0xCBD5E1, 640, 900, 400);
        Btn(9, L"BACK", 640, 640);
        break;
    case ABOUT:
        Logo(640, 180, 80);
        Text(L"CORE GUARD  v1.0", 320, fontMid.Get(), 0xFFFFFF);
        Text(L"Developed by Radwan Almsora", 370, fontMid.Get(), 0x22D3EE);
        Text(L"Mouse or A/D / arrow keys: rotate shield\nEsc: pause    F11: fullscreen", 460, fontSmall.Get(), 0x94A3B8);
        Btn(9, L"BACK", 640, 620);
        break;
    }
    dc->EndDraw();
}

void Click() {
    for (auto& b : buttons) {
        if (mx < b.r.left || mx > b.r.right || my < b.r.top || my > b.r.bottom) continue;
        int id = b.id;
        if (id >= 100) { score = 0; Start(id - 99); }
        else if (id == 1) { score = 0; Start(unlocked); }
        else if (id == 2) screen = LEVELS;
        else if (id == 3) screen = PRIVACY;
        else if (id == 4) screen = ABOUT;
        else if (id == 5) DestroyWindow(hwnd);
        else if (id == 6) screen = PLAY;
        else if (id == 7) { score = 0; Start(level); }
        else if (id == 8) Start(level + 1);
        else if (id == 9) screen = MENU;
        buttons.clear();
        return;
    }
}
void ToggleFullscreen() {
    static WINDOWPLACEMENT prev = {sizeof(WINDOWPLACEMENT)};
    DWORD style = GetWindowLongW(hwnd, GWL_STYLE);
    if (style & WS_OVERLAPPEDWINDOW) {
        MONITORINFO mi = {sizeof(mi)};
        GetWindowPlacement(hwnd, &prev);
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi);
        SetWindowLongW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED);
    } else {
        SetWindowLongW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &prev);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SIZE:
        if (swapChain && w != SIZE_MINIMIZED) {
            dc->SetTarget(nullptr);
            swapChain->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, 0);
            CreateTarget();
        }
        return 0;
    case WM_MOUSEMOVE:
        mx = (GET_X_LPARAM(l) - ox) / viewScale; my = (GET_Y_LPARAM(l) - oy) / viewScale;
        if (screen == PLAY) shieldAngle = atan2f(my - CENTER_Y, mx - CENTER_X);
        return 0;
    case WM_LBUTTONDOWN: Click(); return 0;
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) screen = screen == PLAY ? PAUSE : screen == PAUSE ? PLAY : MENU;
        if (w == VK_F11) ToggleFullscreen();
        return 0;
    case WM_KILLFOCUS: if (screen == PLAY) screen = PAUSE; return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    srand((unsigned)time(nullptr));
    Save(false);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = Proc; wc.hInstance = inst; wc.lpszClassName = L"CoreGuard";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassW(&wc);
    RECT r = {0, 0, 1280, 720}; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    hwnd = CreateWindowW(L"CoreGuard", L"Core Guard", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                         r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    if (!hwnd || !InitGraphics()) { MessageBoxW(nullptr, L"DirectX 11 initialization failed.", L"Core Guard", MB_ICONERROR); return 1; }
    ShowWindow(hwnd, show);
    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&last);
    MSG msg = {};
    while (msg.message != WM_QUIT) {
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); continue; }
        QueryPerformanceCounter(&now);
        float dt = std::min(.033f, float(now.QuadPart - last.QuadPart) / freq.QuadPart);
        last = now;
        if (IsIconic(hwnd)) { Sleep(50); continue; }
        Update(dt); Draw();
        HRESULT hr = swapChain->Present(1, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            brush.Reset(); dc.Reset(); swapChain.Reset(); d3d.Reset();
            if (!InitGraphics()) break;
        } else if (hr == DXGI_STATUS_OCCLUDED) Sleep(50);
    }
    return 0;
}
