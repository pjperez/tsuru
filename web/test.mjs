import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
import {deflateRawSync,inflateRawSync} from 'node:zlib';
import {page} from './pack.mjs';
import {platformTest} from './platform-test.mjs';

const read = file=>readFileSync(new URL(file,import.meta.url));
const html=read('./dist/TSURU.html');
assert.ok(html.length<=16*1024,'The standalone HTML must fit in 16 KiB');
const text=new TextDecoder('utf-8',{fatal:true}).decode(html);

// Execute the shipped loader, stopping immediately before its game boots.
// This exercises the 7-bit encoding, UTF-8 conversion and native decompressor.
async function unpack(document) {
  const script=document.match(/<script>(.*)<\/script>$/s)?.[1];
  assert.ok(script);
  const payload=script.split("of '")[1]?.split("'")[0];
  assert.ok(payload && !payload.includes('<'));
  assert.ok(!/[\r\n\x00]/.test(script));
  const result=await runInNewContext(script,{
    Uint8Array, Response, DecompressionStream, TextDecoder,
    Function:(param,code)=>bytes=>({param,code,bytes:Buffer.from(bytes)}),
  },{timeout:2000});
  assert.equal(result.param,'bytes');
  return result;
}
const {code,bytes}=await unpack(text);
const wasm=read('./dist/core.wasm');
const header=read('../paper.h').toString();
const offset=Number(header.match(/#define OFFSET (\d+)/)[1]);
const packed=Buffer.from(header.match(/paper\[\]=\{([^}]+)\}/)[1].split(',').map(Number));
const tables=inflateRawSync(packed.subarray(2)).subarray(offset);
assert.deepEqual(bytes,Buffer.concat([wasm,tables,read('./dist/game.js')]));
assert.equal(code,read('./dist/game.js').toString());
assert.equal(typeof Function('bytes',code),'function');
assert.equal((code.match(/#version 300 es/g)||[]).length,1);
assert.ok(!/\b(fetch|XMLHttpRequest|import|Worker|WebSocket)\b/.test(code));
const stages=read('./dist/shader.txt').toString().split('@');
assert.equal(stages.length,4);
// Test the packed shader, where variable names have already been shortened.
const scene=stages[2];
assert.ok(code.includes(scene));
const body=scene.slice(scene.lastIndexOf('void main()'));
const face=body.indexOf('cross(dFdy(');
assert.ok(face>=0 && face<body.indexOf('return;'),
  'Evaluate the face derivatives before the sky returns');
assert.match(body,/if\((\w+)>1e-20&&\1<1e20\)[^;]+inversesqrt\(\1\)/,
  'Degenerate triangles must keep their ambient light');
for(const n of [1,2,3,7,8,255,256,1025,4096]) {
  const raw=Buffer.from(Array.from({length:n},(_,i)=>(i*31)^(i>>3)));
  const test=await unpack(page(deflateRawSync(raw,{level:0}),n));
  assert.deepEqual(test.bytes,raw);
  assert.equal(test.code,'');
}
console.log('Single HTML, '+html.length+' bytes. Loader, Wasm, tables, shader and JS verified');

const module=await WebAssembly.compile(wasm);
assert.deepEqual(WebAssembly.Module.imports(module),[]);
function create() {
  const game=new WebAssembly.Instance(module).exports;
  const memory=game.memory.buffer;
  new Uint8Array(memory,game.assets(),tables.length).set(tables);
  const base=game.init(),v=new Float32Array(memory,base,16);
  const gates=new Int32Array(memory,base+64,64);
  const press=key=>{game.button(key,1);game.button(key,0);};
  function pilot(bot) {
    const bar=Math.floor(v[2]*.5)+1,gate=gates[bar],low=gate>16;
    const dt=2*bar-v[2],delta=gate-32*low-v[4]-v[5]*.85;
    const move=bot&&v[3]===1&&gate!==99&&dt<=(bot===1?1.82:1.25);
    game.button(68,+(move&&delta>.12));
    game.button(65,+(move&&delta<-.12));
    game.button(83,+(move&&low&&dt<.86));
  }
  return {game,v,press,pilot,memory};
}

// Drive the real button API outside the binary. The demo has no test pilot.
for(const hz of [30,60,90,120,144]) {
  for(const bot of [0,1,2]) {
    const {game,v,press,pilot}=create();
    press(13);
    for(let i=0;i<106*hz && v[3]===1;i++){pilot(bot);game.advance(1/hz);}
    assert.equal(v[3],2);
    assert.equal(v[8],bot?40:10,'Score at '+hz+' Hz with pilot '+bot);
    press(13);
    assert.equal(v[9],bot?40:10);
    assert.equal(v[8],0);
  }
}
console.log('15 flights at 30, 60, 90, 120 and 144 Hz. Idle 10/40, both pilots 40/40');

{
  const {game,v,press}=create();
  function step(n){while(n--)game.advance(1/60);}
  game.button(65,1);
  step(15);
  assert.ok(v[4]<-1);
  game.button(65,0);
  game.button(39,1);
  game.button(32,1);
  step(24);
  assert.ok(v[6]>.8 && v[5]>.8);
  game.blur();
  const t=v[2];
  step(60);
  assert.deepEqual([v[3],v[2]],[3,t]);
  press(13);
  step(60);
  assert.ok(v[6]<.01);
  press(80);
  assert.equal(v[3],3);
  press(82);
  assert.equal(v[2],0);
  game.steer(8,1);
  step(40);
  assert.ok(v[4]>4);
  press(67);
  assert.equal(v[12],1);
  press(27);
  assert.equal(v[3],0);
  game.pad(4096,32767);
  step(30);
  assert.ok(v[3]===1 && v[4]>1.5 && v[6]>.7);
  game.pad(16,0);
  assert.equal(v[3],3);
  assert.equal(game.audio(769),0);
}
console.log('Keyboard, gamepad, steering, dive, pause, focus loss, restart and calm mode passed');

{
  const {game,v,press,pilot,memory}=create();
  const hash=createHash('sha256');
  press(13);
  for(let tick=0;tick<120*106;tick++) {
    hash.update(new Uint8Array(memory,game.audio(400),1600));
    pilot(1);
    game.advance(1/120);
  }
  assert.deepEqual([v[3],v[8],v[9]],[2,40,40]);
  // Reference PCM for the original score and the first scripted flight.
  assert.equal(hash.digest('hex'),'67f9b7903efcd689ce34aeb7d6c236d43e7539464f607f6d803dc1a5a1164215');
  press(77);
  for(let i=0;i<30;i++)game.audio(400);
  const muted=new Int16Array(memory,game.audio(400),800);
  assert.ok(muted.every(n=>n===0));
  press(77);
  game.audio(400);
  assert.ok(muted.some(n=>n!==0));
}
console.log('106 s of 48 kHz stereo matches the reference. Mute and unmute passed');

await platformTest(code,bytes);
