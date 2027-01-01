// Writes pictures as an H.264 film with the encoder of Windows
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <codecapi.h>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include "film.h"
static void ck(HRESULT h, const char* w) { if (h < 0) { printf("film: %s failed %08lx\n", w, (unsigned long)h); exit(5); } }
struct Film::I { IMFSinkWriter* w; DWORD s; int W, H; LONGLONG n = 0; int fps; };
Film::Film(const std::string& f, int W, int H, int fps, int kbit) {
    i = new I; i->W = W; i->H = H; i->fps = fps; CoInitializeEx(0, COINIT_MULTITHREADED); ck(MFStartup(MF_VERSION), "start"); DeleteFileA(f.c_str()); std::wstring wf(f.begin(), f.end()); IMFAttributes* at; MFCreateAttributes(&at, 2); at->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, 1); ck(MFCreateSinkWriterFromURL(wf.c_str(), 0, at, &i->w), "open");
    auto type = [&](const GUID& sub) { IMFMediaType* t; MFCreateMediaType(&t); t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetGUID(MF_MT_SUBTYPE, sub); t->SetUINT32(MF_MT_INTERLACE_MODE, 2); MFSetAttributeSize(t, MF_MT_FRAME_SIZE, W, H); MFSetAttributeRatio(t, MF_MT_FRAME_RATE, fps, 1); MFSetAttributeRatio(t, MF_MT_PIXEL_ASPECT_RATIO, 1, 1); t->SetUINT32(MF_MT_VIDEO_PRIMARIES, 2); t->SetUINT32(MF_MT_TRANSFER_FUNCTION, 5); t->SetUINT32(MF_MT_YUV_MATRIX, 1); t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, 2); return t; };
    IMFMediaType* o = type(MFVideoFormat_H264); o->SetUINT32(MF_MT_AVG_BITRATE, kbit * 1000); o->SetUINT32(MF_MT_MPEG2_PROFILE, 100); ck(i->w->AddStream(o, &i->s), "stream");
    IMFAttributes* e; MFCreateAttributes(&e, 4); e->SetUINT32(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_UnconstrainedVBR); e->SetUINT32(CODECAPI_AVEncCommonMeanBitRate, kbit * 1000); e->SetUINT32(CODECAPI_AVEncCommonQualityVsSpeed, 100); e->SetUINT32(CODECAPI_AVEncMPVGOPSize, fps); ck(i->w->SetInputMediaType(i->s, type(MFVideoFormat_NV12), e), "input"); ck(i->w->BeginWriting(), "begin");
}
void Film::add(const unsigned char* p) {
    int W = i->W, H = i->H; DWORD n = W * H * 3 / 2; IMFMediaBuffer* b; ck(MFCreateMemoryBuffer(n, &b), "buffer"); BYTE* q; b->Lock(&q, 0, 0);
    auto rows = [&](int y0, int y1) { for (int y = y0; y < y1; y++) { const unsigned char* l = p + (size_t)y * W * 4; for (int x = 0; x < W; x++, l += 4) q[y * W + x] = (BYTE)((l[0] * 11966 + l[1] * 40254 + l[2] * 4064 + (16 << 16) + 32768) >> 16); if (y & 1) continue; l = p + (size_t)y * W * 4; const unsigned char* m = l + W * 4; BYTE* t = q + W * H + y / 2 * W; for (int x = 0; x < W; x += 2, l += 8, m += 8) { int R = l[0] + l[4] + m[0] + m[4], G = l[1] + l[5] + m[1] + m[5], B = l[2] + l[6] + m[2] + m[6]; t[x] = (BYTE)(((-6596 * R - 22189 * G + 28784 * B) / 4 + (128 << 16) + 32768) >> 16); t[x + 1] = (BYTE)(((28784 * R - 26145 * G - 2639 * B) / 4 + (128 << 16) + 32768) >> 16); } } };
    std::vector<std::thread> th; for (int k = 0; k < 4; k++) th.emplace_back(rows, H / 4 * k, H / 4 * (k + 1)); for (auto& t : th) t.join();
    b->Unlock(); b->SetCurrentLength(n); IMFSample* s; MFCreateSample(&s); s->AddBuffer(b); s->SetSampleTime(i->n * 10000000 / i->fps); s->SetSampleDuration(10000000 / i->fps); i->n++; ck(i->w->WriteSample(i->s, s), "write"); s->Release(); b->Release();
}
void Film::close() { ck(i->w->Finalize(), "finish"); i->w->Release(); MFShutdown(); }
