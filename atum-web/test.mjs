import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {createHash} from "node:crypto";
import {join} from "node:path";
import vm from "node:vm";
const out=process.argv[2],dist=join(out,"dist");
const runtime=vm.runInThisContext(readFileSync(join(out,"deps/atum/web/burner.js"),"utf8")+"\n"+readFileSync("atum-web/runtime.js","utf8")+"\n({atumSpectacle,sha256,ungzip})");
const manifest=JSON.parse(readFileSync(join(dist,"manifest.json")));
const app=readFileSync(join(dist,"application.wasm")),burner=readFileSync(join(dist,"burner.wasm")),raith=readFileSync(join(dist,"raith.img"));
const zipped=readFileSync(join(dist,"application.gz"));
assert.deepEqual(Buffer.from(await runtime.ungzip(zipped)),app);
const map=new Map(),storage=()=>({getItem:k=>map.get(k)??null,setItem:(k,v)=>map.set(k,v),removeItem:k=>map.delete(k)});
await assert.rejects(runtime.atumSpectacle(storage(),burner,raith,manifest));
const first=await runtime.atumSpectacle(storage(),burner,raith,manifest,app);
first.frame(0,true);
assert.equal(first.frameCount(),1);
const e=await runtime.atumSpectacle(storage(),burner,raith,manifest);
const sha=b=>createHash("sha256").update(b).digest("hex");
const originalHashes=[
"0a4d08cdf35d7e9c7c742fde25b12e0527fd4e09be938b66d6e76a81d8503baa",
"9edd728e8e7c7219125af0dd5496468baaf3cacf1d02fecce535a59d05f03c1c",
"b975242fb0debca5d0a13b0d544d7a0f6aae9cfbaf89d7dc6d7f01d57a0b4ca1"];
for(const [i,t] of [0,2,5].entries()){
    e.frame(t,true);assert.equal(sha(e.pixels()),originalHashes[i],"Original frame changed at "+t);
}
const hashes=new Set;
for(let ch=0;ch<10;ch++){
    const t=ch*12+4;
    e.frame(t);assert.equal(e.chapter(t),ch);
    const b=Buffer.from(e.pixels()),h=sha(b),colors=new Set;
    for(let i=0;i<b.length;i+=16)colors.add(b.readUInt16BE(i));
    assert.ok(colors.size>([1,2,4,6].includes(ch)?12:400));
    hashes.add(h);
    e.frame(t+.25);assert.notEqual(sha(e.pixels()),h);
    e.frame(t);assert.equal(sha(e.pixels()),h);
    console.log("ATUM -> RAITH -> Spectacle chapter",ch+1,"PASS",h);
}
assert.equal(hashes.size,10);assert.equal(e.duration(),120);
e.frame(4);const loop=sha(e.pixels());e.frame(124);assert.equal(sha(e.pixels()),loop);
const bad=Uint8Array.from(app);bad[20]^=255;
await assert.rejects(runtime.atumSpectacle(storage(),burner,raith,manifest,bad));
console.log("PASS | independent bootloader, kernel and application; original frame hashes; all ten chapters; storage reload; corrupt image rejected");
