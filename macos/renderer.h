// Both the window and the offline checks use these same two passes. All
// encoding happens on the main thread. Metal owns in-flight resources.
static id<MTLDevice> gpu;
static id<MTLCommandQueue> commands;
static id<MTLRenderPipelineState> paint, water;
static id<MTLDepthStencilState> depthTest;
static id<MTLTexture> scene, depth, multisample;
static NSUInteger samples;

static void failure(NSString *reason) {
    fprintf(stderr, "TSURU: %s\n", reason.UTF8String);
    if (NSApp && !testing) {
        NSAlert *alert = [[NSAlert alloc] init];
        alert.messageText = @"TSURU";
        alert.informativeText = reason;
        [alert runModal];
    }
    exit(2);
}

static id<MTLRenderPipelineState> pipeline(id<MTLLibrary> library, NSString *fragment, BOOL useDepth) {
    MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
    desc.label = fragment;
    desc.rasterSampleCount = useDepth ? samples : 1;
    desc.vertexFunction = [library newFunctionWithName:@"project"];
    desc.fragmentFunction = [library newFunctionWithName:fragment];
    desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    if (useDepth) desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    NSError *error = nil;
    id<MTLRenderPipelineState> result = [gpu newRenderPipelineStateWithDescriptor:desc error:&error];
    if (!result) failure(error.localizedDescription ?: @"Could not create Metal pipeline");
    return result;
}

static void graphics(void) {
    gpu = MTLCreateSystemDefaultDevice();
    commands = [gpu newCommandQueue];
    if (!commands) failure(@"TSURU needs a Metal GPU");
    NSError *error = nil;
    samples = [gpu supportsTextureSampleCount:4] ? 4 : 1;
    const char *override = testing ? getenv("TSURU_SAMPLES") : NULL;
    if (override) {
        samples = positiveInt(override);
        if ((samples!=1 && samples!=2 && samples!=4) || ![gpu supportsTextureSampleCount:samples])
            failure(@"TSURU_SAMPLES must be a supported sample count (1, 2 or 4)");
    }
    NSString *source = [[NSString alloc] initWithBytes:raw length:SOURCE_SIZE encoding:NSUTF8StringEncoding];
    MTLCompileOptions *options = [[MTLCompileOptions alloc] init];
    options.languageVersion = MTLLanguageVersion2_4;
    id<MTLLibrary> library = [gpu newLibraryWithSource:source options:options error:&error];
    if (!library) failure(error.localizedDescription ?: @"Could not load Metal shader");
    paint = pipeline(library, @"paint", YES);
    water = pipeline(library, @"water", NO);
    MTLDepthStencilDescriptor *desc = [[MTLDepthStencilDescriptor alloc] init];
    desc.depthCompareFunction = MTLCompareFunctionLess;
    desc.depthWriteEnabled = YES;
    depthTest = [gpu newDepthStencilStateWithDescriptor:desc];
    if (!depthTest) failure(@"Could not enable depth testing");
}

static id<MTLTexture> renderTarget(NSUInteger w, NSUInteger h, BOOL z, BOOL readback, NSUInteger count) {
    MTLPixelFormat format = z ? MTLPixelFormatDepth32Float : MTLPixelFormatBGRA8Unorm;
    MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                              width:w height:h mipmapped:NO];
    // Only the resolved image must survive the render pass. Apple GPUs
    // keep the multisample color and depth attachments in tile memory.
    BOOL transient = z || count>1;
    if (count>1) desc.textureType = MTLTextureType2DMultisample;
    desc.sampleCount = count;
    desc.storageMode = transient ? MTLStorageModeMemoryless : readback ? MTLStorageModeShared : MTLStorageModePrivate;
    desc.usage = MTLTextureUsageRenderTarget | ((transient || readback) ? 0 : MTLTextureUsageShaderRead);
    id<MTLTexture> texture = [gpu newTextureWithDescriptor:desc];
    if (!texture) failure(@"Could not allocate Metal surface");
    return texture;
}

static id<MTLCommandBuffer> render(id<MTLTexture> output) {
    NSUInteger w = output.width, h = output.height;
    if (scene.width != w || scene.height != h) {
        scene = renderTarget(w, h, NO, NO, 1);
        depth = renderTarget(w, h, YES, NO, samples);
        if (samples>1) multisample = renderTarget(w, h, NO, NO, samples);
    }
    g.w = (float)w;
    g.h = (float)h;
    id<MTLCommandBuffer> buffer = [commands commandBuffer];
    for (int pass = 0; pass < 2; ++pass) {
        MTLRenderPassDescriptor *desc = [MTLRenderPassDescriptor renderPassDescriptor];
        desc.colorAttachments[0].texture = pass ? output : scene;
        // The sky triangle covers the entire image in both passes.
        desc.colorAttachments[0].loadAction = MTLLoadActionDontCare;
        desc.colorAttachments[0].storeAction = MTLStoreActionStore;
        if (!pass) {
            if (multisample) {
                desc.colorAttachments[0].texture = multisample;
                desc.colorAttachments[0].resolveTexture = scene;
                desc.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
            }
            desc.depthAttachment.texture = depth;
            desc.depthAttachment.loadAction = MTLLoadActionClear;
            desc.depthAttachment.clearDepth = 1;
            desc.depthAttachment.storeAction = MTLStoreActionDontCare;
        }
        id<MTLRenderCommandEncoder> encoder = [buffer renderCommandEncoderWithDescriptor:desc];
        [encoder setRenderPipelineState:pass ? water : paint];
        if (pass) [encoder setFragmentTexture:scene atIndex:0];
        else [encoder setDepthStencilState:depthTest];
        [encoder setVertexBytes:&g length:sizeof g atIndex:0];
        [encoder setFragmentBytes:&g length:sizeof g atIndex:0];
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:pass ? 3 : VERTICES];
        [encoder endEncoding];
    }
    return buffer;
}

static void finish(id<MTLCommandBuffer> buffer) {
    [buffer commit];
    [buffer waitUntilCompleted];
    if (buffer.status != MTLCommandBufferStatusCompleted)
        failure(buffer.error.localizedDescription ?: @"Metal did not complete the frame");
}
