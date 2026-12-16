// Encode seven bits per UTF-8 byte in a single quoted script string. Reserved
// characters take the next seven-bit group with them in a two-byte code point.
// The last group may be padded. The decoder writes a fixed number of bytes.
const reserved = [0,10,13,39,60,92];
export function encode(bytes) {
  let bits=0, n=0, groups=[];
  for (const byte of bytes) {
    bits=(bits<<8)|byte;
    n+=8;
    while (n>=7) groups.push((bits>>(n-=7))&127);
  }
  if (n) groups.push((bits<<(7-n))&127);
  let text='';
  for (let i=0; i<groups.length; ++i) {
    const value=groups[i], index=reserved.indexOf(value);
    text+=String.fromCharCode(index<0 ? value : 128*(index+1)+(groups[++i]||0));
  }
  return text;
}

// The decoder accepts only the game's embedded data. Nothing is fetched.
export function page(compressed, jsOffset) {
  const title='<!doctype html><meta charset=utf-8><title>TSURU 鶴</title><link rel=icon href=data:,><meta name=viewport content="width=device-width,initial-scale=1">';
  const decode="let b=new Uint8Array("+compressed.length+"),i=0,n=0,q=0;function u(x){q=q<<7|x;if((n+=7)>7)b[i++]=q>>(n-=8)}for(let c of '"+encode(compressed)+"'){let x=c.charCodeAt();if(x>127)u([,"+reserved+"][x>>7]);u(x&127)}";
  const run="(async()=>new Response(new Response(b).body.pipeThrough(new DecompressionStream('deflate-raw'))).arrayBuffer().then(d=>Function('bytes',new TextDecoder().decode(d.slice("+jsOffset+")))(new Uint8Array(d))))().catch(e=>document.body.textContent=e)";
  return title+'<body style=margin:0;background:#061418;color:white><script>'+decode+run+'</script>';
}
