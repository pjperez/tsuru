// Keep a way back when the browser can't start the renderer. The same
// message area covers a lost context until the browser restores it.
function notice(text) {
  const box=document.createElement('main');
  box.style.cssText='position:fixed;inset:0;display:grid;place-content:center;background:#061418;font:16px/1.5 system-ui;text-align:center;padding:24px';
  box.innerHTML='<b>TSURU 鶴</b><p style=max-width:22em></p><a href style=color:#ffd078;padding:12px>Try again</a>';
  box.children[1].textContent=text;
  document.body.append(box);
  return box;
}

function failed(error) {
  console.error(error);
  return notice('Could not start TSURU. Try another browser');
}

// The generated loader passes the in-memory Wasm, tables and JS as one buffer.
async function launch() {
  if(!window.WebAssembly) return notice('Enable WebAssembly or try another browser');
  const {instance} = await WebAssembly.instantiate(bytes.subarray(0,WASM_LENGTH));
  const game = instance.exports;
  const memory = game.memory.buffer;
  new Uint8Array(memory,game.assets(),TABLE_END-WASM_LENGTH).set(bytes.subarray(WASM_LENGTH,TABLE_END));
  const block = new Uint8Array(memory,game.init(),STATE_LENGTH);
  const values = new Float32Array(memory,block.byteOffset,16);
  const state = {game,values};
  const touch = matchMedia('(pointer:coarse)').matches;
  if (touch) {
    const words=block.subarray(-256);
    for(const [row,text] of [[1,'TAP TO FLY'],[2,'SLIDE TO STEER    PULL TO DIVE'],[6,'TAP TO RETRY'],[7,'PULL TO DIVE']]) {
      let i=row*32;
      words[i]=text.length;
      for(const ch of text) words[++i]='0123456789/ABCDEFHILNOPRSTUVY'.indexOf(ch);
    }
  }

  const body=document.body;
  body.innerHTML='<canvas style="position:fixed;inset:0;width:100%;height:100%;touch-action:none"></canvas><div style="position:fixed;top:3%;left:3%;color:white;font:clamp(10px,1.3vw,14px) monospace;text-shadow:0 1px 3px black;pointer-events:none"></div><button style="position:fixed;top:1%;right:1%;color:white;background:none;border:0;font:20px monospace;width:44px;height:44px" aria-label="Pause" hidden>Ⅱ</button>';
  const [canvas,fps,pause]=body.children;
  const options={alpha:false,antialias:false};
  const gl=canvas.getContext('webgl2',{...options,powerPreference:'high-performance'})
        || canvas.getContext('webgl2',options);
  if(!gl) return notice('WebGL 2 is unavailable. Enable graphics acceleration and restart your browser');
  const [shared,vertex,scene,water]=SHADER_SOURCE.split('@').map(s=>s.trim());
  const version='#version 300 es\n';
  function program(vert,frag) {
    const result=gl.createProgram();
    function attach(stage,code) {
      const shader=gl.createShader(stage);
      gl.shaderSource(shader,version+code);
      gl.compileShader(shader);
      gl.attachShader(result,shader);
    }
    attach(VERTEX_SHADER,vert);
    attach(FRAGMENT_SHADER,shared+frag);
    gl.linkProgram(result);
    if (!gl.getProgramParameter(result,LINK_STATUS)) throw Error(gl.getProgramInfoLog(result));
    return result;
  }

  // Keep the text and water pass at the output resolution. Resolve multisampled
  // geometry to the RGBA texture before testing its reflection mask.
  const FRAMEBUFFER=36160, TEXTURE_2D=3553, RENDERBUFFER=36161, UNIFORM_BUFFER=35345;
  let world,finish,buffer,lake,mirror,z,ms,color;
  // Multisample counts can differ across GPUs, even with WebGL 2.
  let quality=0, samples=0, levels;
  let budget=1/60, late=0, clean=0;
  function graphics() {
    world=program(shared+vertex,scene);
    finish=program('void main(){int i=gl_VertexID;gl_Position=vec4(vec2(i&2,i<<1&2)*2.-1.,0,1);}',water);
    buffer=gl.createBuffer();
    gl.bindBufferBase(UNIFORM_BUFFER,0,buffer);
    gl.bufferData(UNIFORM_BUFFER,block,DYNAMIC_DRAW);
    lake=gl.createFramebuffer();
    gl.bindFramebuffer(FRAMEBUFFER,lake);
    mirror=gl.createTexture();
    gl.bindTexture(TEXTURE_2D,mirror);
    gl.texParameteri(TEXTURE_2D,TEXTURE_MIN_FILTER,NEAREST);
    gl.framebufferTexture2D(FRAMEBUFFER,COLOR_ATTACHMENT0,TEXTURE_2D,mirror,0);
    ms=gl.createFramebuffer();
    z=gl.createRenderbuffer();
    color=gl.createRenderbuffer();
    levels=[4,2].filter(n=>[RGBA8,DEPTH_COMPONENT24].every(format=>
      gl.getInternalformatParameter(RENDERBUFFER,format,SAMPLES)?.includes(n)));
    quality=0;
    dirty=resizePending=true;
  }
  const header=new Float32Array(16);
  let dirty, resizePending, width, height, dpr;
  function resize() {
    if(gl.isContextLost())return;
    const scale=1-Math.max(0,quality-levels.length)/8;
    dpr=devicePixelRatio;
    const ratio=Math.min(dpr,5120/innerWidth,3200/innerHeight)*scale;
    width=values[WIDTH]=Math.max(1,Math.round(innerWidth*ratio));
    height=values[HEIGHT]=Math.max(1,Math.round(innerHeight*ratio));
    if(canvas.width!==width) canvas.width=width;
    if(canvas.height!==height) canvas.height=height;
    gl.viewport(0,0,width,height);
    samples=levels[quality]||0;
    gl.texImage2D(TEXTURE_2D,0,RGBA8,width,height,0,RGBA,UNSIGNED_BYTE,null);
    gl.bindFramebuffer(FRAMEBUFFER,lake);
    gl.framebufferRenderbuffer(FRAMEBUFFER,DEPTH_ATTACHMENT,RENDERBUFFER,null);
    gl.bindFramebuffer(FRAMEBUFFER,samples?ms:lake);
    function allocate(target,format,attachment){
      gl.bindRenderbuffer(RENDERBUFFER,target);
      gl.renderbufferStorageMultisample(RENDERBUFFER,samples,format,width,height);
      gl.framebufferRenderbuffer(FRAMEBUFFER,attachment,RENDERBUFFER,target);
    }
    allocate(z,DEPTH_COMPONENT24,DEPTH_ATTACHMENT);
    if(samples) allocate(color,RGBA8,COLOR_ATTACHMENT0);
    else {
      gl.bindRenderbuffer(RENDERBUFFER,color);
      gl.renderbufferStorage(RENDERBUFFER,RGBA8,1,1);
    }
    const ok=gl.checkFramebufferStatus(FRAMEBUFFER)===FRAMEBUFFER_COMPLETE;
    gl.bindFramebuffer(FRAMEBUFFER,lake);
    if(gl.getError() || !ok || gl.checkFramebufferStatus(FRAMEBUFFER)!==FRAMEBUFFER_COMPLETE){
      if(quality===levels.length+4) {
        blur();
        state.overlay=notice('Try a smaller window or another browser');
        return;
      }
      if(quality<levels.length) levels.splice(quality,1);
      else ++quality;
      resize();
    }
  }
  function draw() {
    // Resizing discards the displayed canvas. Do it only when this same
    // callback will paint the new size, including while paused in Safari.
    if(resizePending) {
      resize();
      resizePending=false;
      if(state.overlay) return;
    }
    header.set(values);
    header[TEXT_SCALE]=Math.min(1.5,Math.max(1,580/Math.min(innerWidth,innerHeight)));
    gl.bufferSubData(UNIFORM_BUFFER,0,header);
    gl.bindFramebuffer(FRAMEBUFFER,samples?ms:lake);
    gl.enable(DEPTH_TEST);
    gl.clear(DEPTH_BUFFER_BIT);
    gl.useProgram(world);
    gl.drawArrays(TRIANGLES,0,DRAW_COUNT);
    if(samples){
      gl.bindFramebuffer(DRAW_FRAMEBUFFER,lake);
      gl.blitFramebuffer(0,0,width,height,0,0,width,height,COLOR_BUFFER_BIT,NEAREST);
      gl.invalidateFramebuffer(READ_FRAMEBUFFER,[COLOR_ATTACHMENT0,DEPTH_ATTACHMENT]);
    }
    gl.bindFramebuffer(FRAMEBUFFER,null);
    gl.disable(DEPTH_TEST);
    gl.useProgram(finish);
    gl.drawArrays(TRIANGLES,0,3);
  }
  const audio=makeAudio(state);
  let last, stamp, frames=0, show=false, warmup=0;
  // Measure refresh over half a second. iOS can deliver a short interval
  // right after a long one without missing a single frame.
  function resetTiming(){
    last=stamp=undefined;
    budget=1/60;
    clean=0;
  }
  function action(before,restart) {
    const mode=values[MODE];
    if(restart || mode!==before && (before===TITLE||before===RESULTS||mode===TITLE)) {
      audio.reset();
      warmup=0;
    }
    if(before!==mode || restart) {
      last=stamp=undefined;
      dirty=true;
    }
    if(mode===PAUSED) audio.suspend();
    else audio.resume();
  }
  const poll=controls(state,action,()=>{
    show=!show;
    fps.textContent='';
    stamp=undefined;
  },pause);
  function blur() {
    game.blur();
    audio.suspend();
    dirty=true;
    resetTiming();
  }
  window.onblur=blur;
  window.onfocus=canvas.onpointerup=audio.wake;
  document.onvisibilitychange=()=>document.hidden?blur():audio.wake();
  window.onresize=()=>{resetTiming();dirty=resizePending=true;};
  canvas.addEventListener('webglcontextlost',event=>{
    event.preventDefault();
    blur();
    state.overlay??=notice('Waiting for WebGL 2 to recover');
  });
  // Register these handlers before compiling the first shader. A graphics
  // reset can happen even while the first frame is being prepared.
  canvas.addEventListener('webglcontextrestored',restore);
  function restore() {
    state.overlay?.remove();
    state.overlay=null;
    try {
      if(!gl.isContextLost()) {
        graphics();
        draw();
        audio.wake();
      }
    } catch(error) {
      if(!gl.isContextLost()) state.overlay=failed(error);
    }
  }

  function frame(now) {
    if(!document.hidden && !state.overlay && !gl.isContextLost()) {
      if(dpr!==devicePixelRatio)window.onresize();
      poll();
      if(values[MODE]!==PAUSED||dirty) {
        const elapsed=last?(now-last)/1000:0;
        last=now;
        const dt=Math.min(.067,elapsed);
        const drift=audio.drift(dt);
        // An output device can report "running" while its clock is still
        // stopped. Keep steering and wind responsive during the opening glide.
        // Match the song before the first gate, without rewinding or blocking
        // play if the browser never grants audio access.
        const time=values[TIME];
        if(values[MODE]===FLYING && time<.8 && (warmup+=dt)<1.5 && (drift!=null || warmup<.12)){
          game.advance(dt);
          values[TIME]=time+Math.max(0,Math.min(dt*1.12,dt+(drift??-dt)));
        } else game.advance(dt+Math.max(-dt*.12,Math.min(dt*.12,drift*.085)));
        draw();
        dirty=false;
        pause.hidden=!touch||values[MODE]!==FLYING;
        if(!stamp){stamp=now;frames=late=0;}
        else {
          if(elapsed>budget*1.2) ++late;
          if(++frames && now-stamp>=500) {
            const period=(now-stamp)/(1000*frames);
            if(show) fps.textContent=Math.round(1/period)+' FPS'+(innerWidth<600?'':' · '+width+'×'+height+(samples?' · '+samples+'×':''));
            if(period<budget*.88) budget=period;
            // A window can move back to 60 Hz without a resize event.
            if(budget<.014 && period>.015 && period<.018) budget=1/60;
            if(period>budget*1.025) clean=0;
            else if(quality && ++clean>=12){ --quality;clean=0;resizePending=true; }
            if(period>budget*1.06 && late>2 && quality<levels.length+4){ ++quality;resizePending=true; }
            stamp=now;
            frames=late=0;
          }
        }
      }
    }
    requestAnimationFrame(frame);
  }
  restore();
  requestAnimationFrame(frame);
}
launch().catch(failed);
