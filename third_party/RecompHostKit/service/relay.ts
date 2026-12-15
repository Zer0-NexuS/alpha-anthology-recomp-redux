import {randomBytes,createHash,timingSafeEqual} from 'node:crypto';

// A single persistent room owner. No database, game images, remote files,
// executable messages, save states, uploads, or packet/token/IP logs.
const H32=/^[0-9a-f]{32}$/,H64=/^[0-9a-f]{64}$/;
const random=n=>randomBytes(n).toString('hex');
const hash=s=>createHash('sha256').update(s).digest();
const integer=(n,a,b)=>Number.isSafeInteger(n)&&n>=a&&n<=b;
class Failure extends Error{constructor(status,message){super(message);this.status=status;}}
function need(ok,status=400,message='Invalid request'){if(!ok)throw new Failure(status,message);}
function fields(d,keys){need(d&&typeof d==='object'&&!Array.isArray(d)&&Object.keys(d).every(k=>keys.includes(k)));}
function json(text){let depth=0,quoted=false,escaped=false;for(const c of text){if(quoted){if(escaped)escaped=false;else if(c==='\\')escaped=true;else if(c==='"')quoted=false;}else if(c==='"')quoted=true;else if(c==='{'||c==='[')need(++depth<=8);else if(c==='}'||c===']')need(--depth>=0);}try{return JSON.parse(text);}catch{throw new Failure(400,'Invalid JSON');}}
async function body(req){
 need(req.headers.get('content-type')?.split(';')[0]==='application/json',415,'JSON required');const length=req.headers.get('content-length');need(length===null||(/^\d+$/.test(length)&&Number(length)<=2048),413,'Request too large');
 need(req.body);const reader=req.body.getReader();let size=0,chunks=[];for(;;){const {done,value}=await reader.read();if(done)break;size+=value.length;if(size>2048){await reader.cancel();throw new Failure(413,'Request too large');}chunks.push(value);}const bytes=new Uint8Array(size);let offset=0;for(const chunk of chunks){bytes.set(chunk,offset);offset+=chunk.length;}
 try{return json(new TextDecoder('utf-8',{fatal:true}).decode(bytes));}catch(e){if(e instanceof Failure)throw e;throw new Failure(400,'Invalid JSON');}
}
function reply(data,status=200){return Response.json(data,{status,headers:{'cache-control':'no-store','x-content-type-options':'nosniff','strict-transport-security':'max-age=31536000'}});}
function bucket(capacity,perSecond){return {tokens:capacity,capacity,perSecond,last:Date.now()};}
function take(b,count=1){const now=Date.now();b.tokens=Math.min(b.capacity,b.tokens+Math.max(0,now-b.last)*b.perSecond/1000);b.last=now;if(b.tokens<count)return false;b.tokens-=count;return true;}
export function createRelay({port=Number(globalThis.Bun?.env.PORT||34280),hostname='0.0.0.0',clock=()=>Date.now(),maxRooms=128,runtime=globalThis.Bun}={}){
 if(!runtime?.serve)throw new Error('A Bun-compatible server runtime is required');
 const rooms=new Map(),admissions=new Map(),total=bucket(1000,200),traffic=bucket(32768,16384),bandwidth=bucket(8388608,4194304);let pending=0,stopping=false;
 function metadata(r){return {id:r.id,name:r.name,game:r.game,delay:r.delay,prediction:r.prediction,playing:r.playing,players:1+[...r.peers.values()].filter(p=>p.slot===1).length,spectators:[...r.peers.values()].filter(p=>p.slot>=2).length};}
 function admit(r,slot,role,id=0){const token=random(32),p={id,slot,role,digest:hash(token),expires:clock()+15000,ws:null,packets:bucket(slot===0?8192:1024,slot===0?4096:512),bytes:bucket(slot===0?2097152:262144,slot===0?1048576:131072),controls:bucket(8,2)};r.peers.set(id,p);return {protocol:1,room:metadata(r),peer:id,token,...(slot===0?{}:{invitation:`RHK:${r.id}:${slot===1?r.player:r.spectator}`})};}
 function authorize(req,r,id){const v=req.headers.get('authorization');need(typeof v==='string'&&/^Bearer [0-9a-f]{64}$/.test(v),401,'Authorization required');const digest=hash(v.slice(7));const candidates=id===undefined?[...r.peers.values()]:[r.peers.get(id)];const p=candidates.find(p=>p&&timingSafeEqual(p.digest,digest));need(p,401,'Invalid lobby admission');return p;}
 function push(p,data){if(p.ws?.readyState!==1)return;try{p.ws.send(data);}catch{p.ws.close(1011,'Connection interrupted');}}
 function members(r){const text=JSON.stringify({type:'members',peers:[...r.peers.values()].filter(p=>p.ws?.readyState===1).map(p=>({id:p.id,role:p.role}))});for(const p of r.peers.values())push(p,text);}
 function remove(r,p){if(!p||rooms.get(r.id)!==r||r.peers.get(p.id)!==p)return;r.peers.delete(p.id);p.ws?.close(1001,'Lobby connection closed');if(p.id===0){rooms.delete(r.id);for(const other of r.peers.values())other.ws?.close(1001,'Host left');r.peers.clear();}else members(r);}
 function cleanup(){for(const r of rooms.values())for(const p of [...r.peers.values()])if(!p.ws&&p.expires<clock())remove(r,p);for(const [k,b]of admissions)if(Date.now()-b.last>120000)admissions.delete(k);}
 function throttle(req,srv,op,limit){const ip=srv.requestIP(req)?.address||'unknown';const k=createHash('sha256').update(op+':'+ip).digest('hex');let b=admissions.get(k);if(!b){need(admissions.size<4096,429,'Admission busy');admissions.set(k,b=bucket(limit,limit/60));}need(take(b),429,'Please wait before retrying');}
 const server=runtime.serve({port,hostname,idleTimeout:10,maxRequestBodySize:2048,
  async fetch(req,srv){
   let counted=false;try{
    need(!stopping,503,'Service restarting');need(pending<256&&take(total),429,'Service busy');++pending;counted=true;
    need(!req.headers.has('origin'),403,'Browser connections are disabled');let bytes=0,count=0;for(const [k,v]of req.headers){bytes+=k.length+v.length;count++;}need(bytes<=4096&&count<=32,431,'Header limit');
    const url=new URL(req.url);need(url.search===''&&url.pathname.length<160,400,'Unexpected query');
    if(req.method==='GET'&&url.pathname==='/health')return reply({ok:true,protocol:1});
    if(req.method==='GET'&&url.pathname==='/')return reply({service:'Recomp HostKit Online',protocol:1,help:'Use Online Play in the game to create, browse or spectate a lobby.'});cleanup();
    const upgrade=url.pathname.match(/^\/ws\/([0-9a-f]{32})\/(0|[1-9][0-9]{0,4})$/);
    if(upgrade){need(req.method==='GET');const id=Number(upgrade[2]);need(id<=65535);const r=rooms.get(upgrade[1]);need(r,404,'Lobby closed');const p=authorize(req,r,id);need(!p.ws&&!p.upgrading&&p.expires>=clock(),409,'Admission expired or already connected');p.upgrading=true;if(!srv.upgrade(req,{data:{r,p}})){p.upgrading=false;throw new Failure(400,'WebSocket upgrade required');}p.expires=clock()+15000;return;}
    if(url.pathname==='/api/v1/rooms'&&req.method==='GET'){throttle(req,srv,'list',240);return reply({protocol:1,rooms:[...rooms.values()].filter(r=>r.peers.get(0)?.ws?.readyState===1).map(metadata)});}
    if(url.pathname==='/api/v1/rooms'&&req.method==='POST'){
     throttle(req,srv,'create',12);const d=await body(req);fields(d,['protocol','id','name','game','delay','prediction','player','spectator']);need(d.protocol===1&&typeof d.id==='string'&&H32.test(d.id)&&typeof d.game==='string'&&H64.test(d.game)&&typeof d.player==='string'&&H64.test(d.player)&&typeof d.spectator==='string'&&H64.test(d.spectator)&&d.player!==d.spectator&&!/^0+$/.test(d.player)&&!/^0+$/.test(d.spectator));need(integer(d.delay,0,6)&&integer(d.prediction,2,12));need(typeof d.name==='string'&&/^[A-Za-z0-9 ._-]{1,24}$/.test(d.name));need(!rooms.has(d.id),409,'Room identifier already used');need(rooms.size<maxRooms,503,'Lobby directory full');
     const r={...d,name:d.name.trim()||'PLAYER LOBBY',playing:false,created:clock(),peers:new Map(),used:new Set([0])};rooms.set(r.id,r);return reply(admit(r,0,'host'),201);
    }
    const m=url.pathname.match(/^\/api\/v1\/rooms\/([0-9a-f]{32})(?:\/(join))?$/);need(m,404,'Unknown operation');const r=rooms.get(m[1]);need(r,404,'Lobby is no longer available');
    if(m[2]==='join'&&req.method==='POST'){
     throttle(req,srv,'join',120);const d=await body(req);fields(d,['protocol','game','role']);need(d.protocol===1&&typeof d.game==='string'&&H64.test(d.game)&&['player','spectator'].includes(d.role));need(d.game===r.game,409,'Game version or build does not match');need(r.peers.get(0)?.ws?.readyState===1,404,'Host is not connected');need(d.role!=='player'||!r.playing,409,'Match already started');
     const occupied=new Set([...r.peers.values()].map(p=>p.slot));let slot=d.role==='player'?1:2;while(slot>=2&&occupied.has(slot))++slot;need(slot<=9&&!occupied.has(slot),409,d.role==='player'?'Player seat occupied':'Spectator seats full');need(r.used.size<32768,503,'Please recreate this lobby');let id;do{id=randomBytes(2).readUInt16LE();}while(r.used.has(id));r.used.add(id);return reply(admit(r,slot,d.role,id),201);
    }
    const p=authorize(req,r);if(req.method==='DELETE'&&!m[2]){remove(r,p);return reply({ok:true});}throw new Failure(405,'Unsupported operation');
   }catch(e){return reply({error:e instanceof Failure?e.message:'Service temporarily unavailable'},e instanceof Failure?e.status:503);}finally{if(counted)--pending;}
  },
  websocket:{maxPayloadLength:514,backpressureLimit:262144,closeOnBackpressureLimit:true,perMessageDeflate:false,idleTimeout:30,sendPings:true,
   open(ws){const {r,p}=ws.data;if(rooms.get(r.id)!==r||r.peers.get(p.id)!==p||p.ws){ws.close(1008,'Admission expired');return;}p.ws=ws;members(r);},
   close(ws){const {r,p}=ws.data;remove(r,p);},
   message(ws,data){const {r,p}=ws.data;try{
    const binary=typeof data!=='string';const length=binary?data.byteLength:Buffer.byteLength(data);need(take(traffic)&&take(bandwidth,length)&&take(p.packets)&&take(p.bytes,length),429);need(rooms.get(r.id)===r&&r.peers.get(p.id)===p,410);
    if(!binary){need(p.slot===0&&length<=128&&take(p.controls),403);const d=json(data);fields(d,['playing']);need(typeof d.playing==='boolean');r.playing=d.playing;return;}
    need(length>=34&&length<=514);const wire=Buffer.from(data),to=wire.readUInt16LE(0),packet=wire.subarray(2);need(p.slot===0?to!==0:to===0,403);need(packet.subarray(0,4).toString('ascii')==='RHK1'&&packet[4]===1&&packet[5]>=1&&packet[5]<=3&&!packet[6]&&!packet[7]);if(packet[5]!==3)need(packet.subarray(8,24).toString('hex')===r.id);
    // Service identity is fixed by the upgrade admission, never packet claims.
    if(packet[5]!==3)need(packet.length===192);else need(packet.length>=48);if(p.slot!==0&&packet[5]===1)need(packet[32]===(p.role==='player'?1:2),403);
    need(p.slot===0?[2,3].includes(packet[5]):[1,3].includes(packet[5]),403);const dest=r.peers.get(to);if(!dest?.ws)return;wire.writeUInt16LE(p.id,0);push(dest,wire);
   }catch{ws.close(1008,'Invalid game packet');}},
  },
 });
 return {server,rooms,async close(){stopping=true;for(const r of [...rooms.values()])remove(r,r.peers.get(0));await server.stop(true);}};
}
if(import.meta.main){const service=createRelay();console.log('Recomp HostKit directory/relay ready');for(const signal of ['SIGTERM','SIGINT'])process.once(signal,()=>{service.close().then(()=>process.exit(0));});}
