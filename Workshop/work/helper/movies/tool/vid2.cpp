// vid prep RAW DIR FROM TO STEP      cleaned pictures as PNG 640x480
// vid film RAW UPDIR OUTBASE N       steadied new film (1920x1440), old beside new (2880x1080), numbers
// vid sheet RAW UPA UPB OUT.png f f f ...   old | A | B, middle parts at the size of a 1440 line screen
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include "film.h"
typedef std::vector<float> Im; // r g b
static const int W = 640, H = 480; static IWICImagingFactory* F;
static void par(int n, auto f) { std::vector<std::thread> t; int k = 6; for (int i = 0; i < k; i++) t.emplace_back([=] { for (int y = n * i / k; y < n * (i + 1) / k; y++) f(y); }); for (auto& x : t) x.join(); }
static bool raw(FILE* h, int i, Im& o) { static std::vector<uint8_t> b(W * H * 4); _fseeki64(h, (long long)i * W * H * 4, SEEK_SET); if (fread(b.data(), 4, W * H, h) != W * H) return false; o.resize(W * H * 3); for (int p = 0; p < W * H; p++) for (int k = 0; k < 3; k++) o[p * 3 + k] = b[p * 4 + 2 - k]; return true; }
static bool save(const std::string& f, const Im& a, int w, int h) { std::vector<uint8_t> b(w * h * 3ull); for (size_t i = 0; i < b.size(); i++) b[i / 3 * 3 + 2 - i % 3] = (uint8_t)std::clamp(a[i] + .5f, 0.f, 255.f); IWICStream* s; F->CreateStream(&s); std::wstring n(f.begin(), f.end()); if (s->InitializeFromFilename(n.c_str(), GENERIC_WRITE) < 0) return false; IWICBitmapEncoder* e; F->CreateEncoder(GUID_ContainerFormatPng, 0, &e); e->Initialize(s, WICBitmapEncoderNoCache); IWICBitmapFrameEncode* r; e->CreateNewFrame(&r, 0); r->Initialize(0); r->SetSize(w, h); GUID g = GUID_WICPixelFormat24bppBGR; r->SetPixelFormat(&g); r->WritePixels(h, w * 3, (UINT)b.size(), b.data()); r->Commit(); e->Commit(); r->Release(); e->Release(); s->Release(); return true; }
static bool load(const std::string& f, Im& a, int& w, int& h) { std::wstring n(f.begin(), f.end()); IWICBitmapDecoder* d; if (F->CreateDecoderFromFilename(n.c_str(), 0, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d) < 0) return false; IWICBitmapFrameDecode* r; d->GetFrame(0, &r); IWICBitmapSource* c; WICConvertBitmapSource(GUID_WICPixelFormat24bppRGB, r, &c); UINT x, y; c->GetSize(&x, &y); w = x; h = y; std::vector<uint8_t> b(w * h * 3ull); c->CopyPixels(0, w * 3, (UINT)b.size(), b.data()); a.assign(b.begin(), b.end()); c->Release(); r->Release(); d->Release(); return true; }
// smaller: mean over the covered area; larger: straight lines between the middles
static Im size(const Im& a, int w, int h, int W2, int H2) {
    auto line = [](int n, int m) { std::vector<std::vector<std::pair<int, float>>> r(m); double s = (double)n / m; for (int i = 0; i < m; i++) { if (s > 1) { double p = i * s, q = p + s; for (int k = (int)p; k < std::min(n, (int)ceil(q)); k++) r[i].push_back({k, (float)((std::min<double>(q, k + 1) - std::max<double>(p, k)) / s)}); } else { double c = (i + .5) * s - .5; int k = (int)floor(c); float t = (float)(c - k); r[i] = {{std::clamp(k, 0, n - 1), 1 - t}, {std::clamp(k + 1, 0, n - 1), t}}; } } return r; };
    auto X = line(w, W2), Y = line(h, H2); Im t(W2 * (size_t)h * 3), o(W2 * (size_t)H2 * 3); par(h, [&](int y) { for (int x = 0; x < W2; x++) for (int k = 0; k < 3; k++) { float v = 0; for (auto& e : X[x]) v += a[((size_t)y * w + e.first) * 3 + k] * e.second; t[((size_t)y * W2 + x) * 3 + k] = v; } });
    par(H2, [&](int y) { for (int x = 0; x < W2 * 3; x++) { float v = 0; for (auto& e : Y[y]) v += t[(size_t)e.first * W2 * 3 + x] * e.second; o[(size_t)y * W2 * 3 + x] = v; } }); return o;
}
// steps at the edges of the 8x8 blocks, only where both sides are nearly even: lines stay
static void blocks(Im& a) {
    auto edge = [&](int p, int d) { for (int k = 0; k < 3; k++) { float* q = &a[p * 3 + k]; int s = d * 3; float l2 = q[-3 * s], l1 = q[-2 * s], l0 = q[-s], r0 = q[0], r1 = q[s], r2 = q[2 * s], e = r0 - l0; if (fabsf(e) > 12 || fabsf(l0 - l1) > 5 || fabsf(l1 - l2) > 5 || fabsf(r1 - r0) > 5 || fabsf(r2 - r1) > 5) continue; q[-s] += e * .375f; q[0] -= e * .375f; q[-2 * s] += e * .2f; q[s] -= e * .2f; q[-3 * s] += e * .08f; q[2 * s] -= e * .08f; } };
    for (int y = 0; y < H; y++) for (int x = 8; x < W; x += 8) edge(y * W + x, 1); for (int y = 8; y < H; y += 8) for (int x = 0; x < W; x++) edge(y * W + x, W);
}
// 1 where the old film stands still around a point between two pictures, 0 where it moves
static std::vector<float> still(const Im& a, const Im& b) {
    std::vector<float> d(W * H), t(W * H), o(W * H); for (int p = 0; p < W * H; p++) d[p] = std::max({fabsf(a[p * 3] - b[p * 3]), fabsf(a[p * 3 + 1] - b[p * 3 + 1]), fabsf(a[p * 3 + 2] - b[p * 3 + 2])});
    const int R = 3; auto sum = [&](const std::vector<float>& i, std::vector<float>& r, int dx, int dy) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { float v = 0; for (int k = -R; k <= R; k++) v += i[std::clamp(y + k * dy, 0, H - 1) * W + std::clamp(x + k * dx, 0, W - 1)]; r[y * W + x] = v / (2 * R + 1); } }; sum(d, t, 1, 0); sum(t, o, 0, 1); for (auto& v : o) v = std::clamp((5.f - v) / 2.5f, 0.f, 1.f); return o;
}
static Im clean(FILE* h, int i, int n) { Im c; raw(h, i, c); Im s = c; std::vector<float> w(W * H, 1); for (int k : {-2, -1, 1, 2}) { Im q; if (i + k < 0 || i + k >= n || !raw(h, i + k, q)) continue; auto m = still(c, q); for (int p = 0; p < W * H; p++) { w[p] += m[p]; for (int j = 0; j < 3; j++) s[p * 3 + j] += q[p * 3 + j] * m[p]; } } for (int p = 0; p < W * H * 3; p++) s[p] /= w[p / 3]; blocks(s); return s; }
static std::string nr(const std::string& d, int i) { char b[32]; snprintf(b, 32, "/%05d.png", i); return d + b; }
static std::vector<uint8_t> rgba(const Im& a) { std::vector<uint8_t> o(a.size() / 3 * 4, 255); for (size_t i = 0; i < a.size() / 3; i++) for (int k = 0; k < 3; k++) o[i * 4 + k] = (uint8_t)std::clamp(a[i * 3 + k] + .5f, 0.f, 255.f); return o; }
static void put(Im& o, int ow, const Im& a, int w, int sx, int sy, int cw, int ch, int dx, int dy) { for (int y = 0; y < ch; y++) memcpy(&o[((size_t)(dy + y) * ow + dx) * 3], &a[((size_t)(sy + y) * w + sx) * 3], cw * 12ull); }
static bool quiet() { return GetFileAttributesA("QUIET") != INVALID_FILE_ATTRIBUTES; }
static void wait_quiet() { if (!quiet()) return; printf("QUIET: waiting\n"); while (quiet()) Sleep(2000); printf("QUIET is over\n"); }
static void empty(const std::string& d) { WIN32_FIND_DATAA f; HANDLE q = FindFirstFileA((d + "/*.png").c_str(), &f); if (q == INVALID_HANDLE_VALUE) return; do DeleteFileA((d + "/" + f.cFileName).c_str()); while (FindNextFileA(q, &f)); FindClose(q); }
// the enlarger over one folder; killed at once when QUIET appears, then the piece is done again. Only our own child is ended
static bool enlarge(const std::string& in, const std::string& up, int want) {
    for (int turn = 0; turn < 20; turn++) { wait_quiet(); empty(up); std::string cmd = "realesrgan\\realesrgan-ncnn-vulkan.exe -i " + in + " -o " + up + " -n realesr-animevideov3 -s 4 -f png -j 1:2:2 -m realesrgan\\models"; STARTUPINFOA s{sizeof s}; s.dwFlags = STARTF_USESTDHANDLES; PROCESS_INFORMATION p; if (!CreateProcessA(0, cmd.data(), 0, 0, FALSE, IDLE_PRIORITY_CLASS | CREATE_NO_WINDOW, 0, 0, &s, &p)) return false;
        bool cut = false; while (WaitForSingleObject(p.hProcess, 200) == WAIT_TIMEOUT) if (quiet()) { TerminateProcess(p.hProcess, 9); WaitForSingleObject(p.hProcess, 5000); cut = true; } CloseHandle(p.hProcess); CloseHandle(p.hThread); if (cut) continue; int n = 0; WIN32_FIND_DATAA f; HANDLE q = FindFirstFileA((up + "/*.png").c_str(), &f); if (q != INVALID_HANDLE_VALUE) { do n++; while (FindNextFileA(q, &f)); FindClose(q); } if (n == want) return true; printf("enlarger made %d of %d, again\n", n, want); }
    return false;
}
// run RAW TMP NEW.mp4 CHECK.mp4 SHEETBASE KBIT [N]
static int run(FILE* h, int n, char** v, int c) {
    const int X = 1920, Y = 1440, P = 240; std::string in = std::string(v[3]) + "/in", up = std::string(v[3]) + "/up"; if (c > 8) n = std::min(n, atoi(v[8])); Film a(v[4], X, Y, 30, atoi(v[7])), b(v[5], 1920, 720, 30, 6000); Im keep, srcWas; double first = 0, after = 0, cnt = 0, worst = 0, sumd = 0, lum = 0; int worstAt = 0, lumAt = 0, cuts = 0, black = 0; double blend = 0;
    std::vector<int> pick; for (int k = 0; k < 12; k++) pick.push_back((int)((k + .5) * n / 12)); Im sheet(3840ull * 720 * 3 * 3); int shown = 0;
    for (int at = 0; at < n; at += P) { const int end = std::min(n, at + P); empty(in); for (int i = at; i < end; i++) { if (quiet()) wait_quiet(); if (!save(nr(in, i), clean(h, i, n), W, H)) return 3; } if (!enlarge(in, up, end - at)) return 4;
        for (int i = at; i < end; i++) { if (quiet()) wait_quiet(); Im src; raw(h, i, src); int w, q; Im big; if (!load(nr(up, i), big, w, q)) return 5; big = size(big, w, q, X, Y); Im now_ = big; double dsrc = 0; if (i) { for (int p = 0; p < W * H * 3; p++) dsrc += fabsf(src[p] - srcWas[p]); dsrc /= W * H * 3; auto m1 = still(src, srcWas); Im m3(W * H * 3); for (int p = 0; p < W * H * 3; p++) m3[p] = m1[p / 3]; Im M = size(m3, W, H, X, Y); std::vector<double> r2(Y), rn(Y), rg(Y); par(Y, [&](int y) { for (size_t p = (size_t)y * X * 3; p < (size_t)(y + 1) * X * 3; p++) { float d = fabsf(big[p] - keep[p]), g = M[p] * std::clamp((40 - d) / 20, 0.f, 1.f) * .8f; now_[p] = big[p] + (keep[p] - big[p]) * g; if (M[p] > .99f) r2[y] += fabsf(now_[p] - keep[p]), rn[y]++; rg[y] += fabsf(now_[p] - big[p]); } }); double g = 0; for (int y = 0; y < Y; y++) after += r2[y], cnt += rn[y], g += rg[y]; if (dsrc > 25) { cuts++; blend = std::max(blend, g / ((double)X * Y * 3)); } }
            Im back = size(now_, X, Y, W, H); double d = 0, l = 0; for (int p = 0; p < W * H * 3; p++) d += fabsf(back[p] - src[p]), l += back[p] - src[p]; d /= W * H * 3; l = fabs(l) / (W * H * 3); sumd += d; if (d > worst) worst = d, worstAt = i; if (l > lum) lum = l, lumAt = i;
            keep = now_; srcWas = src; auto o = rgba(now_); a.add(o.data()); Im both(1920 * 720 * 3ull); Im L = size(src, W, H, 960, 720), R = size(now_, X, Y, 960, 720); put(both, 1920, L, 960, 0, 0, 960, 720, 0, 0); put(both, 1920, R, 960, 0, 0, 960, 720, 960, 0); auto o2 = rgba(both); b.add(o2.data());
            if (shown < 12 && i == pick[shown]) { const int s = shown % 6; put(sheet, 3840, both, 1920, 0, 0, 1920, 720, s % 2 * 1920, s / 2 * 720); if (++shown % 6 == 0) save(std::string(v[6]) + (shown == 6 ? "_1.png" : "_2.png"), sheet, 3840, 2160); } }
        printf("%d of %d\n", end, n); empty(up); }
    a.close(); b.close(); empty(in); printf("DONE %d pictures; difference to the old film mean %.2f, most %.2f at %d; brightness off by at most %.2f at %d; %d hard cuts, most mixed in from the picture before %.3f; steadied change in still parts %.2f\n", n, sumd / n, worst, worstAt, lum, lumAt, cuts, blend, after / std::max(cnt, 1.)); return 0;
}
int main(int c, char** v) {
    setvbuf(stdout, 0, _IONBF, 0); CoInitializeEx(0, COINIT_MULTITHREADED); if (CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&F)) < 0 || c < 5) return 1; std::string m = v[1]; FILE* h = fopen(v[2], "rb"); if (!h) return 2; _fseeki64(h, 0, SEEK_END); int n = (int)(_ftelli64(h) / (W * H * 4));
    if (m == "run") return run(h, n, v, c);
    if (m == "prep") { for (int i = atoi(v[4]); i < std::min(n, atoi(v[5])); i += atoi(v[6])) if (!save(nr(v[3], i), clean(h, i, n), W, H)) return 3; return 0; }
    if (m == "film") { const int X = 1920, Y = 1440; std::string base = v[4]; Film a(base + "_new.mp4", X, Y, 30, 30000), b(base + "_old_new.mp4", 2880, 1080, 30, 30000); Im old, keep; double before = 0, after = 0, first = 0, cnt = 0; Im upWas, srcWas; int N = std::min(n, atoi(v[5]));
        for (int i = 0; i < N; i++) { Im src; raw(h, i, src); int w, q; Im up; if (!load(nr(v[3], i), up, w, q)) { printf("missing %d\n", i); return 4; } up = size(up, w, q, X, Y); Im now_ = up; if (i) { auto m1 = still(src, srcWas); Im m3(W * H * 3); for (int p = 0; p < W * H * 3; p++) m3[p] = m1[p / 3]; Im M = size(m3, W, H, X, Y); std::vector<double> r0(Y), r1(Y), r2(Y), rn(Y); auto so = size(src, W, H, X, Y), sw = size(srcWas, W, H, X, Y); par(Y, [&](int y) { for (size_t p = (size_t)y * X * 3; p < (size_t)(y + 1) * X * 3; p++) { float d = fabsf(up[p] - keep[p]), g = M[p] * std::clamp((40 - d) / 20, 0.f, 1.f) * .8f; now_[p] = up[p] + (keep[p] - up[p]) * g; if (M[p] > .99f) r0[y] += fabsf(so[p] - sw[p]), r1[y] += fabsf(up[p] - upWas[p]), r2[y] += fabsf(now_[p] - keep[p]), rn[y]++; } }); for (int y = 0; y < Y; y++) first += r0[y], before += r1[y], after += r2[y], cnt += rn[y]; }
            keep = now_; upWas = up; srcWas = src; auto o = rgba(now_); a.add(o.data()); Im both(2880 * 1080 * 3ull); Im l = size(src, W, H, 1440, 1080), r = size(now_, X, Y, 1440, 1080); put(both, 2880, l, 1440, 0, 0, 1440, 1080, 0, 0); put(both, 2880, r, 1440, 0, 0, 1440, 1080, 1440, 0); auto o2 = rgba(both); b.add(o2.data()); if (i % 80 == 20 || i % 80 == 21 || i % 80 == 22) save(nr(base + "_keep", i), now_, X, Y); }
        a.close(); b.close(); printf("change per picture in still parts (of 255): old film %.2f, enlarged %.2f, steadied %.2f; still parts %.0f %% of all\n", first / cnt, before / cnt, after / cnt, 100 * cnt / ((double)X * Y * 3 * (N - 1))); return 0; }
    if (m == "pairs") { /* pairs RAW KEEPDIR OUT f ...: old | new, whole pictures, two pairs in a row */ int k = c - 5, cw = 960, ch = 720, rows = (k + 1) / 2, ow = cw * 4; Im o((size_t)ow * ch * rows * 3); for (int i = 0; i < k; i++) { int f = atoi(v[5 + i]), w, q; Im s, u; raw(h, f, s); s = size(s, W, H, cw, ch); if (!load(nr(v[3], f), u, w, q)) return 6; u = size(u, w, q, cw, ch); int x = i % 2 * cw * 2, y = i / 2 * ch; put(o, ow, s, cw, 0, 0, cw, ch, x, y); put(o, ow, u, cw, 0, 0, cw, ch, x + cw, y); } return save(v[4], o, ow, ch * rows) ? 0 : 5; }
    if (m == "sheet") { const int cw = 800, ch = 600; int k = c - 6; Im o((size_t)cw * 3 * ch * k * 3); for (int i = 0; i < k; i++) { int f = atoi(v[6 + i]); Im s; raw(h, f, s); s = size(s, W, H, 1920, 1440); put(o, cw * 3, s, 1920, 560, 420, cw, ch, 0, i * ch); int col = 1; for (int d : {3, 4}) { Im u; int w, q; if (load(nr(v[d], f), u, w, q)) { u = size(u, w, q, 1920, 1440); put(o, cw * 3, u, 1920, 560, 420, cw, ch, cw * col, i * ch); } col++; } } return save(v[5], o, cw * 3, ch * k) ? 0 : 5; }
    return 1;
}
