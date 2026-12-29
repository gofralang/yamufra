#include <raylib.h>
#include <stdbool.h>
#include <time.h>

static bool ya_audio_ready = false;

// Init the raylib audio device once; true when ready.
bool ya_audio_init(void)
{
    if (!ya_audio_ready) {
        InitAudioDevice();
        ya_audio_ready = IsAudioDeviceReady();
    }
    return ya_audio_ready;
}

// Close the audio device.
void ya_audio_close(void)
{
    if (ya_audio_ready) {
        CloseAudioDevice();
        ya_audio_ready = false;
    }
}

// Monotonic milliseconds; GetTime does not tick headless without a window.
long long ya_now_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return -1;
    return (long long)ts.tv_sec * 1000LL + (long long)ts.tv_nsec / 1000000LL;
}

// Filled circle; int ABI because raylib takes a float radius.
void ya_draw_circle(int cx, int cy, int radius, Color color)
{
    DrawCircle((float)cx, (float)cy, (float)radius, color);
}

// Circle outline; same int-ABI rationale as ya_draw_circle.
void ya_draw_circle_lines(int cx, int cy, int radius, Color color)
{
    DrawCircleLines((float)cx, (float)cy, (float)radius, color);
}
