// Expose only the finished game. The build directory also contains diagnostic
// files which the HTML does not need, and which are never served.
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';

const file=new URL('./dist/TSURU.html',import.meta.url);
const port=Number(process.env.PORT||4177);
const host=process.env.HOST||'0.0.0.0';
await readFile(file);
createServer(async(req,res)=>{
  const path=req.url.split('?')[0];
  if(!['/','/TSURU.html','/download'].includes(path) || !['HEAD','GET'].includes(req.method)) {
    res.writeHead(404).end();
    return;
  }
  try {
    const body=await readFile(file);
    if(path==='/download') res.setHeader('Content-Disposition','attachment; filename="TSURU-16K.html"');
    res.writeHead(200,{
      'Content-Type':'text/html; charset=utf-8','Content-Length':body.length,
      'Cache-Control':'no-store','X-Content-Type-Options':'nosniff',
    });
    res.end(req.method==='HEAD'?undefined:body);
  } catch {
    res.writeHead(503).end('Build TSURU with npm run build first.');
  }
}).listen(port,host,()=>console.log('TSURU 16K listening on '+host+' port '+port));
