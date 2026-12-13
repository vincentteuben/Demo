import assert from "node:assert/strict";
import {readFileSync} from "node:fs";
import {createHash} from "node:crypto";
import {join} from "node:path";
import vm from "node:vm";
import {pathToFileURL} from "node:url";
const dist=join(process.argv[2],"dist");
const {IDBFactory}=await import(pathToFileURL(process.argv[3]).href);
const idb=new IDBFactory();
const html=readFileSync(join(dist,"installed.html"),"utf8");
const script=html.match(/<script>([\s\S]*)<\/script>/)[1];
assert.ok(!/\batob\s*\(|\bfetch\s*\(|localStorage|__PIN__/.test(script));
assert.ok(html.length<24000);
const pin=JSON.parse(readFileSync(join(dist,"installed-manifest.json")));
const pack=new Uint8Array(readFileSync(join(dist,"spectacle.atum")));
const hash=b=>createHash("sha256").update(b).digest("hex");
assert.equal(pack.length,pin.package_bytes);assert.equal(hash(pack),pin.package_sha256);
// Independently constructed JS contexts use the exact generated launcher code.
function context(){
    const c=vm.createContext({Uint8Array,Uint16Array,ArrayBuffer,DataView,WebAssembly,crypto,performance,Error,Number,String,Math,Promise});
    const core=script.slice(0,script.indexOf("const manifest="));
    return vm.runInContext(core+"\n({installPackage,readPackage,bootInstalled,bootSession})",c);
}
const installer=context();
await assert.rejects(installer.bootInstalled(idb,pin),/not installed/);
assert.equal((await idb.databases()).length,0,"Cold read must not create DB");
for(const offset of [0,8,8+pin.burner_bytes,8+pin.burner_bytes+pin.raith_bytes]){
    const bad=pack.slice();bad[offset]^=1;
    await assert.rejects(installer.installPackage(idb,pin,bad));
}
assert.equal((await idb.databases()).length,0,"Invalid packages must not write");
const session=await installer.bootSession(pack,pin);
session.frame(0,true);
assert.equal(hash(session.pixels()),"0a4d08cdf35d7e9c7c742fde25b12e0527fd4e09be938b66d6e76a81d8503baa");
const pcm=session.audioBeat(0);assert.equal(pcm.length,19200);assert.ok(pcm.some(v=>v!==0));
assert.deepEqual(pcm,session.audioBeat(0));assert.notDeepEqual(pcm,session.audioBeat(1));
assert.equal((await idb.databases()).length,0,"Session must not create DB");
const corruptSession=pack.slice();corruptSession[8]^=1;
await assert.rejects(installer.bootSession(corruptSession,pin));
await installer.installPackage(idb,pin,pack);
const loaded=context();
const e=await loaded.bootInstalled(idb,pin);
e.frame(0,true);
assert.equal(hash(e.pixels()),"0a4d08cdf35d7e9c7c742fde25b12e0527fd4e09be938b66d6e76a81d8503baa");
for(let ch=0;ch<10;ch++){e.frame(ch*12+4);assert.equal(e.chapter(ch*12+4),ch)}
// Corrupt an already installed copy, then check rejection without repair.
const bad=pack.slice();bad[8]^=1;
await new Promise((resolve,reject)=>{
    const req=idb.open("ATUM_SPECTACLE",1);
    req.onerror=()=>reject(req.error);
    req.onsuccess=()=>{
        const db=req.result,tx=db.transaction("images","readwrite");
        tx.objectStore("images").put(bad,[pin.burner_sha256,pin.raith_sha256,pin.app_sha256].join(":"));
        tx.oncomplete=()=>{db.close();resolve()};tx.onerror=()=>reject(tx.error);
    };
});
await assert.rejects(context().bootInstalled(idb,pin),/ATUM integrity/);
await installer.installPackage(idb,pin,pack);
const repaired=await context().bootInstalled(idb,pin);
repaired.frame(0,true);assert.equal(hash(repaired.pixels()),"0a4d08cdf35d7e9c7c742fde25b12e0527fd4e09be938b66d6e76a81d8503baa");
console.log("INSTALLED PASS | separate JS contexts; IndexedDB transaction model; exact real WASM; ten chapters; fail closed; explicit repair");
