import {readFileSync, writeFileSync, existsSync, mkdtempSync, rmSync, mkdirSync} from 'node:fs';
import {createRequire} from 'node:module';
import {execFileSync} from 'node:child_process';
import {tmpdir, homedir} from 'node:os';
import {basename, join} from 'node:path';
import {fileURLToPath} from 'node:url';
import {inflateRawSync, deflateRawSync} from 'node:zlib';
import {minify} from 'terser';
import {deflateAsync} from '@gfx/zopfli';
import {models, cfg} from '../folds.mjs';
import {song} from '../music.mjs';
import {page} from './pack.mjs';

process.chdir(fileURLToPath(new URL('.',import.meta.url)));
const read = file=>readFileSync(file,'utf8').replaceAll('\r\n','\n');
const fast = process.argv.includes('--quick');
const limit = 16*1024;
const squeeze = b=>deflateRawSync(b,{level:9});

function wasm() {
  const dir=mkdtempSync(join(tmpdir(),'tsuru16-'));
  try {
    const obj=join(dir,'core.o'), output=join(dir,'core.wasm');
    execFileSync(process.env.CLANG||'clang',['--target=wasm32','-Oz','-ffreestanding','-mbulk-memory',
      '-nostdlib','-fno-ident','-c','core.c','-o',obj]);
    // Apple's command line tools include Clang but may lack wasm-ld.
    const triple=(process.arch==='arm64'?'aarch64':'x86_64')+'-apple-darwin';
    const root=process.env.RUSTUP_HOME||join(homedir(),'.rustup');
    const rust=join(root,'toolchains/stable-'+triple,'lib/rustlib',triple,'bin/rust-lld');
    const ld=process.env.WASM_LD || (process.platform==='darwin' && existsSync(rust) ? rust : 'wasm-ld');
    const flags=basename(ld,'.exe')==='rust-lld'?['-flavor','wasm']:[];
    execFileSync(ld,[...flags,'--no-entry','--export-memory','--strip-all',obj,'-o',output]);
    const opt=createRequire(import.meta.url).resolve('binaryen/bin/wasm-opt');
    const small=join(dir,'small.wasm');
    execFileSync(process.execPath,[opt,'-Oz','--converge','--enable-bulk-memory','--enable-nontrapping-float-to-int',output,'-o',small]);
    return readFileSync(small);
  } finally { rmSync(dir,{recursive:true,force:true}); }
}

// Do not regenerate the Windows release header.
const header=read('../paper.h');
const value=key=>Number(header.match(new RegExp('#define '+key+' (\\d+)'))[1]);
const packed=Buffer.from(header.match(/paper\[\]=\{([^}]+)\}/)[1].split(',').map(Number));
const data=inflateRawSync(packed.subarray(2)).subarray(value('OFFSET'));
const vertices=3+12*(cfg.ISLANDS+cfg.SHRINES+cfg.FLOCK+cfg.PARTS);
if (vertices!==value('VERTICES') || !data.subarray(256).equals(Buffer.concat([models,song])))
  throw Error('Asset tables disagree with paper.h');

function shaders() {
  let text=read('lake.glsl').replace(/@([A-Z]+)/g,(_,s)=>{
    if (s==='SCENE') return vertices-3;
    if (!Object.hasOwn(cfg,s)) throw Error('Unknown constant '+s);
    return cfg[s];
  }).replace(/\/\/ @\w+\n/g,'@').replace(/\/\/[^\n]*/g,' ');
  // Shorten identifiers across all shader stages, preserving the std140 layout.
  const identifiers=/(?<!\.)\b[A-Za-z]\w+\b/g;
  const counts=new Map();
  for(const token of text.match(/\b[A-Z]\w+\b/g) || []) counts.set(token,0);
  for(const [,token] of text.matchAll(/\b(?:float|int|uint|vec[234]|bool|void)\s+(\w{3,})\b/g))
    if(token!=='main') counts.set(token,0);
  for(const name of text.match(identifiers))
    if(counts.has(name)) counts.set(name,counts.get(name)+1);
  const rename=new Map();
  let i=0;
  for (const [name] of [...counts].sort((a,b)=>b[1]-a[1])) {
    let id;
    do { id = (i<26?'':String.fromCharCode(96+Math.floor(i/26))) + String.fromCharCode(65+i++%26); }
    while (new RegExp('\\b'+id+'\\b').test(text));
    rename.set(name,id);
  }
  return text.replace(identifiers,m=>rename.get(m)??m)
    .replace(/\s+/g,' ').replace(/\s*([{}()[\],;=:?<>!%^&|+*\/-])\s*/g,'$1').trim();
}

const core=wasm();
const shader=shaders();
// Inline WebGL constants and layout values when packing the game.
const defines={
  WIDTH:0, HEIGHT:1, TIME:2, MODE:3, PLAYER_X:4, TEXT_SCALE:14,
  TITLE:0, FLYING:1, RESULTS:2, PAUSED:3,
  VERTEX_SHADER:35633, FRAGMENT_SHADER:35632, LINK_STATUS:35714, DYNAMIC_DRAW:35048,
  TEXTURE_MIN_FILTER:10241, NEAREST:9728, COLOR_ATTACHMENT0:36064, RGBA8:32856,
  DEPTH_COMPONENT24:33190, SAMPLES:32937, RGBA:6408, UNSIGNED_BYTE:5121,
  DEPTH_ATTACHMENT:36096, FRAMEBUFFER_COMPLETE:36053, DEPTH_TEST:2929, DRAW_FRAMEBUFFER:36009,
  COLOR_BUFFER_BIT:16384, READ_FRAMEBUFFER:36008, DEPTH_BUFFER_BIT:256, TRIANGLES:4,
  SHADER_SOURCE:shader, WASM_LENGTH:core.length, TABLE_END:core.length+data.length,
  DRAW_COUNT:vertices, STATE_LENGTH:320+models.length,
};
const source=['audio.js','controls.js','game.js'].map(read).join('\n');
const {code}=await minify(source,{ecma:2020,toplevel:true,compress:{passes:3,global_defs:defines}});
const input=Buffer.concat([core,data,Buffer.from(code)]);
const compressed=fast?squeeze(input):Buffer.from(await deflateAsync(input,{numiterations:240,blocksplittingmax:0}));
if (!inflateRawSync(compressed).equals(input)) throw Error('Compression round trip failed');
const html=page(compressed,core.length+data.length);
const total=Buffer.byteLength(html);
for(const [name,bytes] of Object.entries({core,tables:data,shader:Buffer.from(shader),runtime:Buffer.from(code.replace(shader,''))}))
  console.log(name,bytes.length,'bytes, deflate alone',squeeze(bytes).length);
console.log('Packed',compressed.length,'bytes, HTML',total,'bytes, headroom',limit-total);
if(!fast && total>limit) throw Error('Single-file build exceeds 16 KiB');
mkdirSync('dist',{recursive:true});
writeFileSync('dist/core.wasm',core);
writeFileSync('dist/shader.txt',shader);
writeFileSync('dist/game.js',code);
writeFileSync('dist/TSURU.html',html);
