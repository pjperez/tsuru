// Mix on the main run loop in common modes. Input, synth and simulation never
// access the same state concurrently, including while resizing the window.
static AudioQueueRef soundQueue;
static BOOL soundPaused, soundFailed;
static int clockReads;
static double maxDrift, lastClockRead;

static void fillAudio(void *user, AudioQueueRef queue, AudioQueueBufferRef buffer) {
    (void)user;
    if (soundFailed) return;
    mix(buffer->mAudioData, BLOCK);
    buffer->mAudioDataByteSize = BLOCK*4;
    if (AudioQueueEnqueueBuffer(queue, buffer, 0, NULL) != noErr) soundFailed = YES;
    else submitted += BLOCK;
}

static void closeAudio(void) {
    if (soundQueue) {
        AudioQueueDispose(soundQueue, true);
        soundQueue = NULL;
    }
}

static void openAudio(void) {
    AudioStreamBasicDescription fmt = {
        .mSampleRate=RATE, .mFormatID=kAudioFormatLinearPCM,
        .mFormatFlags=kLinearPCMFormatFlagIsSignedInteger|kLinearPCMFormatFlagIsPacked,
        .mBytesPerPacket=4, .mFramesPerPacket=1, .mBytesPerFrame=4,
        .mChannelsPerFrame=2, .mBitsPerChannel=16
    };
    if (AudioQueueNewOutput(&fmt, fillAudio, NULL, CFRunLoopGetMain(), kCFRunLoopCommonModes,
                            0, &soundQueue)) goto unavailable;
    if (testing && AudioQueueSetParameter(soundQueue,kAudioQueueParam_Volume,0)) goto unavailable;
    for (int i=0; i<QUEUE; ++i) {
        AudioQueueBufferRef buffer;
        if (AudioQueueAllocateBuffer(soundQueue, BLOCK*4, &buffer)) goto unavailable;
        fillAudio(NULL, soundQueue, buffer);
        if (soundFailed) goto unavailable;
    }
    if (!AudioQueueStart(soundQueue,NULL)) return;
unavailable:
    closeAudio();
    fprintf(stderr,"TSURU: audio output unavailable, using display clock\n");
}

static void pauseAudio(BOOL paused) {
    if (!soundQueue || paused==soundPaused) return;
    OSStatus status = paused ? AudioQueuePause(soundQueue) : AudioQueueStart(soundQueue,NULL);
    if (status) soundFailed = YES;
    soundPaused = paused;
}

// Like the WinMM version, correct towards the playhead, not the end of the
// queued audio. Do not let a momentary clock discontinuity jump over a gate.
static float syncTime(float dt) {
    AudioTimeStamp time = {0};
    if (soundFailed && soundQueue) closeAudio();
    if (soundQueue && g.mode==1 && !AudioQueueGetCurrentTime(soundQueue,NULL,&time,NULL) &&
        (time.mFlags & kAudioTimeStampSampleTimeValid)) {
        double seconds = (time.mSampleTime-downbeat)/RATE;
        double drift = seconds-g.t-dt;
        if (testing && g.t>1) {
            ++clockReads;
            lastClockRead = g.t;
            maxDrift = fmax(maxDrift,fabs(drift));
        }
        dt += limit((float)drift*.085f, -dt*.12f, dt*.12f);
    }
    return dt;
}
