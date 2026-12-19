// Crisp TrueType text renderer for SA-MP 0.3.7 on macOS using CoreText + RenderWare RwTexture.
// Supports full UTF-8 (including Cyrillic/Russian), {RRGGBB} inline color tags,
// black outline + drop shadow, and an LRU GPU texture cache for 120 FPS performance.

#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>

#include "samp_font_macos.h"

#include <rwcore.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct CachedGlyphLine {
    RwTexture *texture = nullptr;
    int width = 0;
    int height = 0;
    uint64_t lastUsedFrame = 0;
};

constexpr size_t kMaxCacheEntries = 256;
std::unordered_map<std::string, CachedGlyphLine> g_cache;
uint64_t g_frameCounter = 0;

struct ColorRun {
    std::string utf8;
    uint32_t rgba;
};

std::vector<ColorRun> ParseSampColors(const char *text, uint32_t defaultRgba)
{
    std::vector<ColorRun> runs;
    if (!text || !text[0])
        return runs;

    uint32_t curRgba = defaultRgba;
    std::string cur;
    size_t len = std::strlen(text);

    for (size_t i = 0; i < len; ++i) {
        if (text[i] == '{' && i + 7 < len && text[i + 7] == '}') {
            bool hex = true;
            for (size_t k = 1; k <= 6; ++k) {
                char c = text[i + k];
                if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
                    hex = false;
                    break;
                }
            }
            if (hex) {
                if (!cur.empty()) {
                    runs.push_back({cur, curRgba});
                    cur.clear();
                }
                char buf[7];
                std::memcpy(buf, text + i + 1, 6);
                buf[6] = '\0';
                unsigned long rgb = std::strtoul(buf, nullptr, 16);
                uint8_t a = (uint8_t)(defaultRgba & 0xFFu);
                curRgba = ((uint32_t)rgb << 8) | a;
                i += 7;
                continue;
            }
        }
        cur.push_back(text[i]);
    }
    if (!cur.empty()) {
        runs.push_back({cur, curRgba});
    }
    return runs;
}

void EvictOldestIfNeeded()
{
    if (g_cache.size() < kMaxCacheEntries)
        return;
    auto oldest = g_cache.begin();
    for (auto it = g_cache.begin(); it != g_cache.end(); ++it) {
        if (it->second.lastUsedFrame < oldest->second.lastUsedFrame)
            oldest = it;
    }
    if (oldest != g_cache.end()) {
        if (oldest->second.texture) {
            RwTextureDestroy(oldest->second.texture);
        }
        g_cache.erase(oldest);
    }
}

NSFont *GetSampFont(float sizePx)
{
    NSFont *f = [NSFont fontWithName:@"Arial-BoldMT" size:sizePx];
    if (!f)
        f = [NSFont boldSystemFontOfSize:sizePx];
    return f;
}

CachedGlyphLine RasterizeLine(const char *utf8Text, float fontSizePx, uint32_t defaultRgba, float maxWidthPx)
{
    CachedGlyphLine out;
    @autoreleasepool {
        auto runs = ParseSampColors(utf8Text, defaultRgba);
        if (runs.empty())
            return out;

        NSFont *font = GetSampFont(fontSizePx);
        NSMutableAttributedString *attr = [[NSMutableAttributedString alloc] init];
        NSMutableAttributedString *outlineAttr = [[NSMutableAttributedString alloc] init];

        NSColor *black = [NSColor colorWithSRGBRed:0.0 green:0.0 blue:0.0 alpha:0.95];

        for (const auto &run : runs) {
            NSString *ns = [[NSString alloc] initWithBytes:run.utf8.data()
                                                    length:run.utf8.size()
                                                  encoding:NSUTF8StringEncoding];
            if (!ns || ns.length == 0)
                continue;

            CGFloat r = ((run.rgba >> 24) & 0xFF) / 255.0;
            CGFloat g = ((run.rgba >> 16) & 0xFF) / 255.0;
            CGFloat b = ((run.rgba >> 8) & 0xFF) / 255.0;
            CGFloat a = (run.rgba & 0xFF) / 255.0;
            NSColor *fg = [NSColor colorWithSRGBRed:r green:g blue:b alpha:a];

            NSDictionary *fgDict = @{
                NSFontAttributeName: font,
                NSForegroundColorAttributeName: fg,
            };
            NSDictionary *bgDict = @{
                NSFontAttributeName: font,
                NSForegroundColorAttributeName: black,
            };
            [attr appendAttributedString:[[NSAttributedString alloc] initWithString:ns attributes:fgDict]];
            [outlineAttr appendAttributedString:[[NSAttributedString alloc] initWithString:ns attributes:bgDict]];
        }

        if (attr.length == 0)
            return out;

        CTLineRef fgLine = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attr);
        CTLineRef bgLine = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)outlineAttr);

        CGFloat ascent = 0, descent = 0, leading = 0;
        double lineW = CTLineGetTypographicBounds(fgLine, &ascent, &descent, &leading);

        int pad = 3;
        int w = (int)std::ceil(lineW) + pad * 2;
        if (maxWidthPx > 16.0f && w > (int)maxWidthPx)
            w = (int)maxWidthPx;
        int h = (int)std::ceil(ascent + descent) + pad * 2;
        if (w < 4) w = 4;
        if (h < 4) h = 4;
        if (w > 2048) w = 2048;
        if (h > 256) h = 256;

        std::vector<uint8_t> pixels((size_t)w * (size_t)h * 4u, 0u);
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(
            pixels.data(), (size_t)w, (size_t)h, 8, (size_t)w * 4u, cs,
            kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(cs);

        if (ctx) {
            CGContextSetAllowsAntialiasing(ctx, true);
            CGContextSetShouldAntialias(ctx, true);
            CGContextSetAllowsFontSmoothing(ctx, false);

            CGFloat baseY = std::ceil(descent) + pad;

            // Crisp 1px black outline + drop shadow (classic SA-MP look)
            static const int kOffsets[][2] = {
                {-1, 0}, {1, 0}, {0, -1}, {0, 1},
                {-1, -1}, {1, -1}, {-1, 1}, {1, 1},
                {1, -2}, {2, -2}
            };
            for (const auto &off : kOffsets) {
                CGContextSetTextPosition(ctx, (CGFloat)(pad + off[0]), baseY + (CGFloat)off[1]);
                CTLineDraw(bgLine, ctx);
            }

            // Foreground colored text
            CGContextSetTextPosition(ctx, (CGFloat)pad, baseY);
            CTLineDraw(fgLine, ctx);

            CGContextRelease(ctx);
        }

        CFRelease(fgLine);
        CFRelease(bgLine);

        // Unpremultiply alpha for RenderWare SRCALPHA / INVSRCALPHA blending
        for (size_t i = 0; i < pixels.size(); i += 4) {
            uint8_t a = pixels[i + 3];
            if (a > 0 && a < 255) {
                pixels[i + 0] = (uint8_t)std::min(255u, ((uint32_t)pixels[i + 0] * 255u) / a);
                pixels[i + 1] = (uint8_t)std::min(255u, ((uint32_t)pixels[i + 1] * 255u) / a);
                pixels[i + 2] = (uint8_t)std::min(255u, ((uint32_t)pixels[i + 2] * 255u) / a);
            }
        }

        RwRaster *raster = RwRasterCreate(w, h, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
        if (raster) {
            RwUInt8 *dst = RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
            if (dst) {
                int stride = raster->stride > 0 ? raster->stride : w * 4;
                for (int row = 0; row < h; ++row) {
                    std::memcpy(dst + (size_t)row * (size_t)stride,
                                pixels.data() + (size_t)row * (size_t)w * 4u,
                                (size_t)w * 4u);
                }
                RwRasterUnlock(raster);
            }
            RwTexture *tex = RwTextureCreate(raster);
            if (tex) {
                RwTextureSetFilterMode(tex, rwFILTERLINEAR);
                RwTextureSetAddressing(tex, rwTEXTUREADDRESSCLAMP);
                out.texture = tex;
                out.width = w;
                out.height = h;
            } else {
                RwRasterDestroy(raster);
            }
        }
    }
    return out;
}

void DrawTexturedQuad(RwTexture *tex, float x1, float y1, float x2, float y2)
{
    if (!tex || !tex->raster)
        return;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, tex->raster);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    RwIm2DVertex verts[4];
    float z = 0.0f;
    float rhw = 1.0f;
    RwUInt32 white = 0xFFFFFFFFu;

    RwIm2DVertexSetScreenX(&verts[0], x1);
    RwIm2DVertexSetScreenY(&verts[0], y1);
    RwIm2DVertexSetScreenZ(&verts[0], z);
    RwIm2DVertexSetRecipCameraZ(&verts[0], rhw);
    RwIm2DVertexSetU(&verts[0], 0.0f, rhw);
    RwIm2DVertexSetV(&verts[0], 0.0f, rhw);
    RwIm2DVertexSetIntRGBA(&verts[0], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&verts[1], x2);
    RwIm2DVertexSetScreenY(&verts[1], y1);
    RwIm2DVertexSetScreenZ(&verts[1], z);
    RwIm2DVertexSetRecipCameraZ(&verts[1], rhw);
    RwIm2DVertexSetU(&verts[1], 1.0f, rhw);
    RwIm2DVertexSetV(&verts[1], 0.0f, rhw);
    RwIm2DVertexSetIntRGBA(&verts[1], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&verts[2], x1);
    RwIm2DVertexSetScreenY(&verts[2], y2);
    RwIm2DVertexSetScreenZ(&verts[2], z);
    RwIm2DVertexSetRecipCameraZ(&verts[2], rhw);
    RwIm2DVertexSetU(&verts[2], 0.0f, rhw);
    RwIm2DVertexSetV(&verts[2], 1.0f, rhw);
    RwIm2DVertexSetIntRGBA(&verts[2], 255, 255, 255, 255);

    RwIm2DVertexSetScreenX(&verts[3], x2);
    RwIm2DVertexSetScreenY(&verts[3], y2);
    RwIm2DVertexSetScreenZ(&verts[3], z);
    RwIm2DVertexSetRecipCameraZ(&verts[3], rhw);
    RwIm2DVertexSetU(&verts[3], 1.0f, rhw);
    RwIm2DVertexSetV(&verts[3], 1.0f, rhw);
    RwIm2DVertexSetIntRGBA(&verts[3], 255, 255, 255, 255);

    (void)white;
    RwIm2DRenderPrimitive(rwPRIMTYPETRISTRIP, verts, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
}

}  // namespace

extern "C" {

float SampFont_DrawText(float x, float y, float fontSizePx, const char *utf8Text,
                        uint32_t defaultRgba, int align, float maxWidthPx)
{
    if (!utf8Text || !utf8Text[0])
        return fontSizePx;

    ++g_frameCounter;
    int sizeKey = (int)std::lround(fontSizePx * 2.0f);
    int maxWKey = (int)std::lround(maxWidthPx);

    char prefix[64];
    std::snprintf(prefix, sizeof(prefix), "%d|%08x|%d|", sizeKey, defaultRgba, maxWKey);
    std::string key(prefix);
    key.append(utf8Text);

    auto it = g_cache.find(key);
    if (it == g_cache.end()) {
        EvictOldestIfNeeded();
        CachedGlyphLine line = RasterizeLine(utf8Text, fontSizePx, defaultRgba, maxWidthPx);
        line.lastUsedFrame = g_frameCounter;
        it = g_cache.emplace(std::move(key), line).first;
    } else {
        it->second.lastUsedFrame = g_frameCounter;
    }

    const auto &entry = it->second;
    if (!entry.texture)
        return fontSizePx;

    float drawX = x;
    if (align == SAMP_FONT_ALIGN_CENTER) {
        drawX -= entry.width * 0.5f;
    } else if (align == SAMP_FONT_ALIGN_RIGHT) {
        drawX -= (float)entry.width;
    }

    DrawTexturedQuad(entry.texture, drawX, y, drawX + (float)entry.width, y + (float)entry.height);
    return (float)entry.height;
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
    if (!utf8Text) utf8Text = "";

    @autoreleasepool {
        std::vector<uint8_t> pixels((size_t)widthPx * (size_t)heightPx * 4u, 0);
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(
            pixels.data(), (size_t)widthPx, (size_t)heightPx, 8, (size_t)widthPx * 4u, cs,
            kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(cs);
        if (!ctx)
            return nullptr;

        // Fill background (SA-MP backColorArgb is 0xAARRGGBB)
        CGFloat bgA = ((backColorArgb >> 24) & 0xFF) / 255.0;
        CGFloat bgR = ((backColorArgb >> 16) & 0xFF) / 255.0;
        CGFloat bgG = ((backColorArgb >> 8) & 0xFF) / 255.0;
        CGFloat bgB = (backColorArgb & 0xFF) / 255.0;
        if (bgA > 0.0) {
            CGContextSetRGBFillColor(ctx, bgR, bgG, bgB, bgA);
            CGContextFillRect(ctx, CGRectMake(0, 0, widthPx, heightPx));
        }

        // Resolve font
        NSFont *font = nil;
        if (fontName && fontName[0]) {
            NSString *nsFontName = [NSString stringWithUTF8String:fontName];
            if (nsFontName) {
                font = [NSFont fontWithName:nsFontName size:(CGFloat)fontSizePx];
                if (font && bold) {
                    NSFont *bf = [[NSFontManager sharedFontManager] convertFont:font toHaveTrait:NSBoldFontMask];
                    if (bf) font = bf;
                }
            }
        }
        if (!font) {
            font = bold ? [NSFont fontWithName:@"Arial-BoldMT" size:(CGFloat)fontSizePx]
                        : [NSFont fontWithName:@"ArialMT" size:(CGFloat)fontSizePx];
        }
        if (!font) {
            font = bold ? [NSFont boldSystemFontOfSize:(CGFloat)fontSizePx]
                        : [NSFont systemFontOfSize:(CGFloat)fontSizePx];
        }

        // Convert fontColorArgb (0xAARRGGBB) -> RGBA (0xRRGGBBAA) for ParseSampColors
        uint32_t defaultRgba = ((fontColorArgb & 0x00FFFFFFu) << 8) | ((fontColorArgb >> 24) & 0xFFu);
        if ((defaultRgba & 0xFFu) == 0)
            defaultRgba |= 0xFFu;

        // Split by '\n' while carrying active {RRGGBB} color across lines
        std::vector<std::string> lines;
        {
            const char *p = utf8Text;
            const char *start = p;
            while (*p) {
                if (*p == '\n') {
                    lines.emplace_back(start, (size_t)(p - start));
                    start = p + 1;
                }
                ++p;
            }
            lines.emplace_back(start, (size_t)(p - start));
        }

        std::vector<CTLineRef> ctLines;
        std::vector<double> lineWidths;
        std::vector<CGFloat> lineHeights;
        std::vector<CGFloat> lineDescents;
        uint32_t carryRgba = defaultRgba;
        CGFloat totalHeight = 0.0;

        for (const auto &lineStr : lines) {
            auto runs = ParseSampColors(lineStr.c_str(), carryRgba);
            if (!runs.empty())
                carryRgba = runs.back().rgba;
            NSMutableAttributedString *attr = [[NSMutableAttributedString alloc] init];
            for (const auto &run : runs) {
                NSString *ns = [[NSString alloc] initWithBytes:run.utf8.data()
                                                        length:run.utf8.size()
                                                      encoding:NSUTF8StringEncoding];
                if (!ns || ns.length == 0)
                    continue;
                CGFloat r = ((run.rgba >> 24) & 0xFF) / 255.0;
                CGFloat g = ((run.rgba >> 16) & 0xFF) / 255.0;
                CGFloat b = ((run.rgba >> 8) & 0xFF) / 255.0;
                CGFloat a = (run.rgba & 0xFF) / 255.0;
                NSColor *fg = [NSColor colorWithSRGBRed:r green:g blue:b alpha:a];
                NSDictionary *dict = @{ NSFontAttributeName: font, NSForegroundColorAttributeName: fg };
                [attr appendAttributedString:[[NSAttributedString alloc] initWithString:ns attributes:dict]];
            }
            if (attr.length == 0) {
                NSDictionary *dict = @{ NSFontAttributeName: font };
                [attr appendAttributedString:[[NSAttributedString alloc] initWithString:@" " attributes:dict]];
            }
            CTLineRef ctLine = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)attr);
            CGFloat asc = 0, desc = 0, lead = 0;
            double lw = CTLineGetTypographicBounds(ctLine, &asc, &desc, &lead);
            CGFloat lh = std::max<CGFloat>(asc + desc + lead, (CGFloat)fontSizePx * 1.15);
            ctLines.push_back(ctLine);
            lineWidths.push_back(lw);
            lineHeights.push_back(lh);
            lineDescents.push_back(desc);
            totalHeight += lh;
        }

        // CoreGraphics origin is bottom-left; center vertically
        CGFloat curTop = ((CGFloat)heightPx + totalHeight) * 0.5;
        CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
        for (size_t i = 0; i < ctLines.size(); ++i) {
            curTop -= lineHeights[i];
            CGFloat drawX = 4.0;
            if (align == SAMP_FONT_ALIGN_CENTER) {
                drawX = ((CGFloat)widthPx - (CGFloat)lineWidths[i]) * 0.5;
            } else if (align == SAMP_FONT_ALIGN_RIGHT) {
                drawX = (CGFloat)widthPx - (CGFloat)lineWidths[i] - 4.0;
            }
            CGContextSetTextPosition(ctx, drawX, curTop + lineDescents[i]);
            CTLineDraw(ctLines[i], ctx);
            CFRelease(ctLines[i]);
        }

        CGContextRelease(ctx);

        // Un-premultiply alpha for RenderWare 8888 texture
        for (size_t i = 0; i < pixels.size(); i += 4) {
            uint8_t a = pixels[i + 3];
            if (a > 0 && a < 255) {
                pixels[i + 0] = (uint8_t)std::min(255, (int)pixels[i + 0] * 255 / a);
                pixels[i + 1] = (uint8_t)std::min(255, (int)pixels[i + 1] * 255 / a);
                pixels[i + 2] = (uint8_t)std::min(255, (int)pixels[i + 2] * 255 / a);
            }
        }

        RwRaster *raster = RwRasterCreate(widthPx, heightPx, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
        if (!raster)
            return nullptr;
        uint8_t *dst = (uint8_t *)RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
        if (dst) {
            int stride = RwRasterGetStride(raster);
            for (int y = 0; y < heightPx; ++y) {
                std::memcpy(dst + y * stride, pixels.data() + (size_t)y * (size_t)widthPx * 4u, (size_t)widthPx * 4u);
            }
            RwRasterUnlock(raster);
        }
        RwTexture *tex = RwTextureCreate(raster);
        if (tex) {
            RwTextureSetFilterMode(tex, rwFILTERLINEAR);
            RwTextureSetAddressing(tex, rwTEXTUREADDRESSCLAMP);
        }
        return tex;
    }
}

void SampFont_Shutdown(void)
{
    for (auto &kv : g_cache) {
        if (kv.second.texture) {
            RwTextureDestroy(kv.second.texture);
        }
    }
    g_cache.clear();
}

bool SampMacOS_SaveWindowScreenshot(const char *pngPath)
{
    if (!pngPath || !pngPath[0])
        return false;
    @autoreleasepool {
        NSWindow *win = [NSApp keyWindow];
        if (!win) win = [NSApp mainWindow];
        if (!win) {
            NSArray<NSWindow *> *wins = [NSApp windows];
            if (wins.count > 0) win = wins.firstObject;
        }
        NSInteger winNum = win ? [win windowNumber] : 0;
        NSString *outPath = [NSString stringWithUTF8String:pngPath];
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
            NSTask *task = [[NSTask alloc] init];
            task.executableURL = [NSURL fileURLWithPath:@"/usr/sbin/screencapture"];
            if (winNum > 0) {
                task.arguments = @[ @"-x", @"-o", @"-l", [NSString stringWithFormat:@"%ld", (long)winNum], outPath ];
            } else {
                task.arguments = @[ @"-x", outPath ];
            }
            NSError *err = nil;
            [task launchAndReturnError:&err];
        });
        return true;
    }
}

}  // extern "C"
