static int mappedKey(NSEvent *event) {
    NSString *s = event.charactersIgnoringModifiers.uppercaseString;
    if (s.length != 1) return 0;
    switch ([s characterAtIndex:0]) {
        case NSLeftArrowFunctionKey: return VK_LEFT;
        case NSRightArrowFunctionKey: return VK_RIGHT;
        case NSDownArrowFunctionKey: return VK_DOWN;
        case NSEnterCharacter: case NSCarriageReturnCharacter: return 13;
        case ' ': case 27: case 'A': case 'D': case 'S': case 'M': case 'R':
        case 'C': case 'P': case 'F': case 'Q': return [s characterAtIndex:0];
        default: return 0;
    }
}

static void controller(void) {
    GCExtendedGamepad *pad = GCController.current.extendedGamepad;
    if (!pad) pad = GCController.controllers.firstObject.extendedGamepad;
    int buttons = (pad.buttonA.pressed ? XINPUT_GAMEPAD_A : 0) |
                  (pad.buttonMenu.pressed ? XINPUT_GAMEPAD_START : 0) |
                  (pad.buttonOptions.pressed ? XINPUT_GAMEPAD_BACK : 0) |
                  (pad.dpad.left.pressed ? XINPUT_GAMEPAD_DPAD_LEFT : 0) |
                  (pad.dpad.right.pressed ? XINPUT_GAMEPAD_DPAD_RIGHT : 0);
    padState(buttons, (int)lrintf(pad.leftThumbstick.xAxis.value*32767));
}

static BOOL livePassed;

@interface GameView : MTKView <MTKViewDelegate, NSWindowDelegate>
@property(nonatomic,weak) NSMenuItem *nativeItem;
- (void)toggleFPS:(id)sender;
- (void)toggleNative:(id)sender;
@end

@implementation GameView {
    NSTextField *_counter;
    double _lastTick, _firstFrame, _firstShown, _lastShown, _meterStart;
    int _meterCount;
    BOOL _active, _finished, _native;
    Quality _quality;
    int _skipped, _mismatch;
    FrameSizes _frames;
    NSMutableData *_intervals;
}

- (instancetype)initWithFrame:(NSRect)frame device:(id<MTLDevice>)device {
    if ((self = [super initWithFrame:frame device:device])) {
        if (testing) _intervals = [NSMutableData data];
        self.autoResizeDrawable = NO;
        self.paused = YES;
        self.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
        self.delegate = self;
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        self.colorspace = space;
        CGColorSpaceRelease(space);
        _counter = [NSTextField labelWithString:@""];
        _counter.font = [NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightSemibold];
        _counter.textColor = NSColor.whiteColor;
        _counter.alignment = NSTextAlignmentRight;
        _counter.hidden = YES;
        NSShadow *shadow = [[NSShadow alloc] init];
        shadow.shadowBlurRadius = 3;
        shadow.shadowColor = NSColor.blackColor;
        _counter.shadow = shadow;
        [self addSubview:_counter];
    }
    return self;
}

// Start at full backing resolution, including on an external Retina display.
- (void)updateSurface {
    // The full-screen animation can temporarily transform convertSizeToBacking:.
    // The content view fills its window. Use the window's stable scale instead.
    CGFloat backing=self.window.backingScaleFactor;
    NSSize sizeInPoints=self.bounds.size;
    int w=(int)round(sizeInPoints.width*backing), h=(int)round(sizeInPoints.height*backing);
    if (w<1 || h<1) return;
    int hz=(int)self.window.screen.maximumFramesPerSecond;
    if (hz<1) hz=60;
    if (w!=_quality.w || h!=_quality.h || hz!=_quality.hz) {
        resetQuality(&_quality,w,h,hz);
        self.preferredFramesPerSecond=hz;
    }
    NSSize size=renderSize(&_quality);
    if (!NSEqualSizes(size,self.drawableSize)) self.drawableSize=size;
}

- (void)layout {
    [super layout];
    _counter.frame = NSMakeRect(self.bounds.size.width-296, self.bounds.size.height-36, 280, 20);
    [self updateSurface];
}
- (void)windowDidChangeScreen:(NSNotification *)note {
    _quality.hz=0;
    [self updateSurface];
}
- (void)windowDidEnterFullScreen:(NSNotification *)note { [self updateSurface]; }
- (void)windowDidExitFullScreen:(NSNotification *)note { [self updateSurface]; }
- (void)windowDidChangeBackingProperties:(NSNotification *)note { [self updateSurface]; }
- (void)mtkView:(MTKView *)view drawableSizeWillChange:(CGSize)size {}
- (BOOL)acceptsFirstResponder { return YES; }
- (void)windowDidBecomeKey:(NSNotification *)note {
    [self updateSurface];
    _active = YES;
    _lastTick = _meterStart = _lastShown = 0;
    _meterCount = 0;
    pauseAudio(g.mode==3);
    self.paused = NO;
}
- (void)windowDidResignKey:(NSNotification *)note {
    _active = NO;
    ++_quality.generation;
    _quality.backlog=_quality.spare=0;
    _quality.average=0;
    loseFocus();
    pauseAudio(YES);
    self.paused = YES;
    if (g.mode==3) [self draw];
}

- (void)toggleFPS:(id)sender {
    _counter.hidden = !_counter.hidden;
    _meterStart = 0;
    _meterCount = 0;
}
- (void)toggleNative:(id)sender {
    _native=!_native;
    _quality.hz=0;
    [self updateSurface];
    self.nativeItem.state=_native ? NSControlStateValueOn : NSControlStateValueOff;
}
- (void)keyDown:(NSEvent *)event {
    if (event.isARepeat) return;
    int code = mappedKey(event);
    if (!code || (event.modifierFlags & NSEventModifierFlagCommand)) {
        [super keyDown:event];
        return;
    }
    if (code==27) { [NSApp terminate:nil]; return; }
    if (code=='F') { [self toggleFPS:nil]; return; }
    if (code=='Q') { [self toggleNative:nil]; return; }
    [NSCursor setHiddenUntilMouseMoves:YES];
    press(code);
    pauseAudio(g.mode==3);
}
- (void)keyUp:(NSEvent *)event {
    int code = mappedKey(event);
    if (code) key[code]=0;
}
- (void)mouseMoved:(NSEvent *)event {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    target = limit((float)(p.x*22/fmax(self.bounds.size.width,1)-11),-11,11);
}
- (void)mouseDragged:(NSEvent *)event { [self mouseMoved:event]; }
- (void)rightMouseDragged:(NSEvent *)event { [self mouseMoved:event]; }
- (void)mouseDown:(NSEvent *)event { [self mouseMoved:event]; press(1); }
- (void)mouseUp:(NSEvent *)event { key[1]=0; }
- (void)rightMouseDown:(NSEvent *)event { [self mouseMoved:event]; press(2); }
- (void)rightMouseUp:(NSEvent *)event { key[2]=0; }

// Count only drawables Metal reports as presented. A zero timestamp means the
// compositor skipped the submitted frame.
- (void)presented:(double)now flying:(BOOL)flying size:(NSSize)size {
    if (now<=0) {
        if (flying) ++_skipped;
        return;
    }
    if (!_counter.hidden) {
        if (!_meterStart) _meterStart=now;
        else {
            ++_meterCount;
            if (now-_meterStart>=.5) {
                _counter.stringValue=[NSString stringWithFormat:@"%@%.0f × %.0f   %lu× MSAA   %.0f FPS",
                    _native ? @"Native   " : @"",size.width,size.height,(unsigned long)samples,_meterCount/(now-_meterStart)];
                _meterStart=now;
                _meterCount=0;
            }
        }
    }
    if (!testing || !flying || now<=_lastShown) return;
    if (!_firstShown) _firstShown=now;
    measureFrame(&_frames,size.width,size.height);
    if (_lastShown) {
        double ms=(now-_lastShown)*1000;
        [_intervals appendBytes:&ms length:sizeof ms];
    }
    _lastShown=now;
}

- (void)drawInMTKView:(MTKView *)view {
    if (_finished) return;
    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (!drawable) return;
    double now = CACurrentMediaTime();
    if (!_firstFrame) _firstFrame=now;
    float dt = _lastTick ? (float)(now-_lastTick) : 0;
    _lastTick = now;
    if (_active) {
        if (testing) {
            if (g.mode==0 && now-_firstFrame>=2) press(13);
            pilot(1);
        } else controller();
        pauseAudio(g.mode==3);
        step(limit(syncTime(dt),0,.067f));
    }

    id<MTLCommandBuffer> buffer = render(drawable.texture);
    unsigned generation=_quality.generation;
    if (testing && g.mode==1) {
        NSSize expected=renderSize(&_quality);
        if (g.w!=expected.width || g.h!=expected.height) ++_mismatch;
    }
    if (!_native) [buffer addCompletedHandler:^(id<MTLCommandBuffer> done) {
        double cost=done.GPUEndTime-done.GPUStartTime;
        dispatch_async(dispatch_get_main_queue(), ^{
            if (self->_active && generation==self->_quality.generation && adapt(&self->_quality,cost))
                [self updateSurface];
        });
    }];
    if (testing || !_counter.hidden) {
        BOOL flying = g.mode==1;
        NSSize actual=NSMakeSize(drawable.texture.width,drawable.texture.height);
        [drawable addPresentedHandler:^(id<MTLDrawable> frame) {
            double time=frame.presentedTime;
            dispatch_async(dispatch_get_main_queue(), ^{ [self presented:time flying:flying size:actual]; });
        }];
    }
    [buffer presentDrawable:drawable];
    [buffer commit];
    if (testing && g.mode==2) {
        _finished=YES;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC/3), dispatch_get_main_queue(), ^{
            printf("%s, %.0f x %.0f, %ld Hz target, %.0f/40, skipped %d, %d audio timestamps, max drift %.2f ms\n",
                   gpu.name.UTF8String,g.w,g.h,(long)self.preferredFramesPerSecond,g.score,self->_skipped,
                   clockReads,1000*maxDrift);
            resolutions(&self->_frames);
            printf("Backing %d x %d, %d unexpected drawable sizes\n",self->_quality.w,self->_quality.h,self->_mismatch);
            if (getenv("TSURU_FULLSCREEN")) {
                NSScreen *screen=self.window.screen;
                NSSize size=screen.frame.size;
                CGFloat backing=screen.backingScaleFactor;
                insist(fabs(self->_quality.w-size.width*backing)<2 &&
                       fabs(self->_quality.h-size.height*backing)<2,74);
            }
            int count=(int)(self->_intervals.length/sizeof(double));
            double *ms=self->_intervals.mutableBytes;
            double goal=self.preferredFramesPerSecond;
            double fps=timing("Presented",ms,count,goal);
            insist(g.mode==2 && g.score==40,60);
            insist(soundQueue && !soundFailed && clockReads>100 && lastClockRead>103 && maxDrift<.1,61);
            insist(!self->_mismatch && self->_lastShown-self->_firstShown>103,78);
            insist(fps>=goal*.96 && ms[count*99/100]<1500/goal,67);
            livePassed = YES;
            [NSApp terminate:nil];
        });
    }
}
@end

@interface GameApp : NSObject <NSApplicationDelegate>
@property(strong) NSWindow *window;
@end

@implementation GameApp
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    graphics();
    NSScreen *screen = NSScreen.mainScreen;
    NSRect area = screen.visibleFrame;
    CGFloat width = floor(fmin(area.size.width*.9, (area.size.height-40)*1.6*.9));
    NSRect rect = NSMakeRect(0,0,width,round(width/1.6));
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                              NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable;
    self.window = [[NSWindow alloc] initWithContentRect:rect styleMask:style
                                               backing:NSBackingStoreBuffered defer:NO];
    self.window.title = @"TSURU";
    self.window.releasedWhenClosed = NO;
    self.window.backgroundColor = NSColor.blackColor;
    self.window.contentMinSize = NSMakeSize(640,400);
    self.window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
    self.window.acceptsMouseMovedEvents = YES;
    GameView *view = [[GameView alloc] initWithFrame:rect device:gpu];
    self.window.contentView = view;
    self.window.delegate = view;
    [self.window makeFirstResponder:view];

    NSMenu *bar = [[NSMenu alloc] init];
    NSMenu *appMenu = [[NSMenu alloc] initWithTitle:@"TSURU"];
    [bar addItemWithTitle:@"" action:nil keyEquivalent:@""].submenu = appMenu;
    [appMenu addItemWithTitle:@"Hide TSURU" action:@selector(hide:) keyEquivalent:@"h"];
    [appMenu addItemWithTitle:@"Quit TSURU" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenu *viewMenu = [[NSMenu alloc] initWithTitle:@"View"];
    [bar addItemWithTitle:@"View" action:nil keyEquivalent:@""].submenu = viewMenu;
    NSMenuItem *fps = [viewMenu addItemWithTitle:@"Toggle Frame Rate" action:@selector(toggleFPS:) keyEquivalent:@"f"];
    fps.keyEquivalentModifierMask = 0;
    NSMenuItem *quality = [viewMenu addItemWithTitle:@"Lock Native Resolution" action:@selector(toggleNative:) keyEquivalent:@"q"];
    quality.keyEquivalentModifierMask = 0;
    quality.target = view;
    view.nativeItem = quality;
    NSMenuItem *full = [viewMenu addItemWithTitle:@"Enter Full Screen" action:@selector(toggleFullScreen:) keyEquivalent:@"f"];
    full.keyEquivalentModifierMask = NSEventModifierFlagControl | NSEventModifierFlagCommand;
    [viewMenu addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [viewMenu addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    NSApp.mainMenu = bar;

    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [view updateSurface];
    [view draw];
    openAudio();
    pauseAudio(!self.window.isKeyWindow);
    if (testing) {
        [view toggleFPS:nil];
        [NSApp activateIgnoringOtherApps:YES];
        if (getenv("TSURU_NATIVE")) [view toggleNative:nil];
        if (getenv("TSURU_FULLSCREEN")) [self.window toggleFullScreen:nil];
        // A lost key window halts drawing. Keep the watchdog independent of frames.
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 115LL*NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            failure(@"The live flight did not finish in 115 seconds");
        });
    }
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app { return YES; }
- (void)applicationWillTerminate:(NSNotification *)notification {
    closeAudio();
    // Closing a test window early must not report a successful run.
    if (testing) insist(livePassed, 68);
}
@end

static int runGame(void) {
    NSApplication *app = NSApplication.sharedApplication;
    __attribute__((objc_precise_lifetime)) GameApp *delegate = [[GameApp alloc] init];
    app.delegate = delegate;
    [app setActivationPolicy:NSApplicationActivationPolicyRegular];
    [app run];
    return 0;
}
