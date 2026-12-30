// Track-cover texture pool (Objective-C: needs CoreGraphics/ImageIO for the
// JPEG fallback decoder; see build.sh flags).
//
// Image/Texture aggregates cannot cross the GoFra FFI boundary yet (no sret
// for returns; composites >8B are rejected as arguments), so textures live
// here in a fixed pool addressed by slot number. Slot contract: ya_img_load
// returns slot+1 (>0) or 0 on failure/pool-full; every other entry point
// validates the slot first. Signatures stay scalar-only (AAPCS-clean) and
// returns use long long per the C-int/i64 return contract.
//
// The bundled raylib build decodes PNG natively but rejects JPEG ("Data
// format not supported" from its stb path), so files starting with the JPEG
// magic go through a CoreGraphics decode into RGBA pixels instead. Row order
// of that decode was verified against raylib's own PNG decoder output
// (identical row luminance profiles; no vertical flip needed).

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define YA_COVER_SLOTS 128

static Texture ya_tex_pool[YA_COVER_SLOTS]; // zero-init: id == 0 marks a free slot

// True when the file starts with the JPEG magic (FF D8).
static int ya_is_jpeg(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f == NULL) return 0;
    unsigned char head[2] = {0};
    size_t got = fread(head, 1, 2, f);
    fclose(f);
    return (got == 2 && head[0] == 0xFF && head[1] == 0xD8) ? 1 : 0;
}

// Decode any image CoreGraphics understands into freshly allocated RGBA
// pixels (caller frees with free()). Returns 0 on failure.
static int ya_decode_rgba(const char *path, unsigned char **out_px, int *out_w, int *out_h)
{
    *out_px = NULL;
    *out_w = 0;
    *out_h = 0;

    NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
    if (url == nil) return 0;

    CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)url, NULL);
    if (src == NULL) return 0;

    CGImageRef img = CGImageSourceCreateImageAtIndex(src, 0, NULL);
    CFRelease(src);
    if (img == NULL) return 0;

    size_t w = CGImageGetWidth(img);
    size_t h = CGImageGetHeight(img);
    if (w == 0 || h == 0 || w > 8192 || h > 8192)
    {
        CFRelease(img);
        return 0;
    }

    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(NULL, w, h, 8, w * 4, cs,
                                             kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    if (ctx == NULL)
    {
        CFRelease(img);
        return 0;
    }

    CGContextDrawImage(ctx, CGRectMake(0, 0, (float)w, (float)h), img);

    const unsigned char *sp = (const unsigned char *)CGBitmapContextGetData(ctx);
    unsigned char *dp = (unsigned char *)malloc(w * h * 4);
    if (dp != NULL && sp != NULL) memcpy(dp, sp, w * h * 4);

    CGContextRelease(ctx);
    CFRelease(img);

    if (dp == NULL) return 0;
    *out_px = dp;
    *out_w = (int)w;
    *out_h = (int)h;
    return 1;
}

// Load a file into the pool; returns slot+1 or 0 (decode failure / pool full).
long long ya_img_load(const char *path)
{
    if (path == NULL) return 0;

    int slot = -1;
    for (int i = 0; i < YA_COVER_SLOTS; i++)
    {
        if (ya_tex_pool[i].id == 0)
        {
            slot = i;
            break;
        }
    }
    if (slot < 0) return 0; // pool full

    Texture t = {0};
    if (ya_is_jpeg(path))
    {
        unsigned char *px = NULL;
        int w = 0, h = 0;
        if (ya_decode_rgba(path, &px, &w, &h))
        {
            Image im = {0};
            im.data = px;
            im.width = w;
            im.height = h;
            im.mipmaps = 1;
            im.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
            t = LoadTextureFromImage(im);
            UnloadImage(im); // RL_FREE == free(px); the GPU copy stays valid
        }
    }
    else
    {
        t = LoadTexture(path); // native decoders (PNG, BMP, ...)
    }

    if (t.id == 0) return 0;
    ya_tex_pool[slot] = t;
    return slot + 1;
}

// Pixel dimensions of a pooled texture; 0 when the slot is invalid.
long long ya_img_w(long long slot)
{
    if (slot <= 0 || slot > YA_COVER_SLOTS) return 0;
    return (long long)ya_tex_pool[slot - 1].width;
}

long long ya_img_h(long long slot)
{
    if (slot <= 0 || slot > YA_COVER_SLOTS) return 0;
    return (long long)ya_tex_pool[slot - 1].height;
}

// Draw a pooled texture stretched into the (x, y, w, h) rect.
void ya_img_draw_scaled(long long slot, int x, int y, int w, int h)
{
    if (slot <= 0 || slot > YA_COVER_SLOTS || w <= 0 || h <= 0) return;

    Texture t = ya_tex_pool[slot - 1];
    if (t.id == 0) return;

    Rectangle src = {0.0f, 0.0f, (float)t.width, (float)t.height};
    Rectangle dst = {(float)x, (float)y, (float)w, (float)h};
    DrawTexturePro(t, src, dst, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
}

// Release every pooled texture (shutdown; keeps the GL context alive).
void ya_img_unload_all(void)
{
    for (int i = 0; i < YA_COVER_SLOTS; i++)
    {
        if (ya_tex_pool[i].id != 0)
        {
            UnloadTexture(ya_tex_pool[i]);
            ya_tex_pool[i] = (Texture){0};
        }
    }
}
