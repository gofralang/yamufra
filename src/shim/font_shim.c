#include <raylib.h>
#include <string.h>

#define YA_GEN_SIZE 48

// Codepoint bootstrap stays in C on purpose: narrow-int stores (filling an
// i32 array) are not supported by the language yet (!< rejects i32 values),
// so a GoFra-built codepoint list cannot cross the FFI boundary today.
// The set is data, not policy: ASCII + Cyrillic + three typographic extras.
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

// Pure trampoline: the LoadFontEx result is dumped byte-for-byte into the
// caller-owned buffer (raylib Font layout, 48 bytes); returns glyphCount
// (0 marks a failed load). Every decision - validity, cleanup, retries,
// rendering - lives on the GoFra side through the IsFontValid/UnloadFont/
// DrawTextEx bindings. long long keeps the C-int/i64 return contract clean.
long long ya_load_font_ex_shim(const char *path, char *out)
{
    ya_init_codepoints();
    Font font = LoadFontEx(path, YA_GEN_SIZE, ya_codepoints, ya_codepoint_count);
    memcpy(out, &font, sizeof(Font));
    return font.glyphCount;
}

// Text-draw trampoline: until the GoFra AArch64 backend grows AAPCS HFA
// marshalling for aggregate arguments (a {f32,f32} Vector2 currently lands
// in a GPR slot and shifts every following argument out of place), the C
// side builds the Vector2 itself. Font bytes come from the caller-owned
// buffer dumped by ya_load_font_ex_shim; scalar-only signature keeps the
// FFI boundary integer-clean.
void ya_draw_font_text(const char *font_bytes, const char *text, int x, int y, int size, Color tint)
{
    if (font_bytes == NULL || text == NULL) return;
    Font font;
    memcpy(&font, font_bytes, sizeof(Font));
    DrawTextEx(font, text, (Vector2){ (float)x, (float)y }, (float)size, 0.0f, tint);
}

// Width-measure trampoline mirroring ya_draw_font_text: the Font mirror is
// rebuilt from the caller-owned byte dump and MeasureTextEx runs on it with
// the same spacing the draw path uses. Rounded pixels come back as long
// long, keeping the C-int/i64 return contract clean (graph trap #12).
long long ya_text_width(const char *font_bytes, const char *text, int size)
{
    if (font_bytes == NULL || text == NULL) return 0;
    Font font;
    memcpy(&font, font_bytes, sizeof(Font));
    // raylib 6.x MeasureTextEx returns a Vector2 size; .x is the pixel width.
    Vector2 sz = MeasureTextEx(font, text, (float)size, 0.0f);
    return (long long)(sz.x + 0.5f);
}
