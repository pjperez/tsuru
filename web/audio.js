// The original synth runs at 48 kHz. Queue short stereo buffers so input
// can change the arrangement. This also works on plain HTTP on a LAN.
const rate = 48000, block = 768;

function makeAudio({game, values}) {
  let context, next, origin, timer, failed = false;
  let pcm, activated=false;
  const playing = new Set();

  function pump() {
    if (timer===undefined || context.state!=='running' || document.hidden || values[MODE]===PAUSED) return;
    const now = context.currentTime;
    if (next === undefined) {
      next = now + .006;
      origin = next;
    } else if (next < now) {
      // The song already advanced through all queued buffers. Exclude only
      // the silent gap when rescheduling after a long main-thread stall.
      const restart = now + .006;
      origin += restart - next;
      next = restart;
    }
    while (next < now + 4*block/rate) {
      const ptr = game.audio(block);
      pcm ??= new Int16Array(game.memory.buffer,ptr,2*block);
      const buffer = context.createBuffer(2,block,rate);
      const left = buffer.getChannelData(0), right = buffer.getChannelData(1);
      for (let i=0; i<block; ++i) {
        left[i] = pcm[2*i]/32768;
        right[i] = pcm[2*i+1]/32768;
      }
      const node = context.createBufferSource();
      node.buffer = buffer;
      node.connect(context.destination);
      playing.add(node);
      node.onended = () => playing.delete(node);
      node.start(next);
      next += block/rate;
    }
  }

  function reset() {
    for (const node of playing) node.stop();
    playing.clear();
    next = origin = undefined;
  }
  function suspend() {
    clearInterval(timer);
    timer = undefined;
    if (context?.state === 'running') context.suspend().catch(()=>{});
  }
  // Opening the output device can block the main thread for several frames.
  // Prepare it during loading. No samples are queued until a user gesture.
  function open() {
    context = new AudioContext({latencyHint:'interactive'});
    context.onstatechange = pump;
  }
  try {
    open();
    suspend();
  } catch {
    // Browsers that require a gesture get another chance on the first input.
  }

  function resume() {
    if (failed || document.hidden || values[MODE] === PAUSED) return;
    try {
      if (!context) open();
      activated = true;
      if (context.state !== 'running') context.resume().then(pump,()=>{});
      timer ??= setInterval(pump,16);
      pump();
    } catch (error) {
      // Play on the frame clock if the browser has no audio output.
      failed = true;
      suspend();
      console.warn('Audio output unavailable',error);
    }
  }
  function wake() {
    // A touch becomes a user activation on pointerup in some browsers.
    if (activated && (context.state!=='running' || timer===undefined)) resume();
  }
  function drift(dt) {
    if (origin === undefined || context?.state !== 'running' || values[MODE] !== FLYING) return null;
    return context.currentTime - origin - values[TIME] - dt;
  }
  return {reset,resume,suspend,wake,drift};
}
