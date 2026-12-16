// iconutil re-encodes PNGs at its default compression. Recompress the
// embedded PNGs losslessly, keeping the small ARGB icons and icon metadata.
import {readFileSync, writeFileSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {join} from 'node:path';

const [, , file, tmp, pngcrush] = process.argv;
const bundle = readFileSync(file);
if (bundle.toString('ascii', 0, 4) !== 'icns' || bundle.readUInt32BE(4) !== bundle.length)
  throw Error('Invalid ICNS header');
const parts = [bundle.subarray(0, 8)];
for (let i=8; i<bundle.length;) {
  const size = bundle.readUInt32BE(i+4);
  if (size<8 || i+size>bundle.length) throw Error('Invalid ICNS element');
  const item = bundle.subarray(i, i+size);
  i += size;
  if (size<16 || item.readUInt32BE(8) !== 0x89504e47) {
    parts.push(item);
    continue;
  }
  const input = join(tmp, 'icon.png'), output = join(tmp, i+'.png');
  writeFileSync(input, item.subarray(8));
  execFileSync(pngcrush, ['-q', '-reduce', '-rem', 'eXIf', input, output]);
  const png = readFileSync(output);
  if (png.length+8 >= size) {
    parts.push(item);
    continue;
  }
  const header = Buffer.from(item.subarray(0, 8));
  header.writeUInt32BE(png.length+8, 4);
  parts.push(header, png);
}
const result = Buffer.concat(parts);
result.writeUInt32BE(result.length, 4);
writeFileSync(file, result);
