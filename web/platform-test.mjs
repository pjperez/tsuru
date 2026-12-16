// Feed the shipped entry point deterministic display and audio clocks.
// The GPU is a stub here. Use a browser to check pixels and frame times.
import assert from 'node:assert/strict';
import {runInNewContext} from 'node:vm';

export async function platformTest(code,bytes) {
  let values,frame,pump,clock,now=100,samples;
  // Setting either canvas dimension discards the frame, even when WebGL
  // is healthy. Only a draw to the default framebuffer makes it visible.
  let visible=false,drawTarget=null;
  let lost=true,notice,counts=null,complete=true;
  const attempts=[],events={};
  const noop=()=>{};
  const gl=new Proxy({
    isContextLost:()=>lost,
    getProgramParameter:()=>true,
    getInternalformatParameter:()=>counts,
    checkFramebufferStatus:()=>complete?36053:0,
    getError:()=>0,
    bufferData(target,data){values=new Float32Array(data.buffer,data.byteOffset,16);},
    renderbufferStorageMultisample(target,n){samples=n;},
    bindFramebuffer(target,buffer){
      if(target===36160 || target===36009) drawTarget=buffer;
    },
    createFramebuffer:()=>({}),
    drawArrays(){if(drawTarget===null) visible=true;},
  },{get:(target,key)=>target[key]??noop});
  const canvas=new Proxy({
    getContext(type,options){
      assert.equal(type,'webgl2');
      attempts.push(options.powerPreference);
      return options.powerPreference?null:gl;
    },
    addEventListener(type,fn){events[type]=fn;},
  },{
    set(target,key,value){
      if(key==='width'||key==='height') visible=false;
      return Reflect.set(target,key,value);
    }
  });
  const fps={},pause={addEventListener:noop},listeners={};
  const body={children:[canvas,fps,pause],append(element){notice=element;}};
  const env={
    bytes,innerWidth:1280,innerHeight:800,devicePixelRatio:1,
    navigator:{},matchMedia:()=>({matches:false}),
    document:{
      body,hidden:false,querySelector:()=>canvas,
      createElement:()=>({style:{},children:[{},{}],remove(){notice=undefined;}}),
    },
    addEventListener:(type,fn)=>{listeners[type]=fn;},
    requestAnimationFrame:fn=>{frame=fn;},
    setInterval:fn=>{pump=fn;return 1;},clearInterval:()=>{pump=undefined;},
    AudioContext:class {
      constructor(){clock=this;this.currentTime=0;this.state='suspended';}
      async resume(){this.state='running';}
      async suspend(){this.state='suspended';}
      createBuffer(channels,n){return {getChannelData:()=>new Float32Array(n)};}
      createBufferSource(){return {connect:noop,stop:noop,start:noop};}
    }
  };
  env.window=env;
  await runInNewContext(code,env,{timeout:2000});
  assert.equal(typeof frame,'function',body.textContent);
  assert.deepEqual(attempts,['high-performance',undefined]);
  const event=(code,type='keydown')=>listeners[type]({code,preventDefault:noop});
  function loseContext() {
    lost=true;
    visible=false;
    let recoverable=false;
    events.webglcontextlost({preventDefault(){recoverable=true;}});
    assert.ok(recoverable && notice);
  }
  function restoreContext() {
    lost=false;
    events.webglcontextrestored();
    assert.ok(!notice && visible);
  }
  function tick(hz,count,playing=false) {
    for(let i=0;i<count;i++) {
      if(playing) clock.currentTime+=1/hz;
      pump?.();
      frame(now+=1000/hz);
      assert.ok(visible,'Canvas cleared after the last screen draw at '+hz+' Hz');
    }
  }

  // The GPU can reset between getContext and the first shader. A device
  // without a list of supported sample counts can still draw without MSAA.
  assert.ok(!visible);
  loseContext();
  restoreContext();
  assert.equal(samples,0);

  // A device can spend half a second in the running state before the
  // first block advances. Controls and wind must respond during that time.
  event('Enter');
  event('KeyD');
  tick(60,28);
  assert.equal(clock.state,'running');
  assert.ok(values[4]>1 && values[7]>.4);
  assert.ok(values[2]<.01,'The flight ran ahead of the song at startup');
  event('KeyD','keyup');
  tick(60,180,true);
  assert.ok(Math.abs(values[2]-clock.currentTime)<.01);
  const time=values[2];
  loseContext();
  event('Enter');
  frame(now+=500);
  assert.ok(!visible);
  assert.equal(clock.state,'suspended');
  counts=[4,2];
  restoreContext();
  assert.equal(samples,4);
  assert.deepEqual([values[3],values[2]],[3,time]);
  event('Enter');
  assert.equal(clock.state,'running');
  env.onblur();
  assert.equal(values[3],3);
  assert.equal(clock.state,'suspended');
  event('Escape');
  event('KeyF');
  tick(120,124);
  assert.match(fps.textContent,/120 FPS/);
  tick(60,125);
  assert.match(fps.textContent,/60 FPS/);
  assert.equal(samples,4,'Moving to a 60 Hz display must retain full quality');
  // Observed in iPhone Safari while playing with audio. These three frames
  // still take exactly 50 ms.
  for(let i=0;i<100;i++) for(const ms of [17,21,12]) tick(1000/ms,1);
  assert.equal(samples,4,'Jitter at 60 FPS must not reduce quality');
  env.devicePixelRatio=1.5;
  tick(60,45);
  assert.equal(canvas.width,1920);
  tick(30,120);
  assert.equal(samples,0);
  assert.equal(canvas.width,960);
  tick(60,2360);
  assert.equal(samples,4);
  assert.equal(canvas.width,1920);
  event('Enter');
  event('KeyP');
  tick(60,2);
  assert.equal(values[3],3);
  env.innerWidth=400;
  env.onresize();
  assert.ok(visible,'Resizing while paused discarded the previous frame');
  tick(60,1);
  assert.equal(canvas.width,600);
  complete=false;
  env.onresize();
  frame(now+=17);
  assert.ok(notice && !visible,'Show a recovery link if no framebuffer fits');
  console.log('WebGL fallback and restoration, audio warm-up, input and adaptive quality passed');
}
