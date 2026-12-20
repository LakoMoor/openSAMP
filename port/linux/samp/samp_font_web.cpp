// Crisp UTF-8 (including Cyrillic) + {RRGGBB} SA-MP text renderer for WebAssembly/Emscripten.
// Uses HTML5 Canvas2D on the browser main thread -> RwTexture + LRU GPU cache.

#include "samp_font_macos.h"

#ifdef __EMSCRIPTEN__

#include <emscripten.h>
#include <rwcore.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct CachedWebLine {
    RwTexture *texture = nullptr;
    int width = 0;
    int height = 0;
    uint64_t lastUsedFrame = 0;
};

std::unordered_map<std::string, CachedWebLine> g_cache;
uint64_t g_frameCounter = 0;
constexpr size_t kMaxCacheEntries = 384;

void EvictOldEntries()
{
    if (g_cache.size() <= kMaxCacheEntries)
        return;
    std::vector<std::pair<uint64_t, std::string>> order;
    order.reserve(g_cache.size());
    for (const auto &kv : g_cache) {
        order.emplace_back(kv.second.lastUsedFrame, kv.first);
    }
    std::sort(order.begin(), order.end());
    size_t toRemove = g_cache.size() / 3;
    for (size_t i = 0; i < toRemove && i < order.size(); ++i) {
        auto it = g_cache.find(order[i].second);
        if (it != g_cache.end()) {
            if (it->second.texture)
                RwTextureDestroy(it->second.texture);
            g_cache.erase(it);
        }
    }
}

CachedWebLine RasterizeWebLine(const char *utf8Text, float fontSizePx, uint32_t defaultRgba)
{
    CachedWebLine out{};
    if (!utf8Text || !utf8Text[0])
        return out;

    int dims[2] = {0, 0};
    uint8_t *rgba = (uint8_t *)MAIN_THREAD_EM_ASM_PTR(
        {
            var text = UTF8ToString($0);
            var fontSize = $1;
            var defRgba = $2 >>> 0;
            var dimsPtr = $3;

            if (!window.__sampFontCanvas) {
                window.__sampFontCanvas = document.createElement('canvas');
            }
            var canvas = window.__sampFontCanvas;
            var ctx = canvas.getContext('2d', { willReadFrequently: true });
            var fontStr = '700 ' + Math.max(10, Math.round(fontSize)) + 'px "Helvetica Neue", Arial, sans-serif';
            ctx.font = fontStr;

            // Parse {RRGGBB} inline color segments
            var defHex = '#' + ((defRgba >>> 8) & 0xFFFFFF).toString(16).padStart(6, '0');
            var defAlpha = (defRgba & 0xFF) / 255.0;
            var segs = [];
            var curColor = defHex;
            var cur = "";
            for (var i = 0; i < text.length; ) {
                if (text[i] === '{' && i + 7 < text.length && text[i + 7] === '}') {
                    var hex = text.substring(i + 1, i + 7);
                    if (/^[0-9a-fA-F]{6}$/.test(hex)) {
                        if (cur.length > 0) segs.push({ t: cur, c: curColor });
                        cur = "";
                        curColor = '#' + hex;
                        i += 8;
                        continue;
                    }
                }
                cur += text[i++];
            }
            if (cur.length > 0) segs.push({ t: cur, c: curColor });
            if (segs.length === 0) return 0;

            var totalW = 0;
            for (var s = 0; s < segs.length; s++) {
                totalW += ctx.measureText(segs[s].t).width;
            }
            var pad = 4;
            var w = Math.min(2048, Math.max(4, Math.ceil(totalW) + pad * 2));
            var h = Math.min(256, Math.max(4, Math.ceil(fontSize * 1.38) + pad * 2));
            if (canvas.width !== w) canvas.width = w;
            if (canvas.height !== h) canvas.height = h;

            ctx.clearRect(0, 0, w, h);
            ctx.font = fontStr;
            ctx.textBaseline = 'top';
            ctx.lineJoin = 'round';
            ctx.lineWidth = Math.max(2, fontSize * 0.14);
            ctx.globalAlpha = defAlpha;

            var penX = pad;
            var penY = pad;
            for (var s = 0; s < segs.length; s++) {
                ctx.strokeStyle = 'rgba(0,0,0,0.92)';
                ctx.strokeText(segs[s].t, penX, penY);
                ctx.fillStyle = segs[s].c;
                ctx.fillText(segs[s].t, penX, penY);
                penX += ctx.measureText(segs[s].t).width;
            }

            var img = ctx.getImageData(0, 0, w, h).data;
            var ptr = _malloc(w * h * 4);
            if (!ptr) return 0;
            if (typeof growMemViews === 'function') growMemViews();
            HEAPU8.set(img, ptr);
            HEAP32[dimsPtr >> 2] = w;
            HEAP32[(dimsPtr >> 2) + 1] = h;
            return ptr;
        },
        utf8Text, (double)fontSizePx, defaultRgba, dims);

    if (!rgba || dims[0] <= 0 || dims[1] <= 0) {
        if (rgba) free(rgba);
        return out;
    }

    int w = dims[0];
    int h = dims[1];
    RwRaster *raster = RwRasterCreate(w, h, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (!raster) {
        free(rgba);
        return out;
    }
    uint8_t *dst = (uint8_t *)RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
    if (dst) {
        int stride = RwRasterGetStride(raster);
        for (int y = 0; y < h; ++y) {
            memcpy(dst + y * stride, rgba + y * w * 4, (size_t)w * 4);
        }
        RwRasterUnlock(raster);
    }
    free(rgba);

    RwTexture *tex = RwTextureCreate(raster);
    if (tex) {
        RwTextureSetFilterMode(tex, rwFILTERLINEAR);
        RwTextureSetAddressing(tex, rwTEXTUREADDRESSCLAMP);
    }
    out.texture = tex;
    out.width = w;
    out.height = h;
    return out;
}

void DrawTexturedQuadWeb(RwTexture *tex, float x1, float y1, float x2, float y2)
{
    if (!tex) return;
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(tex));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

    RwIm2DVertex v[4];
    float recipZ = 1.0f / RwCameraGetNearClipPlane(RwCameraGetCurrentCamera());
    auto setV = [&](int i, float x, float y, float u, float tv) {
        RwIm2DVertexSetScreenX(&v[i], x);
        RwIm2DVertexSetScreenY(&v[i], y);
        RwIm2DVertexSetScreenZ(&v[i], 0.0f);
        RwIm2DVertexSetRecipCameraZ(&v[i], recipZ);
        RwIm2DVertexSetIntRGBA(&v[i], 255, 255, 255, 255);
        RwIm2DVertexSetU(&v[i], u, recipZ);
        RwIm2DVertexSetV(&v[i], tv, recipZ);
    };
    setV(0, x1, y1, 0.0f, 0.0f);
    setV(1, x2, y1, 1.0f, 0.0f);
    setV(2, x2, y2, 1.0f, 1.0f);
    setV(3, x1, y2, 0.0f, 1.0f);
    RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, v, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
}

}  // namespace

extern "C" {

float SampFont_DrawText(float x, float y, float fontSizePx, const char *utf8Text,
                        uint32_t defaultRgba, int align, float maxWidthPx)
{
    (void)maxWidthPx;
    if (!utf8Text || !utf8Text[0])
        return fontSizePx;
    ++g_frameCounter;
    int szKey = (int)std::round(fontSizePx * 2.0f);
    char hdr[32];
    snprintf(hdr, sizeof(hdr), "%d:%08X:", szKey, defaultRgba);
    std::string key(hdr);
    key.append(utf8Text);

    auto it = g_cache.find(key);
    if (it == g_cache.end()) {
        EvictOldEntries();
        CachedWebLine line = RasterizeWebLine(utf8Text, fontSizePx, defaultRgba);
        line.lastUsedFrame = g_frameCounter;
        it = g_cache.emplace(std::move(key), line).first;
    } else {
        it->second.lastUsedFrame = g_frameCounter;
    }
    const auto &e = it->second;
    if (!e.texture)
        return fontSizePx;

    float drawW = (float)e.width;
    if (maxWidthPx > 0.0f && drawW > maxWidthPx)
        drawW = maxWidthPx;

    float drawX = x;
    if (align == SAMP_FONT_ALIGN_CENTER) drawX -= drawW * 0.5f;
    else if (align == SAMP_FONT_ALIGN_RIGHT) drawX -= drawW;

    DrawTexturedQuadWeb(e.texture, drawX, y, drawX + drawW, y + (float)e.height);
    return (float)e.height;
}

struct RwTexture *SampFont_CreateMaterialTextTexture(int widthPx, int heightPx,
                                                     const char *fontName, int fontSizePx,
                                                     bool bold, uint32_t fontColorArgb,
                                                     uint32_t backColorArgb, int align,
                                                     const char *utf8Text)
{
    if (widthPx < 16) widthPx = 16;
    if (heightPx < 16) heightPx = 16;
    if (widthPx > 1024) widthPx = 1024;
    if (heightPx > 1024) heightPx = 1024;
    if (fontSizePx < 6) fontSizePx = 24;
    if (!fontName || !fontName[0]) fontName = "Arial";
    if (!utf8Text) utf8Text = "";

    uint8_t *rgba = (uint8_t *)MAIN_THREAD_EM_ASM_PTR(
        {
            var w = $0;
            var h = $1;
            var fontName = UTF8ToString($2);
            var fontSize = $3;
            var isBold = $4;
            var fontArgb = $5 >>> 0;
            var backArgb = $6 >>> 0;
            var align = $7;
            var text = UTF8ToString($8);

            if (!window.__sampMatCanvas) {
                window.__sampMatCanvas = document.createElement('canvas');
            }
            var canvas = window.__sampMatCanvas;
            canvas.width = w;
            canvas.height = h;
            var ctx = canvas.getContext('2d', { willReadFrequently: true });
            ctx.clearRect(0, 0, w, h);

            var bgA = ((backArgb >>> 24) & 0xFF) / 255.0;
            if (bgA > 0) {
                var bgR = (backArgb >>> 16) & 0xFF;
                var bgG = (backArgb >>> 8) & 0xFF;
                var bgB = backArgb & 0xFF;
                ctx.fillStyle = 'rgba(' + bgR + ',' + bgG + ',' + bgB + ',' + bgA + ')';
                ctx.fillRect(0, 0, w, h);
            }

            var weight = isBold ? '700 ' : '400 ';
            ctx.font = weight + fontSize + 'px "' + fontName + '", Arial, sans-serif';
            ctx.textBaseline = 'top';

            var fgA = ((fontArgb >>> 24) & 0xFF) / 255.0;
            if (fgA <= 0) fgA = 1.0;
            var curColor = '#' + (fontArgb & 0xFFFFFF).toString(16).padStart(6, '0');

            var rawLines = text.split('\n');
            var parsedLines = [];
            for (var li = 0; li < rawLines.length; li++) {
                var line = rawLines[li];
                var segs = [];
                var cur = "";
                for (var i = 0; i < line.length; ) {
                    if (line[i] === '{' && i + 7 < line.length && line[i + 7] === '}') {
                        var hex = line.substring(i + 1, i + 7);
                        if (/^[0-9a-fA-F]{6}$/.test(hex)) {
                            if (cur.length > 0) {
                                var seg = {};
                                seg.t = cur;
                                seg.c = curColor;
                                segs.push(seg);
                            }
                            cur = "";
                            curColor = '#' + hex;
                            i += 8;
                            continue;
                        }
                    }
                    cur += line[i++];
                }
                if (cur.length > 0) {
                    var seg2 = {};
                    seg2.t = cur;
                    seg2.c = curColor;
                    segs.push(seg2);
                }
                parsedLines.push(segs);
            }

            var lineH = Math.ceil(fontSize * 1.18);
            var totalH = parsedLines.length * lineH;
            var y = Math.floor((h - totalH) * 0.5);
            ctx.globalAlpha = fgA;

            for (var li = 0; li < parsedLines.length; li++) {
                var segs = parsedLines[li];
                var lineW = 0;
                for (var s = 0; s < segs.length; s++) {
                    lineW += ctx.measureText(segs[s].t).width;
                }
                var x = 4;
                if (align === 1) x = (w - lineW) * 0.5;
                else if (align === 2) x = w - lineW - 4;
                for (var s = 0; s < segs.length; s++) {
                    ctx.fillStyle = segs[s].c;
                    ctx.fillText(segs[s].t, x, y);
                    x += ctx.measureText(segs[s].t).width;
                }
                y += lineH;
            }
            ctx.globalAlpha = 1.0;

            var img = ctx.getImageData(0, 0, w, h).data;
            var ptr = _malloc(w * h * 4);
            if (!ptr) return 0;
            if (typeof growMemViews === 'function') growMemViews();
            HEAPU8.set(img, ptr);
            return ptr;
        },
        widthPx, heightPx, fontName, fontSizePx, bold ? 1 : 0, fontColorArgb, backColorArgb, align, utf8Text);

    if (!rgba)
        return nullptr;

    RwRaster *raster = RwRasterCreate(widthPx, heightPx, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (!raster) {
        free(rgba);
        return nullptr;
    }
    uint8_t *dst = (uint8_t *)RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
    if (dst) {
        int stride = RwRasterGetStride(raster);
        for (int y = 0; y < heightPx; ++y) {
            std::memcpy(dst + y * stride, rgba + (size_t)y * (size_t)widthPx * 4u, (size_t)widthPx * 4u);
        }
        RwRasterUnlock(raster);
    }
    free(rgba);

    RwTexture *tex = RwTextureCreate(raster);
    if (tex) {
        RwTextureSetFilterMode(tex, rwFILTERLINEAR);
        RwTextureSetAddressing(tex, rwTEXTUREADDRESSCLAMP);
    }
    return tex;
}

void SampFont_Shutdown(void)
{
    for (auto &kv : g_cache) {
        if (kv.second.texture) RwTextureDestroy(kv.second.texture);
    }
    g_cache.clear();
}

}  // extern "C"

#endif  // __EMSCRIPTEN__
