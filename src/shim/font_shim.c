#include <raylib.h>
#include <stdlib.h>

#define YA_GEN_SIZE 48

static int ya_codepoints[768];
static int ya_codepoint_count = 0;

static void ya_init_codepoints(void)
{
    if (ya_codepoint_count > 0) return;

    for (int c = 32; c <= 126; c++) ya_codepoints[ya_codepoint_count++] = c;

    for (int c = 0x0400; c <= 0x04FF; c++) ya_codepoints[ya_codepoint_count++] = c;

    ya_codepoints[ya_codepoint_count++] = 0x2013;
    ya_codepoints[ya_codepoint_count++] = 0x2014;
    ya_codepoints[ya_codepoint_count++] = 0x00B7;
}

// Load a TTF with explicit ASCII+Cyrillic codepoints; the ~48-byte Font struct hides behind a heap handle (FFI limit); NULL on failure.
void *ya_font_load(const char *path)
{
    ya_init_codepoints();

    Font font = LoadFontEx(path, YA_GEN_SIZE, ya_codepoints, ya_codepoint_count);
    if (!IsFontValid(font)) {
        TraceLog(LOG_WARNING, "[ya-shim] failed to load font '%s'", path);
        UnloadFont(font);
        return NULL;
    }

    Font *held = (Font *)malloc(sizeof(Font));
    if (held == NULL) {
        UnloadFont(font);
        return NULL;
    }
    *held = font;

    TraceLog(LOG_INFO,
             "[ya-shim] loaded '%s': baseSize=%d glyphs=%d index('Ya-cy')=%d",
             path, held->baseSize, held->glyphCount, GetGlyphIndex(*held, 0x042F));
    return held;
}

// Unload and free the font handle.
void ya_font_unload(void *font)
{
    if (font == NULL) return;
    UnloadFont(*(Font *)font);
    free(font);
}

// DrawTextEx at pixel coordinates with zero letter spacing.
void ya_draw_text(void *font, const char *text, float x, float y, float size, Color tint)
{
    if (font == NULL || text == NULL) return;
    DrawTextEx(*(Font *)font, text, (Vector2){ x, y }, size, 0.0f, tint);
}
