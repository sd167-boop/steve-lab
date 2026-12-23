// The picture and video half of the recorder (Windows only, nothing to install): GDI+ draws, Media Foundation encodes.
//   vidtool render <plan.txt>                       draw and encode what record.py planned
//   vidtool check <in.mp4> <out prefix> <n,n,...>   open a finished video, report it, save those frames as PNG
//
// Plan (UTF-8, one command a line):
//   out <mp4>              size <w> <h> <fps> <quality 1-100>
//   G <bmp>                start a frame from a game picture (24 bit, top row first)
//   O <dx> <rle>           Steve Lab's overlay on top (premultiplied, see dump_packed() in steve_lab.cpp), its panel at the
//                          top of the picture moved <dx> to the right (what it draws on the stage stays)
//   R x y w h radius argb                          a filled rounded rectangle (argb in hex)
//   T x y size align weight argb text              align 0 left, 1 middle, 2 right; y is the top of the line
//   C x y w size weight argb text                  text wrapped to the width w
//   P <png>                save the frame as it is now
//   E <count>              the frame is done: show it for <count> video frames
#define _CRT_SECURE_NO_WARNINGS
#define UNICODE
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
using namespace Gdiplus;
typedef uint32_t u32;
typedef uint8_t u8;

[[noreturn]] static void die(const char *what, HRESULT hr = 0) { fprintf(stderr, "vidtool: %s (%08lx)\n", what, (unsigned long)hr); ExitProcess(1); }
#define HR(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) die(#x, hr_); } while (0)
static std::wstring wide(const char *s) { int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n); w.resize(n - 1); return w; }

static int W, H, FPS = 60, quality = 80;
static std::vector<u32> pix;
static Bitmap *bitmap;
static Graphics *g;
static IMFSinkWriter *writer;
static DWORD stream;
static LONGLONG shown;

static void save_png(Bitmap &b, const char *path) {
    CLSID png;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    if (b.Save(wide(path).c_str(), &png) != Ok) die("a PNG can't be written");
}
static std::vector<u8> read_file(const char *path) {
    FILE *f = _wfopen(wide(path).c_str(), L"rb");
    if (!f) { fprintf(stderr, "%s\n", path); die("a file can't be opened"); }
    _fseeki64(f, 0, SEEK_END); std::vector<u8> d((size_t)_ftelli64(f)); _fseeki64(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) die("a file can't be read");
    fclose(f);
    return d;
}
static void game_picture(const char *path) {
    std::vector<u8> d = read_file(path);
    if (d.size() < 54) die("a game picture is cut off");
    int w = *(int *)&d[18], h = *(int *)&d[22], row = (w * 3 + 3) & ~3, off = *(int *)&d[10];
    if (*(short *)&d[28] != 24 || h >= 0) die("a game picture has another format");
    h = -h;
    if (d.size() < (size_t)off + (size_t)row * h) die("a game picture is cut off");
    if (w != W || h != H) {   // (another size: drawn smoothly into this one)
        Bitmap b(w, h, row, PixelFormat24bppRGB, &d[off]);
        g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g->DrawImage(&b, 0, 0, W, H);
        return;
    }
    for (int y = 0; y < h; y++) {
        const u8 *p = &d[off + (size_t)row * y];
        u32 *q = &pix[(size_t)W * y];
        for (int x = 0; x < w; x++, p += 3) q[x] = 0xff000000u | p[2] << 16 | p[1] << 8 | p[0];
    }
}
static void overlay(int dx, const char *path) {
    std::vector<u8> d = read_file(path);
    const u32 *p = (const u32 *)d.data(), *end = p + d.size() / 4;
    if (end - p < 3 || p[0] != 0x31524c53) die("an overlay has another format");
    int w = p[1], h = p[2];
    p += 3;
    std::vector<u32> o((size_t)w * h);
    size_t at = 0;
    for (; p + 1 < end; p += 2) for (u32 n = p[0]; n && at < o.size(); n--) o[at++] = p[1];
    if (at != o.size()) die("an overlay is cut off");
    if (dx) {   // the panel: the opaque run around the middle of a row near the top, and down as far as its left edge goes
        const int y0 = 26 * h / 1080;
        auto solid = [&](int x, int y) { return (o[(size_t)w * y + x] >> 24) >= 200; };
        if (solid(w / 2, y0)) {
            int l = w / 2, r = l, t = y0, b = y0;
            while (l > 0 && solid(l - 1, y0)) l--;
            while (r + 1 < w && solid(r + 1, y0)) r++;
            while (t > 0 && solid(l, t - 1)) t--;
            while (b + 1 < h && solid(l, b + 1)) b++;
            std::vector<u32> panel;
            for (int y = t; y <= b; y++) for (int x = l; x <= r; x++) { u32 &q = o[(size_t)w * y + x]; panel.push_back(q | 0xff000000u); q = 0; }   // (opaque: the clock must not shine through)
            size_t i = 0;
            for (int y = t; y <= b; y++) for (int x = l; x <= r; x++, i++) if (x + dx >= 0 && x + dx < w) o[(size_t)w * y + x + dx] = panel[i];
        }
    }
    if (w != W || h != H) {
        Bitmap b(w, h, w * 4, PixelFormat32bppPARGB, (BYTE *)o.data());
        g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g->DrawImage(&b, 0, 0, W, H);
        return;
    }
    for (size_t i = 0; i < o.size(); i++) {
        u32 s = o[i], a = s >> 24, t = pix[i], r = 0;
        if (!a) continue;
        for (int c = 0; c < 24; c += 8) { u32 v = (s >> c & 255) + ((t >> c & 255) * (255 - a) + 127) / 255; r |= (v > 255 ? 255 : v) << c; }
        pix[i] = 0xff000000u | r;
    }
}
// All of the picture, smaller, above a strip: h high, in the middle.
static void shrink(int h) {
    g->Flush(FlushIntentionSync);
    std::vector<u32> full = pix;
    Bitmap b(W, H, W * 4, PixelFormat32bppRGB, (BYTE *)full.data());
    for (u32 &q : pix) q = 0xff0a0c10;
    const int w = W * h / H;
    g->SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g->DrawImage(&b, (W - w) / 2, 0, w, h);
    g->Flush(FlushIntentionSync);
}
static void rounded(float x, float y, float w, float h, float r, u32 argb) {
    SolidBrush b((Color(argb)));
    r = min(r, min(w, h) / 2);
    if (r < 1) { g->FillRectangle(&b, x, y, w, h); return; }
    GraphicsPath p;
    float d = 2 * r;
    p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90); p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
    g->FillPath(&b, &p);
}
static void words(float x, float y, float w, float size, int align, int weight, u32 argb, const char *s) {
    static std::map<std::pair<int, int>, Font *> fonts;
    Font *&f = fonts[{(int)(size * 4), weight}];
    if (!f) {
        FontFamily semi(L"Segoe UI Semibold"), plain(L"Segoe UI");
        f = weight == 1 && semi.IsAvailable() ? new Font(&semi, size, FontStyleRegular, UnitPixel) : new Font(&plain, size, weight ? FontStyleBold : FontStyleRegular, UnitPixel);
    }
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetAlignment(align == 1 ? StringAlignmentCenter : align == 2 ? StringAlignmentFar : StringAlignmentNear);
    SolidBrush b((Color(argb)));
    if (w > 0) { RectF r(x, y, w, (float)H - y); g->DrawString(wide(s).c_str(), -1, f, r, &fmt, &b); }
    else g->DrawString(wide(s).c_str(), -1, f, PointF(x, y), &fmt, &b);
}

// ---- the encoder ---------------------------------------------------------------------------------------

static void colours(IMFMediaType *t) {   // BT.709, 16-235: said out loud, so that players do not guess
    t->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709); t->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
    t->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709); t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
}
static void open_video(const char *path) {
    IMFAttributes *a, *enc;
    HR(MFCreateAttributes(&a, 4));
    a->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, FALSE);   // (Windows' own encoder: the same everywhere)
    a->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING, TRUE);
    a->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
    HR(MFCreateSinkWriterFromURL(wide(path).c_str(), nullptr, a, &writer));
    IMFMediaType *out, *in;
    HR(MFCreateMediaType(&out)); HR(MFCreateMediaType(&in));
    for (IMFMediaType *t : {out, in}) {
        t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
        t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
        MFSetAttributeSize(t, MF_MT_FRAME_SIZE, W, H); MFSetAttributeRatio(t, MF_MT_FRAME_RATE, FPS, 1); MFSetAttributeRatio(t, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        colours(t);
    }
    out->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    out->SetUINT32(MF_MT_AVG_BITRATE, 16000000);
    out->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
    in->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
    in->SetUINT32(MF_MT_DEFAULT_STRIDE, W);
    HR(MFCreateAttributes(&enc, 4));
    enc->SetUINT32(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_Quality);
    enc->SetUINT32(CODECAPI_AVEncCommonQuality, quality);
    enc->SetUINT32(CODECAPI_AVEncMPVGOPSize, FPS);
    HR(writer->AddStream(out, &stream));
    HR(writer->SetInputMediaType(stream, in, enc));
    HR(writer->BeginWriting());
}
static void encode(int count) {
    const DWORD size = W * H * 3 / 2;
    IMFMediaBuffer *buf;
    HR(MFCreateMemoryBuffer(size, &buf));
    BYTE *p;
    HR(buf->Lock(&p, nullptr, nullptr));
    for (int y = 0; y < H; y++) {
        const u32 *s = &pix[(size_t)W * y];
        BYTE *d = p + (size_t)W * y;
        for (int x = 0; x < W; x++) { int r = s[x] >> 16 & 255, gr = s[x] >> 8 & 255, b = s[x] & 255; d[x] = (BYTE)((11966 * r + 40254 * gr + 4064 * b + 32768 + (16 << 16)) >> 16); }
    }
    for (int y = 0; y < H; y += 2) {
        const u32 *s = &pix[(size_t)W * y], *t = s + W;
        BYTE *d = p + (size_t)W * H + (size_t)W * (y / 2);
        for (int x = 0; x < W; x += 2) {
            const u32 q[4] = {s[x], s[x + 1], t[x], t[x + 1]};
            int r = 0, gr = 0, b = 0;
            for (u32 v : q) { r += v >> 16 & 255; gr += v >> 8 & 255; b += v & 255; }
            d[x] = (BYTE)((-6596 * r - 22189 * gr + 28785 * b + (128 << 18) + (1 << 17)) >> 18);
            d[x + 1] = (BYTE)((28785 * r - 26145 * gr - 2640 * b + (128 << 18) + (1 << 17)) >> 18);
        }
    }
    buf->Unlock(); buf->SetCurrentLength(size);
    for (; count > 0; count--, shown++) {
        IMFSample *s;
        HR(MFCreateSample(&s));
        s->AddBuffer(buf);
        LONGLONG t0 = shown * 10000000 / FPS, t1 = (shown + 1) * 10000000 / FPS;
        s->SetSampleTime(t0); s->SetSampleDuration(t1 - t0);
        HR(writer->WriteSample(stream, s));
        s->Release();
    }
    buf->Release();
}

static int render(const char *plan) {
    std::vector<u8> d = read_file(plan);
    d.push_back(0);
    std::string out;
    int line = 0;
    for (char *s = (char *)d.data(), *next; s && *s; s = next) {
        line++;
        next = strchr(s, '\n');
        if (next) *next++ = 0;
        size_t n = strlen(s);
        if (n && s[n - 1] == '\r') s[n - 1] = 0;
        float x, y, w, h, r;
        int al, we, c = 0;
        u32 col;
        if (!strncmp(s, "out ", 4)) out = s + 4;
        else if (!strncmp(s, "size ", 5)) {
            if (sscanf(s + 5, "%d %d %d %d", &W, &H, &FPS, &quality) != 4 || W % 2 || H % 2) die("size");
            pix.assign((size_t)W * H, 0xff000000u);
            bitmap = new Bitmap(W, H, W * 4, PixelFormat32bppRGB, (BYTE *)pix.data());
            g = new Graphics(bitmap);
            g->SetSmoothingMode(SmoothingModeAntiAlias); g->SetTextRenderingHint(TextRenderingHintAntiAlias); g->SetPixelOffsetMode(PixelOffsetModeHalf);
        } else if (!g) { if (*s) die("the plan starts with out and size"); }
        else if (*s == 'G') game_picture(s + 2);
        else if (*s == 'O') { char *e; al = strtol(s + 1, &e, 10); overlay(al, e + 1); }
        else if (*s == 'Z') shrink(atoi(s + 1));
        else if (*s == 'P') { g->Flush(FlushIntentionSync); save_png(*bitmap, s + 2); }
        else if (*s == 'R' && sscanf(s + 1, "%f %f %f %f %f %x", &x, &y, &w, &h, &r, &col) == 6) rounded(x, y, w, h, r, col);
        else if (*s == 'T' && sscanf(s + 1, "%f %f %f %d %d %x %n", &x, &y, &h, &al, &we, &col, &c) == 6) words(x, y, 0, h, al, we, col, s + 1 + c);
        else if (*s == 'C' && sscanf(s + 1, "%f %f %f %f %d %x %n", &x, &y, &w, &h, &we, &col, &c) == 6) words(x, y, w, h, 0, we, col, s + 1 + c);
        else if (*s == 'E') { g->Flush(FlushIntentionSync); if (!writer && !out.empty()) open_video(out.c_str()); if (writer) encode(atoi(s + 1)); }
        else if (*s) { fprintf(stderr, "line %d: %s\n", line, s); die("a line of the plan is not understood"); }
    }
    if (writer) { HR(writer->Finalize()); writer->Release(); }
    printf("encoded %lld frames, %.2f s\n", shown, (double)shown / FPS);
    return 0;
}

static int check(const char *path, const char *prefix, const char *list) {
    IMFAttributes *a;
    IMFSourceReader *r;
    HR(MFCreateAttributes(&a, 1));
    a->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    HR(MFCreateSourceReaderFromURL(wide(path).c_str(), a, &r));
    const DWORD V = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    IMFMediaType *t, *rgb, *now;
    HR(r->GetNativeMediaType(V, 0, &t));
    GUID sub;
    UINT32 w, h, num, den, rate = 0;
    t->GetGUID(MF_MT_SUBTYPE, &sub); MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h); MFGetAttributeRatio(t, MF_MT_FRAME_RATE, &num, &den); t->GetUINT32(MF_MT_AVG_BITRATE, &rate);
    HR(MFCreateMediaType(&rgb));
    rgb->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); rgb->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    HR(r->SetCurrentMediaType(V, nullptr, rgb));
    HR(r->GetCurrentMediaType(V, &now));
    LONG stride = 0;
    if (FAILED(now->GetUINT32(MF_MT_DEFAULT_STRIDE, (UINT32 *)&stride))) stride = w * 4;
    std::vector<long> want;
    for (const char *p = list; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) want.push_back(atol(p));
    long n = 0, uneven = 0;
    LONGLONG last = -1, end = 0;
    for (;;) {
        DWORD flags = 0;
        LONGLONG at = 0, dur = 0;
        IMFSample *s = nullptr;
        HR(r->ReadSample(V, 0, nullptr, &flags, &at, &s));
        if (s) {
            if (last >= 0 && llabs(at - last - 10000000LL * den / num) > 20000) uneven++;
            s->GetSampleDuration(&dur);
            last = at; end = at + dur;
            bool keep = false;
            for (long k : want) keep |= k == n;
            if (keep) {
                IMFMediaBuffer *b;
                BYTE *p;
                HR(s->ConvertToContiguousBuffer(&b)); HR(b->Lock(&p, nullptr, nullptr));
                Bitmap pic(w, h, stride, PixelFormat32bppRGB, stride < 0 ? p + (size_t)-stride * (h - 1) : p);
                char name[600];
                snprintf(name, sizeof name, "%s_%05ld.png", prefix, n);
                save_png(pic, name);
                b->Unlock(); b->Release();
            }
            n++; s->Release();
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
    }
    IMFMediaType *sound;
    bool silent = FAILED(r->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, &sound));
    printf("%ux%u %s %.3f fps, %ld frames, %.3f s, %u kbit/s, %ld uneven steps, %s\n", w, h, sub == MFVideoFormat_H264 ? "H.264" : "not H.264", (double)num / den, n, end / 1e7,
           rate / 1000, uneven, silent ? "no sound" : "sound");
    return 0;
}

int main(int argc, char **argv) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    GdiplusStartupInput in;
    ULONG_PTR token;
    GdiplusStartup(&token, &in, nullptr);
    HR(MFStartup(MF_VERSION));
    int r = 2;
    if (argc == 3 && !strcmp(argv[1], "render")) r = render(argv[2]);
    else if (argc == 5 && !strcmp(argv[1], "check")) r = check(argv[2], argv[3], argv[4]);
    else fprintf(stderr, "vidtool render <plan.txt> | vidtool check <in.mp4> <out prefix> <n,n,...>\n");
    fflush(stdout);
    ExitProcess(r);
}
