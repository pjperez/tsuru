// Render a folded-paper seal for the Dock in the standard macOS icon sizes.
#import <AppKit/AppKit.h>

static NSColor *rgb(int c) {
    return [NSColor colorWithSRGBRed:(c>>16)/255.0 green:((c>>8)&255)/255.0 blue:(c&255)/255.0 alpha:1];
}

static void fold(int color, NSPoint a, NSPoint b, NSPoint c) {
    NSBezierPath *path=[NSBezierPath bezierPath];
    [path moveToPoint:a]; [path lineToPoint:b]; [path lineToPoint:c]; [path closePath];
    [rgb(color) setFill]; [path fill];
}

// AppKit dithers the vertical fill. A uniform value per scanline keeps the
// gradient but lets PNG compress it. Leave antialiased edge pixels alone.
static void smoothFill(NSBitmapImageRep *image) {
    CGContextFlush(NSGraphicsContext.currentContext.CGContext);
    for (NSInteger y=0; y<image.pixelsHigh; ++y) {
        unsigned char *row=image.bitmapData+y*image.bytesPerRow;
        unsigned r=0, g=0, b=0, count=0;
        for (NSInteger x=0; x<image.pixelsWide; ++x) {
            unsigned char *p=row+4*x;
            if (p[3]!=255) continue;
            r+=p[0]; g+=p[1]; b+=p[2]; ++count;
        }
        if (!count) continue;
        r=(r+count/2)/count; g=(g+count/2)/count; b=(b+count/2)/count;
        for (NSInteger x=0; x<image.pixelsWide; ++x) {
            unsigned char *p=row+4*x;
            if (p[3]==255) { p[0]=r; p[1]=g; p[2]=b; }
        }
    }
}

int main(int argc, const char *argv[]) {
    if (argc!=2) return 1;
    for (int points=16; points<=512; points*=2) {
        if (points==64) continue;
        for (int scale=1; scale<=2; ++scale) @autoreleasepool {
            int side=points*scale;
            NSBitmapImageRep *image=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                pixelsWide:side pixelsHigh:side bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
                isPlanar:NO colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:image];
            CGContextScaleCTM(NSGraphicsContext.currentContext.CGContext,side/1024.,side/1024.);
            NSBezierPath *seal=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(100,100,824,824)
                                                             xRadius:185 yRadius:185];
            NSGradient *lacquer=[[NSGradient alloc] initWithStartingColor:rgb(0xb5100a) endingColor:rgb(0xff4021)];
            [lacquer drawInBezierPath:seal angle:90];
            smoothFill(image);
            NSPoint left={179,680}, right={845,680}, centre={512,475}, tip={512,281};
            fold(0xffefd0,left,centre,tip);
            fold(0xffefd0,right,centre,tip);
            fold(0xfffcf0,left,centre,NSMakePoint(395,404));
            fold(0xfffcf0,right,centre,NSMakePoint(629,404));
            fold(0xfff9e9,NSMakePoint(395,404),NSMakePoint(512,572),tip);
            fold(0xffde9f,NSMakePoint(629,404),NSMakePoint(512,572),tip);
            [NSGraphicsContext restoreGraphicsState];
            NSString *file=[NSString stringWithFormat:@"%s/icon_%dx%d%@.png",argv[1],points,points,scale==2?@"@2x":@""];
            if (![[image representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:file atomically:YES]) return 2;
        }
    }
    return 0;
}
