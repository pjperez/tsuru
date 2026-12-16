// Work in backing pixels, using the same scale for both Metal passes.
// Generation protects a new size or screen from late GPU completions.
enum { FullScale = 16, MinScale = 6 };
typedef struct {
    int w, h, hz, scale;
    int spare;
    double average, backlog;
    unsigned generation;
} Quality;

static void resetQuality(Quality *q, int w, int h, int hz) {
    *q = (Quality){.w=w, .h=h, .hz=hz, .scale=FullScale, .generation=q->generation+1};
}

static NSSize renderSize(const Quality *q) {
    return NSMakeSize(MAX(1,round(q->w*q->scale/(double)FullScale)),
                      MAX(1,round(q->h*q->scale/(double)FullScale)));
}

// Ignore isolated hitches. Recover more slowly than we back off, so scenes
// near the limit do not make the drawable oscillate between two sizes.
static BOOL adapt(Quality *q, double seconds) {
    if (!(seconds>0)) return NO;
    // Do not resize on a scheduling hiccup or while a GPU changes clock.
    // Charge at most half a frame to any individual outlier and let fast
    // frames pay the time back. Lower quality only for sustained overload.
    double load = fmin(seconds*q->hz,1.5);
    int scale = q->scale;
    q->average = q->average ? q->average+(load-q->average)*.04 : load;
    q->backlog = fmax(0,q->backlog+load-1);
    // Estimate cost at the next pixel count before promoting a level.
    double next=(scale+1.)/scale;
    if (scale<FullScale && q->average*next*next<.87) ++q->spare;
    else q->spare=MAX(0,q->spare-2);
    if (q->backlog>=2.5) scale=MAX(MinScale,scale-(q->average>1.3?2:1));
    else if (q->spare>=2*q->hz) ++scale;
    else return NO;
    q->backlog=0;
    q->spare=0;
    if (scale==q->scale) return NO;
    q->scale=scale;
    q->average=0;
    ++q->generation;
    return YES;
}
