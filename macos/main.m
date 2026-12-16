#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <CoreVideo/CoreVideo.h>
#import <GameController/GameController.h>
#import <MetalKit/MetalKit.h>
#import <QuartzCore/QuartzCore.h>
#import <ImageIO/ImageIO.h>
#include <zlib.h>

#include "mac-paper.h"
// A build-time constant lets the linker drop the pilot and checks from the app.
static const BOOL testing = TSURU_CHECK;

static int positiveInt(const char *text) {
    char *end;
    long value = strtol(text, &end, 10);
    return *end || value<1 || value>INT_MAX ? 0 : (int)value;
}

static void quit(int status) {
    if (!status && NSApp) [NSApp terminate:nil];
    exit(status);
}

#include "../flight.h"
#include "quality.h"
#include "renderer.h"

_Static_assert(sizeof g == 320 + MODELS_SIZE && sizeof g <= 4096, "Invalid Metal constants");
_Static_assert(OFFSET + 256 + MODELS_SIZE + 8*960 == RAW_SIZE, "Invalid paper.h layout");

// The Mac build stores the translated shader alongside the shared tables.
static void assets(void) {
    z_stream z = {0};
    z.next_in = (Bytef *)paper + 2;
    z.avail_in = sizeof paper - 2;
    z.next_out = raw;
    z.avail_out = sizeof raw;
    if (memcmp(paper, "CK", 2) || inflateInit2(&z, -MAX_WBITS) != Z_OK)
        failure(@"Invalid game assets");
    int status = inflate(&z, Z_FINISH);
    inflateEnd(&z);
    if (status != Z_STREAM_END || z.total_out != sizeof raw)
        failure(@"Cannot decompress game assets");
    memcpy(g.gate, raw + OFFSET, sizeof g.gate);
    memcpy(g.model, raw + OFFSET + sizeof g.gate, sizeof g.model);
    tune();
    play(52);
}

// The view passes only mapped keys and the two mouse buttons.
static void press(int code) {
    switch (code) {
        case 'M': mute = !mute; return;
        case 'C': g.calm = 1-g.calm; return;
        case 'R': start(); return;
        case 1: mouse = 1; break;
        case VK_LEFT: case VK_RIGHT: case 'A': case 'D': mouse = 0; break;
    }
    key[code] = 1;
    trigger(code=='P');
}

static void loseFocus(void) {
    if (g.mode==1) g.mode=3;
    memset(key,0,sizeof key);
    stick=0;
}

static void insist(int condition, int code) {
    if (!condition) {
        fprintf(stderr, "TSURU check %d failed at %.4f s, score %.0f\n", code, g.t, g.score);
        exit(code);
    }
}
#include "../simulation.h"
#include "checks.h"
#include "audio.h"
#include "window.h"

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        assets();
        if (testing && (argc!=2 || strcmp(argv[1], "--live-test"))) return checks(argc, argv);
        if (!testing && argc>1 && !strncmp(argv[1], "--", 2)) {
            fputs("Use ./macos/build.sh check to build the command-line checks\n", stderr);
            return 64;
        }
        return runGame();
    }
}
