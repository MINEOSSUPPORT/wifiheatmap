// WiFi Heatmap – native Windows (Win32/GDI) build.
// Single standalone .exe, no Qt or third-party runtime required.
// Live Wi-Fi data via `netsh wlan`, same RF model and 3-floor + saddle roof
// building as the Linux/Omarchy version.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _USE_MATH_DEFINES
#include <windows.h>
#include <windowsx.h>
#include <cwctype>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <sstream>
#include <string>
#include <vector>

static constexpr int WIDTH = 1280;
static constexpr int HEIGHT = 800;
static constexpr double BW = 10.0, BD = 10.0, FH = 2.5, ROOF_H = 2.5;
static constexpr int FLOORS = 3;

struct AP { std::wstring ssid, bssid, band; int signal = -40, channel = 0, freq = 5180; double x = 5.0, y = 5.0; int floor = 1; };
struct Sample { double x = 0, y = 0; int floor = 0, signal = -100; std::wstring ssid; };
struct Net { std::wstring ssid, bssid, auth, band; int signal = -100, channel = 0; };
struct Heat { double x, y; int floor, signal; float r, g, b; };

struct State {
    std::vector<AP> aps;
    std::vector<Sample> samples;
    std::vector<Net> nets;
    std::vector<Heat> heat;
    std::wstring curSsid, curBand, curRate, status;
    int curSignal = 0, curPct = 0, curChan = 0;
    bool connected = false, showSim = true;
    int floor = 0; // 0=Keller, 1=1.Stock, 2=Dachboden
    double yaw = 40.0, pitch = 28.0, zoom = 1.0;
    bool draggingView = false, draggingAp = false;
    int dragApIndex = -1;
    long lastMouseX = 0, lastMouseY = 0;
    bool help = false;
    RECT rect3d{20, 80, 700, 650};
    RECT rectPlan{720, 80, 980, 340};
    RECT rectNets{720, 360, 1260, 720};
} S;

static std::wstring floorName(int f) {
    if (f == 0) return L"Keller";
    if (f == 1) return L"1. Stock";
    if (f == 2) return L"Dachboden";
    return L"Etage " + std::to_wstring(f);
}

static std::wstring trim(const std::wstring &s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

static std::wstring runCmd(const wchar_t *cmd) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return L"";
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    PROCESS_INFORMATION pi{};
    std::wstring line = cmd;
    BOOL ok = CreateProcessW(nullptr, &line[0], nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(hWrite);
    if (!ok) { CloseHandle(hRead); return L""; }
    std::wstring out;
    wchar_t buf[2048];
    DWORD n = 0;
    while (ReadFile(hRead, buf, sizeof(buf) - sizeof(wchar_t), &n, nullptr) && n > 0) {
        buf[n / sizeof(wchar_t)] = 0;
        out += buf;
    }
    CloseHandle(hRead);
    WaitForSingleObject(pi.hProcess, 8000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return out;
}

static int pctToDbm(int p) { p = std::max(0, std::min(100, p)); return p / 2 - 100; }

static void scanWifi() {
    S.nets.clear();
    S.connected = false;
    S.status.clear();

    // Current connection
    const std::wstring iface = runCmd(L"netsh wlan show interfaces");
    std::wistringstream is(iface);
    std::wstring line;
    while (std::getline(is, line)) {
        const auto colon = line.find(L':');
        if (colon == std::wstring::npos) continue;
        const std::wstring key = trim(line.substr(0, colon));
        const std::wstring val = trim(line.substr(colon + 1));
        if (key == L"SSID") S.curSsid = val;
        else if (key == L"Signal") {
            size_t p = val.find(L'%');
            if (p != std::wstring::npos) S.curPct = _wtoi(val.substr(0, p).c_str());
        } else if (key == L"Channel") S.curChan = _wtoi(val.c_str());
        else if (key == L"Receive rate (Mbps)" || key == L"Receive rate") S.curRate = val;
        else if (key == L"Band") S.curBand = val;
        else if (key == L"State" && val == L"connected") S.connected = true;
    }
    if (S.connected) {
        S.curSignal = pctToDbm(S.curPct);
        if (S.curBand.empty()) S.curBand = L"WLAN";
    }

    // Nearby networks
    const std::wstring all = runCmd(L"netsh wlan show networks mode=bssid");
    std::wstring ssid, bssid, auth;
    int pct = 0, chan = 0;
    auto flush = [&]() {
        if (!ssid.empty()) {
            Net n{ssid, bssid, auth, L"", pctToDbm(pct), chan};
            S.nets.push_back(n);
        }
        ssid.clear(); bssid.clear(); auth.clear(); pct = 0; chan = 0;
    };
    std::wistringstream ns(all);
    while (std::getline(ns, line)) {
        const auto colon = line.find(L':');
        if (colon == std::wstring::npos) continue;
        const std::wstring key = trim(line.substr(0, colon));
        const std::wstring val = trim(line.substr(colon + 1));
        if (key.find(L"SSID ") == 0 && key.size() > 5) { flush(); ssid = val; }
        else if (key.find(L"BSSID ") == 0 && key.size() > 6) bssid = val;
        else if (key == L"Authentication") auth = val;
        else if (key == L"Signal") { size_t p = val.find(L'%'); if (p != std::wstring::npos) pct = _wtoi(val.substr(0, p).c_str()); }
        else if (key == L"Channel") chan = _wtoi(val.c_str());
    }
    flush();
    std::sort(S.nets.begin(), S.nets.end(), [](const Net &a, const Net &b) { return a.signal > b.signal; });
    if (S.nets.empty()) S.status = L"Keine WLAN-Netze gefunden. WLAN-Adapter aktivieren.";
}

static double pathLoss(double d, double freq, int floorsBetween) {
    d = std::max(1.0, d);
    const double fspl1m = 20.0 * std::log10(freq > 0 ? freq : 5180.0) - 27.55;
    return fspl1m + 10.0 * (3.0 - 2.0) * std::log10(d) + std::max(0, floorsBetween) * 15.0;
}

static double estimate(const AP &ap, double x, double y, int floor) {
    const double dx = x - ap.x, dy = y - ap.y, dz = (floor - ap.floor) * FH;
    const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    return 20.0 - pathLoss(dist, ap.freq, std::abs(floor - ap.floor));
}

static void heatColor(int dbm, float &r, float &g, float &b) {
    const double t = std::max(0.0, std::min(1.0, (dbm + 90.0) / 60.0));
    if (t < 0.5) { const double k = t / 0.5; r = 0.90f; g = float(0.20 + 0.70 * k); b = 0.10f; }
    else { const double k = (t - 0.5) / 0.5; r = float(0.90 - 0.70 * k); g = 0.90f; b = 0.10f; }
}

static void rebuildHeat() {
    S.heat.clear();
    for (int f = 0; f < FLOORS; ++f) {
        for (double y = 0.5; y < BD; y += 1.0) {
            for (double x = 0.5; x < BW; x += 1.0) {
                bool has = false; int best = -120;
                if (S.showSim) {
                    for (const auto &ap : S.aps) {
                        const int v = int(std::round(estimate(ap, x, y, f)));
                        if (!has || v > best) { best = v; has = true; }
                    }
                }
                double sw = 0, sv = 0; int sc = 0;
                for (const auto &s : S.samples) {
                    if (s.floor != f) continue;
                    const double dx = x - s.x, dy = y - s.y;
                    const double w = 1.0 / (dx * dx + dy * dy + 0.25);
                    sw += w; sv += w * s.signal; sc++;
                }
                if (sc > 0) {
                    const int meas = int(std::round(sv / sw));
                    best = has ? int(std::round(best * 0.35 + meas * 0.65)) : meas;
                    has = true;
                }
                if (!has) continue;
                Heat h{x, y, f, best, 0, 0, 0};
                heatColor(best, h.r, h.g, h.b);
                S.heat.push_back(h);
            }
        }
    }
}

static std::wstring sessionPath() {
    wchar_t buf[MAX_PATH];
    if (SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, buf) != S_OK) return L"session.json";
    return std::wstring(buf) + L"\\WiFiHeatmap";
}

static void saveSession() {
    const std::wstring dir = sessionPath();
    CreateDirectoryW(dir.c_str(), nullptr);
    FILE *f = _wfopen((dir + L"\\session.json").c_str(), L"w, ccs=UTF-8");
    if (!f) return;
    fwprintf(f, L"{\n  \"floor\": %d,\n  \"showSim\": %d,\n  \"aps\": [\n",
             S.floor, S.showSim ? 1 : 0);
    for (size_t i = 0; i < S.aps.size(); ++i) {
        const auto &a = S.aps[i];
        fwprintf(f, L"    {\"ssid\": \"%ls\", \"x\": %.4f, \"y\": %.4f, \"floor\": %d}%s\n",
                 a.ssid.c_str(), a.x, a.y, a.floor, i + 1 < S.aps.size() ? L"," : L"");
    }
    fwprintf(f, L"  ],\n  \"samples\": [\n");
    for (size_t i = 0; i < S.samples.size(); ++i) {
        const auto &s = S.samples[i];
        fwprintf(f, L"    {\"x\": %.4f, \"y\": %.4f, \"floor\": %d, \"signal\": %d, \"ssid\": \"%ls\"}%s\n",
                 s.x, s.y, s.floor, s.signal, s.ssid.c_str(), i + 1 < S.samples.size() ? L"," : L"");
    }
    fwprintf(f, L"  ]\n}\n");
    fclose(f);
}

static void loadSession() {
    FILE *f = _wfopen((sessionPath() + L"\\session.json").c_str(), L"r, ccs=UTF-8");
    if (!f) return;
    std::wstring txt;
    wchar_t buf[4096];
    while (fgetws(buf, 4096, f)) txt += buf;
    fclose(f);
    auto numAfter = [&](const std::wstring &key, double def) -> double {
        size_t p = txt.find(key);
        if (p == std::wstring::npos) return def;
        p = txt.find(L':', p);
        if (p == std::wstring::npos) return def;
        return _wtof(txt.substr(p + 1).c_str());
    };
    S.floor = int(numAfter(L"\"floor\"", 0));
    S.showSim = numAfter(L"\"showSim\"", 1) != 0;
    size_t apPos = txt.find(L"\"aps\"");
    if (apPos != std::wstring::npos && S.aps.size() >= 2) {
        size_t p = apPos;
        for (int i = 0; i < 2 && p != std::wstring::npos; ++i) {
            size_t xe = txt.find(L"\"x\":", p);
            if (xe == std::wstring::npos) break;
            S.aps[i].x = _wtof(txt.substr(xe + 5).c_str());
            size_t ye = txt.find(L"\"y\":", xe);
            if (ye != std::wstring::npos) S.aps[i].y = _wtof(txt.substr(ye + 5).c_str());
            size_t fe = txt.find(L"\"floor\":", xe);
            if (fe != std::wstring::npos) S.aps[i].floor = _wtoi(txt.substr(fe + 9).c_str());
            p = txt.find(L"}", fe);
        }
    }
}

static void addSample(double x, double y, int floor) {
    Sample s{x, y, floor, -100, L"WLAN"};
    if (S.connected) { s.signal = S.curSignal; s.ssid = S.curSsid; }
    else if (!S.nets.empty()) { s.signal = S.nets[0].signal; s.ssid = S.nets[0].ssid; }
    else { s.signal = -95; s.ssid = L"Kein Signal"; }
    S.samples.push_back(s);
    rebuildHeat();
    saveSession();
}

struct Pt { double x, y; };
static Pt project(double x, double y, double z, const RECT &r) {
    const double a = S.yaw * M_PI / 180.0;
    const double rx = (x - BW / 2) * std::cos(a) - (y - BD / 2) * std::sin(a);
    const double ry = (x - BW / 2) * std::sin(a) + (y - BD / 2) * std::cos(a);
    const double b = S.pitch * M_PI / 180.0;
    const double sy = z * std::cos(b) + ry * std::sin(b);
    const double span = std::max(BW, BD) * 1.5 + FLOORS * FH;
    const double scale = std::min(r.right - r.left, r.bottom - r.top) / span * S.zoom;
    return {(r.left + r.right) / 2.0 + rx * scale,
            (r.top + r.bottom) * 0.56 - sy * scale};
}
static double depthOf(double x, double y) {
    const double a = S.yaw * M_PI / 180.0;
    return (x - BW / 2) * std::sin(a) + (y - BD / 2) * std::cos(a);
}
static void poly(HDC dc, Pt a, Pt b, Pt c, Pt d, COLORREF fill, COLORREF pen, int penW = 1) {
    POINT pts[4] = {{long(a.x), long(a.y)}, {long(b.x), long(b.y)}, {long(c.x), long(c.y)}, {long(d.x), long(d.y)}};
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pn = CreatePen(PS_SOLID, penW, pen);
    HBRUSH oldBr = (HBRUSH)SelectObject(dc, br);
    HPEN oldPn = (HPEN)SelectObject(dc, pn);
    Polygon(dc, pts, 4);
    SelectObject(dc, oldBr); SelectObject(dc, oldPn);
    DeleteObject(br); DeleteObject(pn);
}
static COLORREF blend(COLORREF c, int alpha, COLORREF bg) {
    auto mix = [&](int a, int b) { return (a * alpha + b * (255 - alpha)) / 255; };
    return RGB(mix(GetRValue(c), GetRValue(bg)), mix(GetGValue(c), GetGValue(bg)), mix(GetBValue(c), GetBValue(bg)));
}
static void text(HDC dc, int x, int y, const std::wstring &s, COLORREF col, int size = 14, bool bold = false) {
    HFONT f = CreateFontW(size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HFONT old = (HFONT)SelectObject(dc, f);
    SetTextColor(dc, col);
    SetBkMode(dc, TRANSPARENT);
    TextOutW(dc, x, y, s.c_str(), int(s.size()));
    SelectObject(dc, old);
    DeleteObject(f);
}

static void paint3D(HDC dc) {
    const RECT &r = S.rect3d;
    const COLORREF bg = RGB(26, 28, 34), panel = RGB(52, 56, 66);
    const COLORREF wall = RGB(140, 155, 175), accent = RGB(122, 162, 247);
    FillRect(dc, &r, CreateSolidBrush(bg));
    Rectangle(dc, r.left, r.top, r.right, r.bottom);
    text(dc, r.left + 14, r.top + 10, L"Gebäudeabdeckung (3D)  -  Satteldach oben", RGB(235, 238, 245), 17, true);
    text(dc, r.left + 14, r.top + 34,
         std::wstring(S.showSim ? L"Modell + Messungen" : L"Nur Messungen") + L"   |   Etage: " + floorName(S.floor),
         RGB(170, 180, 200), 13);

    // floors 0..2 back to front
    for (int f = 0; f < FLOORS; ++f) {
        const double z = f * FH;
        const bool sel = (f == S.floor);
        Pt p0 = project(0, 0, z, r), p1 = project(BW, 0, z, r),
           p2 = project(BW, BD, z, r), p3 = project(0, BD, z, r);
        poly(dc, p0, p1, p2, p3, blend(sel ? RGB(80, 88, 104) : panel, sel ? 220 : 100, bg),
             sel ? accent : wall, sel ? 2 : 1);
        COLORREF wc = blend(wall, sel ? 60 : 32, bg);
        poly(dc, project(0, 0, z, r), project(BW, 0, z, r), project(BW, 0, z + FH, r), project(0, 0, z + FH, r), wc, blend(wall, 60, bg));
        poly(dc, project(0, BD, z, r), project(BW, BD, z, r), project(BW, BD, z + FH, r), project(0, BD, z + FH, r), wc, blend(wall, 60, bg));
        poly(dc, project(0, 0, z, r), project(0, BD, z, r), project(0, BD, z + FH, r), project(0, 0, z + FH, r), wc, blend(wall, 60, bg));
        poly(dc, project(BW, 0, z, r), project(BW, BD, z, r), project(BW, BD, z + FH, r), project(BW, 0, z + FH, r), wc, blend(wall, 60, bg));
        Pt lbl = project(-0.9, -0.4, z + 0.2, r);
        text(dc, long(lbl.x - 40), long(lbl.y - 8), floorName(f), sel ? accent : RGB(190, 200, 215), 11, sel);
    }

    // Saddle roof on top (above top floor z = FLOORS*FH)
    const double bz = FLOORS * FH, pz = bz + ROOF_H;
    poly(dc, project(0, 0, bz, r), project(BW, 0, bz, r), project(BW, BD / 2, pz, r), project(0, BD / 2, pz, r),
         blend(accent, 75, bg), accent, 2);
    poly(dc, project(0, BD, bz, r), project(BW, BD, bz, r), project(BW, BD / 2, pz, r), project(0, BD / 2, pz, r),
         blend(RGB(90, 120, 190), 75, bg), accent, 2);

    // heatmap tiles for selected floor, back-to-front
    struct Tile { double d; Pt a, b, c, e; COLORREF col; };
    std::vector<Tile> tiles;
    for (const auto &h : S.heat) {
        if (h.floor != S.floor) continue;
        const double z = S.floor * FH + 0.03;
        tiles.push_back({depthOf(h.x + 0.5, h.y + 0.5),
                         project(h.x, h.y, z, r), project(h.x + 1, h.y, z, r),
                         project(h.x + 1, h.y + 1, z, r), project(h.x, h.y + 1, z, r),
                         RGB((int)(h.r * 255), (int)(h.g * 255), (int)(h.b * 255))});
    }
    std::sort(tiles.begin(), tiles.end(), [](const Tile &a, const Tile &b) { return a.d < b.d; });
    for (const auto &t : tiles)
        poly(dc, t.a, t.b, t.c, t.e, blend(t.col, 195, bg), blend(t.col, 195, bg));

    // samples on current floor
    for (const auto &s : S.samples) {
        if (s.floor != S.floor) continue;
        Pt c = project(s.x, s.y, S.floor * FH + 0.25, r);
        HBRUSH br = CreateSolidBrush(RGB(255, 255, 255));
        HPEN pn = CreatePen(PS_SOLID, 1, RGB(30, 30, 30));
        SelectObject(dc, br); SelectObject(dc, pn);
        Ellipse(dc, long(c.x - 4), long(c.y - 4), long(c.x + 4), long(c.y + 4));
        DeleteObject(br); DeleteObject(pn);
    }

    // AP markers on all floors
    for (size_t i = 0; i < S.aps.size(); ++i) {
        const auto &a = S.aps[i];
        Pt base = project(a.x, a.y, a.floor * FH, r);
        Pt top = project(a.x, a.y, a.floor * FH + 1.2, r);
        COLORREF col = i == 0 ? accent : RGB(179, 136, 255);
        HPEN pn = CreatePen(PS_DASH, 1, col);
        HPEN old = (HPEN)SelectObject(dc, pn);
        MoveToEx(dc, long(base.x), long(base.y), nullptr);
        LineTo(dc, long(top.x), long(top.y));
        SelectObject(dc, old); DeleteObject(pn);
        HBRUSH br = CreateSolidBrush(col);
        SelectObject(dc, br);
        Ellipse(dc, long(top.x - 7), long(top.y - 7), long(top.x + 7), long(top.y + 7));
        DeleteObject(br);
        text(dc, long(top.x + 10), long(top.y - 9), a.ssid, RGB(225, 230, 240), 11, true);
    }
    text(dc, r.left + 14, r.bottom - 26, L"Links ziehen: drehen   |   Scrollen: zoomen   |   1/2/3: Etage   |   ?: Hilfe",
         RGB(160, 170, 190), 12);
}

static void paintPlan(HDC dc) {
    const RECT &r = S.rectPlan;
    const COLORREF bg = RGB(30, 32, 38);
    FillRect(dc, &r, CreateSolidBrush(bg));
    Rectangle(dc, r.left, r.top, r.right, r.bottom);
    text(dc, r.left + 10, r.top + 8, std::wstring(L"Grundriss (") + floorName(S.floor) + L")", RGB(235, 238, 245), 13, true);
    const int side = std::min(r.right - r.left - 24, r.bottom - r.top - 44);
    const int ox = r.left + (r.right - r.left - side) / 2;
    const int oy = r.top + 30;
    Rectangle(dc, ox, oy, ox + side, oy + side);
    const double sc = side / BW;
    for (const auto &h : S.heat) {
        if (h.floor != S.floor) continue;
        COLORREF c = RGB((int)(h.r * 255), (int)(h.g * 255), (int)(h.b * 255));
        RECT cell{long(ox + h.x * sc), long(oy + h.y * sc), long(ox + (h.x + 1) * sc + 1), long(oy + (h.y + 1) * sc + 1)};
        FillRect(dc, &cell, CreateSolidBrush(c));
    }
    for (const auto &s : S.samples) {
        if (s.floor != S.floor) continue;
        int x = long(ox + s.x * sc), y = long(oy + s.y * sc);
        HBRUSH br = CreateSolidBrush(RGB(255, 255, 255));
        SelectObject(dc, br);
        Ellipse(dc, x - 3, y - 3, x + 3, y + 3);
        DeleteObject(br);
    }
    for (size_t i = 0; i < S.aps.size(); ++i) {
        const auto &a = S.aps[i];
        if (a.floor != S.floor) continue;
        int x = long(ox + a.x * sc), y = long(oy + a.y * sc);
        HBRUSH br = CreateSolidBrush(i == 0 ? RGB(122, 162, 247) : RGB(179, 136, 255));
        HPEN pn = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        SelectObject(dc, br); SelectObject(dc, pn);
        Ellipse(dc, x - 7, y - 7, x + 7, y + 7);
        DeleteObject(br); DeleteObject(pn);
    }
    text(dc, r.left + 10, r.bottom - 20, L"Klick: messen   |   AP ziehen: verschieben", RGB(160, 170, 190), 11);
}

static void paintSide(HDC dc) {
    const RECT &r = S.rectNets;
    const COLORREF bg = RGB(30, 32, 38);
    FillRect(dc, &r, CreateSolidBrush(bg));
    Rectangle(dc, r.left, r.top, r.right, r.bottom);
    int y = r.top + 12;
    text(dc, r.left + 12, y, L"Aktuelle Verbindung", RGB(235, 238, 245), 15, true); y += 24;
    if (S.connected) {
        text(dc, r.left + 12, y, S.curSsid, RGB(235, 238, 245), 14, true); y += 20;
        std::wstring q = S.curSignal >= -50 ? L"Hervorragend" : S.curSignal >= -60 ? L"Gut" :
                         S.curSignal >= -70 ? L"Ausreichend" : S.curSignal >= -80 ? L"Schwach" : L"Schlecht";
        text(dc, r.left + 12, y, L"Signal: " + std::to_wstring(S.curSignal) + L" dBm (" +
             std::to_wstring(S.curPct) + L"%)  " + q, RGB(180, 190, 210), 12); y += 18;
        text(dc, r.left + 12, y, L"Band: " + S.curBand + L"  Kanal: " + std::to_wstring(S.curChan) +
             L"  Rate: " + S.curRate, RGB(160, 170, 190), 12); y += 26;
    } else {
        text(dc, r.left + 12, y, S.status.empty() ? L"Nicht mit WLAN verbunden" : S.status, RGB(200, 160, 140), 12);
        y += 30;
    }
    text(dc, r.left + 12, y, L"Zugangspunkte (Modell)", RGB(235, 238, 245), 15, true); y += 22;
    for (const auto &a : S.aps) {
        text(dc, r.left + 12, y, a.ssid + L"  -  " + floorName(a.floor), RGB(210, 220, 235), 12); y += 18;
    }
    y += 8;
    text(dc, r.left + 12, y, L"WLAN-Netzwerke (" + std::to_wstring((int)S.nets.size()) + L")", RGB(235, 238, 245), 15, true); y += 22;
    for (const auto &n : S.nets) {
        if (y > r.bottom - 80) break;
        std::wstring line = n.ssid + L"   " + std::to_wstring(n.signal) + L" dBm  ch " + std::to_wstring(n.channel);
        text(dc, r.left + 12, y, line, RGB(190, 200, 215), 12);
        y += 18;
    }
    text(dc, r.left + 12, r.bottom - 30,
         L"Messungen: " + std::to_wstring((int)S.samples.size()) + L"   |   R: Scan   S: Modell   C: Löschen   Q: Ende",
         RGB(150, 160, 180), 11);
}

static void paintHelp(HDC dc, HWND hwnd) {
    RECT cr; GetClientRect(hwnd, &cr);
    HBRUSH br = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(dc, &cr, br); DeleteObject(br);
    RECT box{160, 100, 1120, 680};
    br = CreateSolidBrush(RGB(36, 39, 46));
    FillRect(dc, &box, br); DeleteObject(br);
    FrameRect(dc, &box, CreateSolidBrush(RGB(122, 162, 247)));
    int y = 125;
    text(dc, 190, y, L"WLAN-Heatmap  -  Tastenkürzel & Bedienung", RGB(240, 242, 248), 20, true); y += 40;
    const wchar_t *lines[] = {
        L"1 / 2 / 3   -   Etage wechseln (Keller / 1. Stock / Dachboden)",
        L"R           -   WLAN neu scannen (netsh wlan)",
        L"S           -   Funkmodell ein-/ausschalten",
        L"C           -   Messpunkte löschen",
        L"Strg+S      -   Sitzung speichern",
        L"? / F1      -   Diese Hilfe   |   Q - Beenden",
        L"",
        L"Links im 3D-Bild ziehen: Ansicht drehen   |   Mausrad: zoomen",
        L"Klick im 2D-Grundriss: echte Signalstärke (dBm) an dieser Stelle messen",
        L"AP-Punkt im 2D-Grundriss ziehen: Zugangspunkt verschieben",
        L"",
        L"Gebäude: 3 Etagen à 10x10x2,5 m + Satteldach oben.",
        L"Standard: FRITZ!Box mittig im 1. Stock, Repeater auf dem Dachboden (oben).",
        L"Die Heatmap kombiniert ein Log-Distance-Funkmodell mit deinen Messungen.",
        L"Gespeichert wird in %APPDATA%\\WiFiHeatmap\\session.json"
    };
    for (auto l : lines) { text(dc, 190, y, l, RGB(210, 220, 235), 14); y += 28; }
    text(dc, 190, 640, L"Zum Schließen ? oder F1 drücken", RGB(122, 162, 247), 13, true);
}

static void onPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT cr; GetClientRect(hwnd, &cr);
    FillRect(dc, &cr, CreateSolidBrush(RGB(18, 20, 25)));
    text(dc, 20, 20, L"WiFi Heatmap  -  3D-WLAN-Abdeckung (Keller / 1. Stock / Dachboden + Satteldach)",
         RGB(240, 242, 248), 19, true);
    text(dc, 20, 48,
         std::wstring(S.showSim ? L"Modell + Messungen" : L"Nur Messungen") +
         L"   |   Etage: " + floorName(S.floor) +
         (S.connected ? L"   |   Verbunden: " + S.curSsid + L" (" + std::to_wstring(S.curSignal) + L" dBm)"
                      : L"   |   Kein aktives WLAN"),
         RGB(160, 175, 200), 13);
    paint3D(dc);
    paintPlan(dc);
    paintSide(dc);
    if (S.help) paintHelp(dc, hwnd);
    EndPaint(hwnd, &ps);
}

static void planCoords(LPARAM lp, double &x, double &y) {
    const RECT &r = S.rectPlan;
    const int side = std::min(r.right - r.left - 24, r.bottom - r.top - 44);
    const int ox = r.left + (r.right - r.left - side) / 2;
    const int oy = r.top + 30;
    x = std::max(0.0, std::min(BW, (GET_X_LPARAM(lp) - ox) / (side / BW)));
    y = std::max(0.0, std::min(BD, (GET_Y_LPARAM(lp) - oy) / (side / BD)));
}

static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: onPaint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONDOWN:
        if (S.help) { S.help = false; InvalidateRect(hwnd, nullptr, TRUE); return 0; }
        if (PtInRect(&S.rectPlan, POINT{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)})) {
            double x, y; planCoords(lp, x, y);
            for (size_t i = 0; i < S.aps.size(); ++i) {
                if (S.aps[i].floor != S.floor) continue;
                if (std::hypot(S.aps[i].x - x, S.aps[i].y - y) < 0.7) {
                    S.draggingAp = true; S.dragApIndex = int(i);
                    SetCapture(hwnd); return 0;
                }
            }
            addSample(x, y, S.floor);
            InvalidateRect(hwnd, nullptr, TRUE);
        } else if (PtInRect(&S.rect3d, POINT{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)})) {
            S.draggingView = true;
            S.lastMouseX = GET_X_LPARAM(lp); S.lastMouseY = GET_Y_LPARAM(lp);
            SetCapture(hwnd);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (S.draggingAp) {
            double x, y; planCoords(lp, x, y);
            S.aps[S.dragApIndex].x = x; S.aps[S.dragApIndex].y = y;
            rebuildHeat(); InvalidateRect(hwnd, nullptr, TRUE);
        } else if (S.draggingView) {
            S.yaw += (GET_X_LPARAM(lp) - S.lastMouseX) * 0.5;
            S.pitch = std::max(10.0, std::min(70.0, S.pitch + (GET_Y_LPARAM(lp) - S.lastMouseY) * 0.35));
            S.lastMouseX = GET_X_LPARAM(lp); S.lastMouseY = GET_Y_LPARAM(lp);
            InvalidateRect(hwnd, nullptr, TRUE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (S.draggingAp) saveSession();
        S.draggingView = false; S.draggingAp = false; S.dragApIndex = -1;
        ReleaseCapture(); return 0;
    case WM_MOUSEWHEEL:
        S.zoom = std::max(0.6, std::min(2.5, S.zoom - GET_WHEEL_DELTA_WPARAM(wp) / 1200.0));
        InvalidateRect(hwnd, nullptr, TRUE); return 0;
    case WM_KEYDOWN: {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        const int k = std::towlower(int(wp));
        if (ctrl && k == 's') { saveSession(); return 0; }
        if (k == '1' || k == '2' || k == '3') { S.floor = k - '1'; }
        else if (k == 'r') { scanWifi(); }
        else if (k == 's') { S.showSim = !S.showSim; rebuildHeat(); }
        else if (k == 'c') { S.samples.clear(); rebuildHeat(); saveSession(); }
        else if (wp == VK_F1 || wp == VK_OEM_2) { S.help = !S.help; }
        else if (k == 'q') { PostQuitMessage(0); return 0; }
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    AP box{L"FRITZ!Box 7690", L"", L"5 GHz", -40, 0, 5180, 5.0, 5.0, 1};   // 1. Stock, mittig
    AP rep{L"Mesh repeater Garten", L"", L"5 GHz", -55, 0, 5180, 8.0, 8.0, 2}; // Dachboden / oben
    S.aps = {box, rep};
    loadSession();
    scanWifi();
    rebuildHeat();

    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"WiFiHeatmapWin";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(1));
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"WiFi Heatmap", WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT, WIDTH, HEIGHT, nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    SetTimer(hwnd, 1, 8000, nullptr);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (m.message == WM_TIMER) { scanWifi(); InvalidateRect(hwnd, nullptr, TRUE); }
        else { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    return 0;
}
