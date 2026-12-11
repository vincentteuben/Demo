import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
import {createHash} from "node:crypto";
import vm from "node:vm";
const runtime=await readFile(new URL("runtime.js",import.meta.url),"utf8");
const boot=vm.runInThisContext(runtime+"\nbootSpectacle");
const bytes=await readFile(process.argv[2]);
const e=await boot(bytes);
const getFrame=()=>Buffer.from(new Uint8Array(e.memory.buffer,e.demo_pixels(),1280*720*2));
const sha=b=>createHash("sha256").update(b).digest("hex");
// Exact hashes from successful, iPad-accepted c7ccf1f, same pinned dependencies.
const originalHashes=[
"0a4d08cdf35d7e9c7c742fde25b12e0527fd4e09be938b66d6e76a81d8503baa",
"9edd728e8e7c7219125af0dd5496468baaf3cacf1d02fecce535a59d05f03c1c",
"b975242fb0debca5d0a13b0d544d7a0f6aae9cfbaf89d7dc6d7f01d57a0b4ca1"];
for(const [i,t] of [0,2,5].entries()){
 assert.equal(e.demo_original_frame(t),0);
 assert.equal(sha(getFrame()),originalHashes[i],"Original frame changed at "+t);
}
assert.equal(e.demo_duration(),120);
const hashes=new Set;
const before=e.memory.buffer.byteLength;
for(let ch=0;ch<10;ch++){
 const t=ch*12+4;
 assert.equal(e.demo_chapter(t),ch);
 assert.equal(e.demo_frame(t),0);
 const b=getFrame(),h=sha(b),colors=new Set;
 for(let i=0;i<b.length;i+=16)colors.add(b.readUInt16BE(i));
 assert.ok(colors.size>([1,2,4,6].includes(ch)?12:400),"Chapter lacks color diversity: "+ch+" "+colors.size);
 hashes.add(h);
 assert.equal(e.demo_frame(t+.25),0);
 assert.notEqual(sha(getFrame()),h,"Chapter must animate");
 assert.equal(e.demo_frame(t),0);
 assert.equal(sha(getFrame()),h,"Chapter must be deterministic");
 console.log("Chapter",ch+1,"PASS",colors.size,"sampled colors",h);
}
assert.equal(hashes.size,10);
assert.equal(e.demo_frame(4),0);const loop=sha(getFrame());
assert.equal(e.demo_frame(124),0);assert.equal(sha(getFrame()),loop);
for(const t of [0,.3,.62,11.99,12,12.3,24,24.3,48.3,119.99,120])assert.equal(e.demo_frame(t),0);
assert.notEqual(e.demo_frame(-1),0);
assert.notEqual(e.demo_frame(NaN),0);
assert.equal(e.memory.buffer.byteLength,before);
console.log("Original pixel regression and ten-chapter RAITH show PASS;",bytes.length,"WASM bytes");
