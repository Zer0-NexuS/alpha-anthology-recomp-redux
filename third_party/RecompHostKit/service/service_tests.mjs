import assert from 'node:assert/strict';
import {createRelay} from './relay.ts';
let config,clock=1000;
const runtime={serve(c){config=c;return {async stop(){}};}};
const service=createRelay({port:0,hostname:'127.0.0.1',clock:()=>clock,runtime});
const origin='http://localhost';let ip=1;const calls=[];
const server={requestIP(){return {address:`10.0.0.${ip}`};},upgrade(req,{data}){calls.push(data);return true;}};
async function request(path,method='GET',body,headers={}){
 return config.fetch(new Request(origin+path,{method,headers:{...(body===undefined?{}:{'content-type':'application/json'}),...headers},body:body===undefined?undefined:typeof body==='string'?body:JSON.stringify(body)}),server);
}
function ws(admission){const data=calls.shift();assert(data&&data.p.id===admission.peer);const socket={data,readyState:1,sent:[],closed:false,send(d){this.sent.push(d);return typeof d==='string'?d.length:d.byteLength;},close(){if(this.closed)return;this.closed=true;this.readyState=3;config.websocket.close(this);}};config.websocket.open(socket);return socket;}
function frame(peer,kind,role,room){const p=Buffer.alloc(2+(kind===3?48:192));p.writeUInt16LE(peer);p.write('RHK1',2,'ascii');p[6]=1;p[7]=kind;if(room)Buffer.from(room,'hex').copy(p,10);if(kind!==3)p[34]=role;return p;}
const hostBody={protocol:1,id:'11'.repeat(16),game:'22'.repeat(32),name:'HOST TEST',delay:2,prediction:8,player:'33'.repeat(32),spectator:'44'.repeat(32)};
let response=await request('/api/v1/rooms','POST',hostBody);assert.equal(response.status,201);const host=await response.json();assert(!JSON.stringify(host.room).includes(hostBody.player));
await config.fetch(new Request(origin+`/ws/${hostBody.id}/0`,{headers:{authorization:`Bearer ${host.token}`}}),server);const hostSocket=ws(host);
response=await request('/api/v1/rooms');assert.equal((await response.json()).rooms.length,1);
ip=2;response=await request(`/api/v1/rooms/${hostBody.id}/join`,'POST',{protocol:1,game:hostBody.game,role:'player'});assert.equal(response.status,201);const player=await response.json();assert.equal(player.invitation,`RHK:${hostBody.id}:${hostBody.player}`);
await config.fetch(new Request(origin+`/ws/${hostBody.id}/${player.peer}`,{headers:{authorization:`Bearer ${player.token}`}}),server);const playerSocket=ws(player);
ip=3;response=await request(`/api/v1/rooms/${hostBody.id}/join`,'POST',{protocol:1,game:hostBody.game,role:'spectator'});const spectator=await response.json();assert.equal(spectator.invitation,`RHK:${hostBody.id}:${hostBody.spectator}`);assert(!JSON.stringify(spectator).includes(hostBody.player));
await config.fetch(new Request(origin+`/ws/${hostBody.id}/${spectator.peer}`,{headers:{authorization:`Bearer ${spectator.token}`}}),server);const spectatorSocket=ws(spectator);
config.websocket.message(playerSocket,frame(0,1,1,hostBody.id));let forwarded=hostSocket.sent.filter(x=>typeof x!=='string').at(-1);assert.equal(forwarded.readUInt16LE(0),player.peer);
config.websocket.message(hostSocket,frame(player.peer,2,1,hostBody.id));assert.equal(playerSocket.sent.filter(x=>typeof x!=='string').at(-1).readUInt16LE(0),0);
config.websocket.message(spectatorSocket,frame(0,1,1,hostBody.id));assert(spectatorSocket.closed);assert(!hostSocket.closed&&!playerSocket.closed);
console.log('PASS role-specific admissions, private keys excluded from listing, relay source binding and spectator promotion rejected');
response=await request('/api/v1/rooms','GET',undefined,{origin:'https://attacker.invalid'});assert.equal(response.status,403);
ip=4;response=await request('/api/v1/rooms','POST',{...hostBody,id:['55'.repeat(16)]});assert.equal(response.status,400);
response=await request('/api/v1/rooms','POST',' '.repeat(2049));assert.equal(response.status,413);
response=await request(`/api/v1/rooms/${hostBody.id}/join`,'POST',{protocol:1,game:'99'.repeat(32),role:'player'});assert.equal(response.status,409);
response=await request(`/api/v1/rooms/${hostBody.id}/join`,'POST',{protocol:1,game:hostBody.game,role:'player'});assert.equal(response.status,409);
config.websocket.message(playerSocket,Buffer.alloc(515));assert(playerSocket.closed&&!hostSocket.closed);
console.log('PASS browser-origin, body-size, identity-type, mismatched-build, duplicate-player and oversized-packet rejection');
ip=5;const watchers=[];for(let i=0;i<8;++i){response=await request(`/api/v1/rooms/${hostBody.id}/join`,'POST',{protocol:1,game:hostBody.game,role:'spectator'});assert.equal(response.status,201);watchers.push(await response.json());}
response=await request(`/api/v1/rooms/${hostBody.id}/join`,'POST',{protocol:1,game:hostBody.game,role:'spectator'});assert.equal(response.status,409);
clock+=16000;ip=6;response=await request('/api/v1/rooms');assert.equal((await response.json()).rooms[0].spectators,0);
config.websocket.message(hostSocket,JSON.stringify({playing:true}));response=await request(`/api/v1/rooms/${hostBody.id}/join`,'POST',{protocol:1,game:hostBody.game,role:'player'});assert.equal(response.status,409);
await service.close();assert(hostSocket.closed);
console.log('PASS eight-spectator bound, admission expiration, playing-seat lock and host cleanup');
console.log('Service handler tests use injected transport; production Bun socket deployment is a separate smoke check.');
