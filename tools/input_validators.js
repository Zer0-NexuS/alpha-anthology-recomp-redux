// Anthology input validators. Run-time-independent analysis utilities.
// MWo3 decoding follows the documented word-stream format in HSFA
// tools/ps2-patchs/unlock_patcher.py at commit
// 8b750ce3a67783595a70cd1297018dd17688f728.
// Synthetic tests only; supplied disc bytes have not been tested.
function afsTable(table, containerSize, maxEntries = 4096) {
  if (!(table instanceof Uint8Array) || table.length < 8)
    throw new Error("Truncated AFS header");
  if (!Number.isSafeInteger(containerSize) || containerSize < table.length)
    throw new Error("Invalid AFS container size");
  if (table[0] !== 65 || table[1] !== 70 || table[2] !== 83 || table[3] !== 0)
    throw new Error("AFS magic mismatch");
  const view = new DataView(table.buffer, table.byteOffset, table.byteLength);
  const count = view.getUint32(4, true);
  if (!count || count > maxEntries) throw new Error("AFS entry count out of bounds");
  const end = 8 + count * 8;
  if (end > table.length) throw new Error("Truncated AFS table");
  const entries = [];
  for (let index = 0; index < count; ++index) {
    const offset = view.getUint32(8 + index * 8, true);
    const size = view.getUint32(12 + index * 8, true);
    if (offset > containerSize || size > containerSize - offset)
      throw new Error("AFS payload outside container: " + index);
    if (size && offset < end) throw new Error("AFS payload overlaps table: " + index);
    entries.push({index, offset, size});
  }
  return entries;
}

function mwo3Decode(input, maxBytes, expectedBytes = undefined) {
  if (!(input instanceof Uint8Array)) throw new Error("Expected byte input");
  if (!Number.isSafeInteger(maxBytes) || maxBytes < 0 || maxBytes > 0x2000000)
    throw new Error("Invalid MWo3 output limit");
  if (expectedBytes !== undefined &&
      (!Number.isSafeInteger(expectedBytes) || expectedBytes < 0 || expectedBytes > maxBytes))
    throw new Error("Invalid MWo3 expected size");
  const out = new Uint8Array(maxBytes);
  let at = 0, used = 0, control = 0, mask = 0;
  function word() {
    if (at + 2 > input.length) throw new Error("Truncated MWo3 word");
    const n = input[at] | (input[at + 1] << 8); at += 2; return n;
  }
  function room(bytes) {
    if (bytes > maxBytes - used) throw new Error("MWo3 output exceeds limit");
  }
  for (;;) {
    if (mask === 0) { control = word(); mask = 0x8000; }
    const copy = (control & mask) !== 0; mask >>>= 1;
    if (!copy) {
      const value = word(); room(2);
      out[used++] = value & 255; out[used++] = value >>> 8;
      continue;
    }
    const token = word();
    let length = token >>> 11;
    let offset;
    if (length === 0) { offset = token; length = word(); }
    else offset = token & 0x7ff;
    if (offset === 0 && length === 0) break;
    room(length * 2);
    if (offset === 0) {
      out.fill(0, used, used + length * 2); used += length * 2;
    } else {
      let from = used - offset * 2;
      if (from < 0) throw new Error("MWo3 reference precedes output");
      // Incrementing copies preserve overlapping LZ word references.
      for (let n = 0; n < length * 2; ++n) out[used++] = out[from++];
    }
  }
  if (expectedBytes !== undefined && used !== expectedBytes)
    throw new Error("MWo3 output size mismatch");
  return out.slice(0, used);
}

function presentTicks(displayFrames, simulationNumerator = 5963,
                      simulationDenominator = 100, displayHz = 60) {
  if (!Number.isSafeInteger(displayFrames) || displayFrames < 0)
    throw new Error("Invalid presentation count");
  // BigInt avoids drift in the audit; native backend should use bounded integer phase.
  const frames = BigInt(displayFrames);
  return Number(frames * BigInt(simulationNumerator) /
    (BigInt(simulationDenominator) * BigInt(displayHz)));
}

function runAuditTests() {

const byte = a => Uint8Array.from(a);
let passed = 0;
function check(name, action) { action(); passed++; }
function assert(p) { if (!p) throw new Error("Assertion failed"); }
function rejects(action, message) {
  let caught;
  try { action(); } catch (e) { caught = e; }
  assert(caught instanceof Error && caught.message.includes(message));
}
const header = new Uint8Array(24);
header.set([65,70,83,0]);
const v = new DataView(header.buffer);
v.setUint32(4,2,true); v.setUint32(8,32,true); v.setUint32(12,4,true);
v.setUint32(16,40,true); v.setUint32(20,8,true);
check("AFS two spans", () => {
  const e = afsTable(header,64); assert(e.length === 2 && e[1].offset === 40 && e[1].size === 8);
});
check("AFS bad magic", () => {
  const b = header.slice(); b[0] = 0; rejects(() => afsTable(b,64),"magic");
});
check("AFS table truncated", () => rejects(() => afsTable(header.subarray(0,20),64),"Truncated AFS table"));
check("AFS range overflow", () => {
  const b = header.slice(); new DataView(b.buffer).setUint32(16,60,true);
  rejects(() => afsTable(b,64),"outside");
});
check("AFS payload overlaps table", () => {
  const b = header.slice(); new DataView(b.buffer).setUint32(8,16,true);
  rejects(() => afsTable(b,64),"overlaps");
});
check("AFS hostile count", () => {
  const b=header.slice();new DataView(b.buffer).setUint32(4,0xffffffff,true);
  rejects(() => afsTable(b,64),"count");
});
check("MWo3 literal", () => {
  const r=mwo3Decode(byte([0,0x40,65,66,0,0,0,0]),8,2);
  assert(r.length===2 && r[0]===65 && r[1]===66);
});
check("MWo3 overlapping short copy", () => {
  const r=mwo3Decode(byte([0,0x60,65,66,1,0x18,0,0,0,0]),8,8);
  assert(Array.from(r).join(",")==="65,66,65,66,65,66,65,66");
});
check("MWo3 extended copy", () => {
  const r=mwo3Decode(byte([0,0x60,65,66,1,0,40,0,0,0,0,0]),82,82);
  assert(r.every((x,i)=>x===(i%2?66:65)));
});
check("MWo3 zero fill", () => {
  const r=mwo3Decode(byte([0,0xc0,0,0,32,0,0,0,0,0]),64,64);
  assert(r.every(x=>x===0));
});
check("MWo3 new control word", () => {
  const literals=Array.from({length:32},(_,i)=>i);
  const r=mwo3Decode(byte([0,0,...literals,0,0x80,0,0,0,0]),32,32);
  assert(r.every((x,i)=>x===i));
});
check("MWo3 invalid back reference", () =>
  rejects(()=>mwo3Decode(byte([0,0x80,1,8]),8),"precedes"));
check("MWo3 truncated", () =>
  rejects(()=>mwo3Decode(byte([0,0,65]),8),"Truncated"));
check("MWo3 missing terminator", () =>
  rejects(()=>mwo3Decode(byte([0,0,65,66]),8),"Truncated"));
check("MWo3 output budget", () =>
  rejects(()=>mwo3Decode(byte([0,0xc0,0,0,32,0,0,0,0,0]),8),"exceeds"));
check("MWo3 size mismatch", () =>
  rejects(()=>mwo3Decode(byte([0,0x40,65,66,0,0,0,0]),8,4),"mismatch"));
check("Timing 100 seconds", () => assert(presentTicks(6000)===5963));
check("Timing one hour", () => assert(presentTicks(216000)===214668));
check("Timing each display over an hour", () => {
  let previous=0, repeated=0;
  for(let n=1;n<=216000;n++){const current=presentTicks(n);
    assert(current-previous===0 || current-previous===1);
    if(current===previous) repeated++; previous=current;
  }
  assert(repeated===1332);
});
return {passed,failed:0,
  scope:"Synthetic format vectors and exact cadence mathematics; no game bytes, native compilation, or actual renderer tested.",
  cadence_100_seconds:{presentations:6000,simulation_steps:5963,repeated_presentations:37},
  cadence_one_hour:{presentations:216000,simulation_steps:214668,repeated_presentations:1332}};

}

if (typeof require !== 'undefined' && require.main === module) console.log(JSON.stringify(runAuditTests(), null, 2));

