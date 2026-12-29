#import <AVFoundation/AVFoundation.h>
#include <stdbool.h>

static AVAudioPlayer *ya_player = nil;
static double ya_volume = 1.0;
static double ya_rate = 1.0;
static bool ya_finished = false;

@interface YaFinishDelegate : NSObject <AVAudioPlayerDelegate>
@end

@implementation YaFinishDelegate
- (void)audioPlayerDidFinishPlaying:(AVAudioPlayer *)player successfully:(BOOL)flag
{
    (void)player;
    (void)flag;
    ya_finished = true;
}
@end

static YaFinishDelegate *ya_delegate = nil;

// Create the AVAudioPlayer slot for an MP3; applies stored volume/rate; 0 ok / -1 fail.
long long ya_music_load(const char *path)
{
    @autoreleasepool {
        ya_player = nil;
        ya_finished = false;
        if (path == NULL) return -1;
        NSString *nsPath = [NSString stringWithUTF8String:path];
        if (nsPath == nil) return -1;
        NSURL *url = [NSURL fileURLWithPath:nsPath];
        if (url == nil) return -1;
        NSError *err = nil;
        AVAudioPlayer *p = [[AVAudioPlayer alloc] initWithContentsOfURL:url error:&err];
        if (p == nil) return -1;
        if (ya_delegate == nil) ya_delegate = [[YaFinishDelegate alloc] init];
        p.delegate = ya_delegate;
        p.numberOfLoops = 0;
        // AVAudioPlayer silently ignores .rate unless enableRate is set
        // (verified by probe: content/wall ratio stayed 1.0 without it,
        // became exact 2.0/0.5 with it — including live switches).
        p.enableRate = YES;
        p.volume = (float)ya_volume;
        p.rate = (float)ya_rate;
        [p prepareToPlay];
        ya_player = p;
        return 0;
    }
}

// Stop and release the player.
void ya_music_unload(void)
{
    if (ya_player) {
        [ya_player stop];
        ya_player = nil;
        ya_finished = false;
    }
}

// No-op: AVAudioPlayer runs on its own thread.
void ya_music_update(void)
{

}

// Play; rewinds to 0 after a natural finish.
void ya_music_play(void)
{
    if (!ya_player) return;
    if (ya_finished) {
        ya_player.currentTime = 0;
        ya_finished = false;
    }
    [ya_player play];
}

// Pause, keeping the position.
void ya_music_pause(void)
{
    if (ya_player) [ya_player pause];
}

// Resume playing.
void ya_music_resume(void)
{
    if (ya_player) [ya_player play];
}

// Stop and rewind to 0.
void ya_music_stop(void)
{
    if (ya_player) {
        [ya_player stop];
        ya_player.currentTime = 0;
        ya_finished = false;
    }
}

// Position in seconds; pinned to duration after a natural finish (raylib-compatible end semantics).
float ya_music_pos(void)
{
    if (!ya_player) return 0.0f;
    if (ya_finished) return (float)ya_player.duration;
    return (float)ya_player.currentTime;
}

// Duration in seconds.
float ya_music_len(void)
{
    return ya_player ? (float)ya_player.duration : 0.0f;
}

// Playing now; false after a natural finish.
bool ya_music_is_playing(void)
{
    if (!ya_player || ya_finished) return false;
    return [ya_player isPlaying];
}

// Seek, clamped to [0, duration].
void ya_music_seek(float sec)
{
    if (!ya_player) return;
    double t = (double)sec;
    if (t < 0.0) t = 0.0;
    if (t > ya_player.duration) t = ya_player.duration;
    ya_player.currentTime = t;
    ya_finished = false;
}

// Volume [0..1], clamped and remembered for future loads.
void ya_set_volume(double v)
{
    if (v < 0.0) v = 0.0;
    if (v > 1.0) v = 1.0;
    ya_volume = v;
    if (ya_player) ya_player.volume = (float)v;
}

// Current remembered volume.
double ya_get_volume(void)
{
    return ya_volume;
}

// Playback rate [0.25..2], clamped and remembered for future loads.
void ya_set_rate(double r)
{
    if (r < 0.25) r = 0.25;
    if (r > 2.0) r = 2.0;
    ya_rate = r;
    if (ya_player) ya_player.rate = (float)r;
}

// Current remembered rate.
double ya_get_rate(void)
{
    return ya_rate;
}
