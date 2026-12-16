// Translate the three entry points in lake.hlsl at build time. Keep a single
// copy of the art, course, procedural geometry, lighting, water and lettering.
import {readFileSync, writeFileSync} from 'node:fs';
import {inflateRawSync, deflateRawSync} from 'node:zlib';
import {cfg, models} from '../folds.mjs';

const file = name => readFileSync(new URL('../' + name, import.meta.url), 'utf8').replaceAll('\r\n', '\n');
const packed = file('paper.h');
const vertices = 3 + 12 * (cfg.ISLANDS + cfg.SHRINES + cfg.FLOCK + cfg.PARTS);
if (!packed.includes('#define VERTICES ' + vertices + '\n') ||
    !packed.includes('#define MODELS_SIZE ' + models.length + '\n')) {
  throw Error('Geometry changed. Regenerate paper.h with node forge.mjs first.');
}

let shader = file('lake.hlsl').replace(/@(\w+)/g, (_, key) => {
  if (!Object.hasOwn(cfg, key)) throw Error('Unknown geometry constant ' + key);
  return cfg[key];
});

// Only translate known syntax. Fail the build here if the upstream interface
// changes, instead of silently turning off a shader feature.
function change(from, to) {
  if (!shader.includes(from)) throw Error('Unexpected lake.hlsl (missing ' + from + ')');
  shader = shader.replaceAll(from, to);
}

function takeDeclaration(pattern, name) {
  const match = shader.match(pattern);
  if (!match) throw Error('Unexpected lake.hlsl (missing ' + name + ')');
  shader = shader.replace(match[0], '');
  return match[0];
}

const vertex = takeDeclaration(/struct Vertex \{[^}]*\};/, 'struct Vertex');
const flight = takeDeclaration(/cbuffer Flight \{[^}]*\}/, 'cbuffer Flight');
const fields = [...flight.matchAll(/\b[A-Z]\w*/g)].map(m => m[0]).slice(1);
const aliases = fields.map(field => '#define ' + field + ' (state.' + field + ')').join('\n');
const unalias = fields.map(field => '#undef ' + field).join('\n');

// HLSL global expressions depend on each frame's constant buffer. Make them
// per-invocation values in a small, inlined Metal struct.
change('static ', '');
change('Vertex v(uint id:SV_VertexID)', 'Vertex v(uint id)');
change('(Vertex)0', '{}');
change('float4 p(Vertex v):SV_Target', 'float4 p(Vertex v)');
change('Texture2D Screen;', '');
change('float4 f(float4 pos:SV_Position):SV_Target',
       'float4 f(float4 pos, texture2d<float, access::read> screen)');
change('Screen.Load(int3(xy,0))', 'screen.read(uint2(xy))');
change('Screen.Load(int3(clamp(xy+ripple,0,Size-1),0))',
       'screen.read(uint2(clamp(xy+ripple,float2(0),Size-1)))');
change('clip(.53-abs(l.x)-l.y*l.y*.5);',
       'if (.53-abs(l.x)-l.y*l.y*.5 < 0) discard_fragment();');
change('float4 l=(a>>uint4(12,8,4,0))&15;', 'float4 l=float4((uint4(a)>>uint4(12,8,4,0))&15u);');
change('lerp(dot(c,float3(.22,.69,.09)),c,1.16)', 'lerp(float3(dot(c,float3(.22,.69,.09))),c,1.16)');
// Evaluate derivatives before the sky returns. Keep ambient light on
// degenerate faces rather than normalizing zero and turning a gate black.
change('float3 w=v.at;', 'float3 w=v.at;\n  float3 n=cross(ddy(w),ddx(w));');
change('float3 normal=normalize(cross(ddy(w),ddx(w)))*sign(v.tint.w);',
       `float d=dot(n,n);
  float3 normal=0;
  if(d>1e-20 && d<1e20)normal=n*(sign(v.tint.w)*rsqrt(d));`);
for (const hint of ['[branch]', '[loop]', '[unroll]']) change(hint, '');
for (const [hlsl, msl] of Object.entries({
  frac:'fract', lerp:'mix', ddx:'dfdx', ddy:'dfdy', smoothstep:'ramp',
})) change(hlsl+'(', msl+'(');
// Metal requires exact argument types for mathematical overloads.
change('sin(i)', 'sin(float(i))');
change('min(1,', 'min(1.f,');
change('min(0,', 'min(0.f,');
change('max(0,', 'max(0.f,');
change('(Pulse,0)', '(Pulse,0.f)');
// Avoid selecting references to float3 fields in the temporary Lake object.
// On Apple GPUs the nested conditional otherwise produces black shrine beams.
change('color=b.z==0?Ink:b.z==2?Gold:Lacquer;',
       'color=Lacquer; if(b.z==0)color=Ink; if(b.z==2)color=Gold;');
change('color=Chain>=8?Gold:Lacquer;', 'color=Lacquer; if(Chain>=8)color=Gold;');

const source = [
  '#include <metal_stdlib>',
  'using namespace metal;',
  flight.replace('cbuffer','struct') + ';',
  'static_assert(sizeof(Flight) == ' + (320+models.length) + ', "Wrong flight layout");',
  vertex.replace(':SV_Position', ' [[position]]')
        .replace('nointerpolation ', '').replace(':COLOR', ' [[flat]]')
        .replace(/:TEXCOORD1?/g,''),
  '// Several transitions deliberately use descending edges, undefined by MSL smoothstep.',
  'inline float ramp(float a, float b, float x) {',
  '  float t = saturate((x-a)/(b-a));',
  '  return t*t*(3-2*t);',
  '}',
  'struct Lake {',
  '  constant Flight& state;',
  aliases,
  shader,
  unalias,
  '};',
  'vertex Vertex project(uint id [[vertex_id]], constant Flight& state [[buffer(0)]]) {',
  '  return Lake{state}.v(id);',
  '}',
  'fragment float4 paint(Vertex v [[stage_in]], constant Flight& state [[buffer(0)]]) {',
  '  return Lake{state}.p(v);',
  '}',
  'fragment float4 water(float4 pos [[position]], constant Flight& state [[buffer(0)]],',
  '                      texture2d<float, access::read> screen [[texture(0)]]) {',
  '  return Lake{state}.f(pos, screen);',
  '}',
].join('\n');
// The shared Windows blob begins with HLSL. Replace just that prefix with
// Metal and keep the original aligned gate, model, glyph and score tables.
const bytes = Buffer.from(packed.match(/paper\[\]=\{([0-9, \n]+)\}/)[1].split(',').map(Number));
const data = inflateRawSync(bytes.subarray(2));
const offset = Number(packed.match(/#define OFFSET (\d+)/)[1]);
if (bytes.toString('ascii', 0, 2) !== 'CK' || !offset ||
    data.length !== offset + 256 + models.length + 8*960) throw Error('Unexpected paper.h layout');
const metal = Buffer.from(source + '\n');
const tableStart = (metal.length + 3) & ~3;
const raw = Buffer.concat([metal, Buffer.alloc(tableStart - metal.length), data.subarray(offset)]);
const payload = deflateRawSync(raw, {level: 9});
writeFileSync(process.argv[2], [
  '#define SOURCE_SIZE ' + metal.length,
  '#define RAW_SIZE ' + raw.length,
  '#define OFFSET ' + tableStart,
  '#define MODELS_SIZE ' + models.length,
  '#define VERTICES ' + vertices,
  'static const unsigned char paper[]={67,75,' + payload.join(',') + '};',
  '',
].join('\n'));
if (process.argv[3]) writeFileSync(process.argv[3], metal);
