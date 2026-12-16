// Deterministic offscreen checks. The scripted player presses the game's own
// keys. It has no access to the score, collision detection or camera.
static void checkSimulation(void) {
    sim();
    for (int i = 0; i < pos; i += 4)
        printf("%d Hz, pilot %d: %d/40 (%d steps)\n", runs[i], runs[i+1], runs[i+2], runs[i+3]);
    start();
    press('A');
    for (int i=0; i<10; i++) step(1.f/60);
    insist(g.x<-.7f, 41);
    key['A']=0;
    press(VK_RIGHT); press(VK_SPACE);
    for (int i=0; i<12; i++) step(1.f/60);
    insist(g.bank>.5f && g.dive>.6f, 42);
    key[VK_RIGHT]=key[VK_SPACE]=0;
    for (int i=0; i<12; i++) step(1.f/60);
    insist(g.dive<.3f, 43);
    press('P'); insist(g.mode==3, 44);
    press('P'); insist(g.mode==1, 45);
    target=-8; press(1);
    for (int i=0; i<12; i++) step(1.f/60);
    insist(g.bank<-.5f && g.dive>.6f, 46);
    key[1]=0; press('R');
    insist(g.t==0 && g.dive==0 && !g.score && g.best==40, 47);
    press('D'); loseFocus(); insist(g.mode==3 && !key['D'], 50);
    press(13); press('M'); press('C'); insist(g.mode==1 && mute && g.calm, 51);
    Quality q = {0};
    resetQuality(&q,5120,2880,120);
    insist(!adapt(&q,.012) && !adapt(&q,.005) && q.scale==FullScale,70);
    for (int i=0; i<200; i++) adapt(&q,.016);
    insist(q.scale==MinScale && NSEqualSizes(renderSize(&q),NSMakeSize(1920,1080)),71);
    for (int i=0; i<240*(FullScale-MinScale+1); i++) adapt(&q,.004);
    insist(q.scale==FullScale && NSEqualSizes(renderSize(&q),NSMakeSize(5120,2880)),72);
    resetQuality(&q,3840,2160,60);
    for (int i=0; i<200; i++) adapt(&q,.012);
    insist(q.scale==FullScale,73);
    adapt(&q,.019); adapt(&q,.019);
    insist(q.scale==FullScale,76);
    for (int i=0; i<10; ++i) adapt(&q,.021);
    insist(q.scale==FullScale-1,79);
    for (int i=0; i<240; ++i) adapt(&q,.012);
    insist(q.scale==FullScale,77);
    puts("Simulation, pad, keyboard, mouse, pause, restart, focus, mute, calm, adaptive rendering OK");
}

static void checkMusic(void) {
    short samples[800];
    double energy=0, stereo=0, block=0, quietest=1;
    int peak=0;
    start();
    for (int tick=0; tick<120*106; tick++) {
        pilot(1);
        mix(samples,400);
        step(1.f/120);
        for (int i=0; i<800; ++i) {
            double a=samples[i]/32768.;
            block+=a*a;
            peak=MAX(peak,abs(samples[i]));
            if (i%2) stereo+=fabs(a-samples[i-1]/32768.);
        }
        if ((tick+1)%120==0) {
            quietest=MIN(quietest, block/96000);
            energy+=block;
            block=0;
        }
    }
    insist(g.mode==2 && g.score==40 && stereo>100 && peak>1000 && peak<32767 && quietest>1e-8, 52);
    printf("106 s, 48 kHz stereo: peak %.1f dBFS, RMS %.1f dBFS, quietest second %.1f dBFS\n",
           20*log10(peak/32768.), 10*log10(energy/(96000*106)), 10*log10(quietest));
    press('M');
    for (int i=0; i<30; ++i) mix(samples,400);
    for (int i=0; i<800; ++i) insist(samples[i]==0, 53);
    press('M'); mix(samples,400);
    insist(volume>.5f, 54);
}

static void savePNG(id<MTLTexture> output, NSString *path) {
    NSUInteger w=output.width, h=output.height;
    NSMutableData *bgra=[NSMutableData dataWithLength:w*h*4];
    [output getBytes:bgra.mutableBytes bytesPerRow:w*4 fromRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0];
    CGDataProviderRef data=CGDataProviderCreateWithCFData((__bridge CFDataRef)bgra);
    CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image=CGImageCreate(w,h,8,32,w*4,space,kCGBitmapByteOrder32Little|kCGImageAlphaNoneSkipFirst,
                                   data,NULL,false,kCGRenderingIntentDefault);
    NSURL *url=[NSURL fileURLWithPath:path];
    CGImageDestinationRef file=CGImageDestinationCreateWithURL((__bridge CFURLRef)url,CFSTR("public.png"),1,NULL);
    insist(file!=NULL && image!=NULL, 55);
    CGImageDestinationAddImage(file,image,NULL);
    insist(CGImageDestinationFinalize(file), 56);
    CFRelease(file);
    CGImageRelease(image);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(data);
}

static int compareDuration(const void *a, const void *b) {
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}

// Count actual output textures. A scale setting alone cannot prove that the
// view ended its full-screen transition with the expected backing size.
typedef struct {
    struct { NSUInteger w,h; int count; } sizes[32];
    int used, other;
} FrameSizes;

static void measureFrame(FrameSizes *stats, NSUInteger w, NSUInteger h) {
    for (int i=0; i<stats->used; ++i) {
        if (stats->sizes[i].w==w && stats->sizes[i].h==h) {
            ++stats->sizes[i].count;
            return;
        }
    }
    if (stats->used==32) { ++stats->other; return; }
    stats->sizes[stats->used++]=(typeof(stats->sizes[0])){w,h,1};
}

static void resolutions(const FrameSizes *stats) {
    for (int i=0; i<stats->used; ++i) {
        printf("%lu x %lu at %lux MSAA: %d frames\n",(unsigned long)stats->sizes[i].w,
               (unsigned long)stats->sizes[i].h,(unsigned long)samples,stats->sizes[i].count);
    }
    if (stats->other) printf("Other sizes: %d frames\n",stats->other);
}

static double timing(const char *label, double *ms, int count, double hz) {
    double threshold=1000./hz+.5;
    insist(count>0, 57);
    double sum=0;
    int over=0;
    for (int i=0; i<count; i++) {
        sum+=ms[i];
        if (ms[i]>threshold) ++over;
    }
    qsort(ms,count,sizeof *ms,compareDuration);
    double fps=1000*count/sum;
    printf("%s (%d frames): %.2f fps, median %.3f ms, p95 %.3f, p99 %.3f, max %.3f, >%.2f ms %d\n",
           label,count,fps,ms[count/2],ms[count*95/100],ms[count*99/100],ms[count-1],threshold,over);
    return fps;
}

static void benchmark(id<MTLTexture> output, int rate) {
    const int count=106*rate;
    double *wall=calloc(count,sizeof(double));
    double *device=calloc(count,sizeof(double));
    short samples[800];
    for (int i=0; i<60; ++i) @autoreleasepool { finish(render(output)); }
    start();
    double total=CACurrentMediaTime();
    for (int frame=0; frame<count; ++frame) @autoreleasepool {
        double before=CACurrentMediaTime();
        for (int k=0; k<120/rate; ++k) {
            pilot(1); mix(samples,400); step(1.f/120);
        }
        id<MTLCommandBuffer> buffer=render(output);
        finish(buffer);
        wall[frame]=(CACurrentMediaTime()-before)*1000;
        device[frame]=(buffer.GPUEndTime-buffer.GPUStartTime)*1000;
    }
    total=CACurrentMediaTime()-total;
    insist(g.mode==2 && g.score==40, 58);
    printf("Offscreen, unpaced, %.2f fps including autorelease, %.3f s wall, %.0f/40\n",count/total,total,g.score);
    timing("Sim + synth + render + wait",wall,count,60);
    if (device[0]>0) timing("GPU only",device,count,60);
    free(wall); free(device);
}

static CVReturn displayTick(CVDisplayLinkRef link, const CVTimeStamp *now, const CVTimeStamp *next,
                            CVOptionFlags inFlags, CVOptionFlags *outFlags, void *context) {
    (void)link; (void)now; (void)next; (void)inFlags; (void)outFlags;
    dispatch_semaphore_signal((__bridge dispatch_semaphore_t)context);
    return kCVReturnSuccess;
}

// Use the physical display clock for a whole flight without showing a window
// or using the sound device. Unlike --live-test this cannot measure presentation.
static void displayCheck(id<MTLTexture> output, int capacity, BOOL fixed) {
    CVDisplayLinkRef link = NULL;
    // The display callback borrows the semaphore until CVDisplayLinkStop.
    __attribute__((objc_precise_lifetime)) dispatch_semaphore_t tick = dispatch_semaphore_create(0);
    insist(CVDisplayLinkCreateWithCGDisplay(CGMainDisplayID(), &link)==kCVReturnSuccess, 62);
    insist(CVDisplayLinkSetOutputCallback(link, displayTick, (__bridge void *)tick)==kCVReturnSuccess, 63);
    for (int i=0; i<30; ++i) @autoreleasepool { finish(render(output)); }
    NSMutableData *intervals = [NSMutableData data], *work = [NSMutableData data];
    NSMutableData *durations = [NSMutableData data];
    // Mirror the window's asynchronous submissions. Track actual GPU
    // completion and bound the queue so a slow GPU cannot hide behind it.
    id<MTLCommandBuffer> pending[3]={nil};
    unsigned generation[3]={0};
    double began[3]={0};
    int head=0, queued=0, late=0;
    FrameSizes frames={0};
    CVTime period=CVDisplayLinkGetNominalOutputVideoRefreshPeriod(link);
    int hz=(period.timeValue>0 && period.timeScale>0) ? (int)lround((double)period.timeScale/period.timeValue) : 60;
    Quality q={0};
    resetQuality(&q,(int)output.width,(int)output.height,MAX(hz,1));
    short samples[2*BLOCK];
    insist(CVDisplayLinkStart(link)==kCVReturnSuccess, 64);
    insist(!dispatch_semaphore_wait(tick,dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC)), 65);
    double last=CACurrentMediaTime(), first=last;
    start();
    for (;;) @autoreleasepool {
        BOOL flying=g.mode==1 && last-first<120;
        while (queued) {
            id<MTLCommandBuffer> done=pending[head];
            if (flying && queued<capacity && done.status<MTLCommandBufferStatusCompleted) break;
            [done waitUntilCompleted];
            if (done.status!=MTLCommandBufferStatusCompleted)
                failure(done.error.localizedDescription ?: @"Metal did not complete the flight");
            double cost=done.GPUEndTime-done.GPUStartTime;
            double ms=cost*1000;
            [durations appendBytes:&ms length:sizeof ms];
            double latency=1000*(done.GPUEndTime-began[head]);
            [work appendBytes:&latency length:sizeof latency];
            if (flying && !fixed && generation[head]==q.generation && adapt(&q,cost)) {
                NSSize size=renderSize(&q);
                output=renderTarget(size.width,size.height,NO,NO,1);
            }
            pending[head]=nil;
            head=(head+1)%3;
            --queued;
        }
        if (!flying) break;
        insist(!dispatch_semaphore_wait(tick,dispatch_time(DISPATCH_TIME_NOW,2*NSEC_PER_SEC)), 65);
        while (!dispatch_semaphore_wait(tick,DISPATCH_TIME_NOW)) ++late;
        double now=CACurrentMediaTime();
        double interval=1000*(now-last);
        [intervals appendBytes:&interval length:sizeof interval];
        pilot(1);
        int remaining=(int)llround((now-first)*RATE)-(int)submitted;
        while (remaining>0) {
            int n=MIN(BLOCK,remaining);
            mix(samples,n);
            submitted+=n;
            remaining-=n;
        }
        step(limit((float)(now-last),0,.067f));
        last=now;
        measureFrame(&frames,output.width,output.height);
        int slot=(head+queued)%3;
        began[slot]=now;
        generation[slot]=q.generation;
        pending[slot]=render(output);
        [pending[slot] commit];
        ++queued;
    }
    CVDisplayLinkStop(link);
    CVDisplayLinkRelease(link);
    double elapsed=CACurrentMediaTime()-first;
    printf("Display-paced offscreen, %.3f s, %.0f/40, %d coalesced ticks, up to %d in flight\n",
           last-first,g.score,late,capacity);
    int count=(int)(intervals.length/sizeof(double));
    insist(work.length==intervals.length && durations.length==intervals.length,75);
    printf("%.2f fps including the final GPU drain\n",count/elapsed);
    resolutions(&frames);
    timing("Frame intervals",intervals.mutableBytes,count,q.hz);
    timing("CPU start to GPU completion",work.mutableBytes,count,q.hz);
    timing("GPU only",durations.mutableBytes,count,q.hz);
    insist(g.mode==2 && g.score==40,66);
}

static void capture(id<MTLTexture> output, NSString *directory) {
    const struct { int tick; NSString *file; } shots[]={
        {-360, @"01-title"}, {120*3, @"02-flight"}, {1644, @"03-dive"},
        {120*34, @"04-eclipse"}, {120*63, @"05-lanterns"}, {120*85, @"06-dawn"},
        {120*105, @"07-perfect"}
    };
    NSError *error=nil;
    if (![NSFileManager.defaultManager createDirectoryAtPath:directory withIntermediateDirectories:YES
                                                attributes:nil error:&error]) failure(error.localizedDescription);
    int index=0;
    g.wind=5;
    for (int tick=shots[0].tick; index<(int)(sizeof shots/sizeof *shots); tick++) {
        if (tick==0) start();
        if (tick==shots[index].tick) @autoreleasepool {
            finish(render(output));
            NSString *file=shots[index].file;
            savePNG(output,[[directory stringByAppendingPathComponent:file] stringByAppendingPathExtension:@"png"]);
            printf("%s: %.3f s, %.0f/40\n", file.UTF8String,g.t,g.score);
            ++index;
        }
        pilot(1);
        step(1.f/120);
    }
    insist(g.mode==2 && g.score==40, 59);
}

static int checks(int argc, const char **argv) {
    const char *mode=argc>1 ? argv[1] : "";
    if (argc==2 && !strcmp(mode,"--self-test")) {checkSimulation(); return 0;}
    if (argc==2 && !strcmp(mode,"--audio-test")) {checkMusic(); return 0;}
    BOOL bench=!strcmp(mode,"--bench");
    BOOL serial=!strcmp(mode,"--serial-test");
    BOOL fixed=!strcmp(mode,"--native-test");
    BOOL display=fixed || serial || !strcmp(mode,"--display-test");
    if (argc!=(display?4:5) || (!display && !bench && strcmp(mode,"--capture"))) {
        fputs("Usage: TSURU-check --self-test | --audio-test | --capture W H DIR | --bench W H RATE | --display-test W H | --native-test W H | --serial-test W H | --live-test\n",stderr);
        return 64;
    }
    int w=positiveInt(argv[2]),h=positiveInt(argv[3]),rate=bench?positiveInt(argv[4]):60;
    if (w<320 || h<200 || w>7680 || h>4320 || rate<1 || rate>120 || 120%rate) return 64;
    graphics();
    printf("%s, %d x %d, %lux MSAA\n",gpu.name.UTF8String,w,h,(unsigned long)samples);
    id<MTLTexture> output=renderTarget(w,h,NO,!bench && !display,1);
    if (bench) benchmark(output,rate);
    else if (display) displayCheck(output,serial ? 1 : 3,fixed);
    else capture(output,[NSString stringWithUTF8String:argv[4]]);
    return 0;
}
