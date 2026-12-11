import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
import {webcrypto,createHash} from "node:crypto";
import vm from "node:vm";
const root=new URL("../",import.meta.url);
const pin=JSON.parse(await readFile(new URL("boot.json",root),"utf8"));
const html=await readFile(new URL("boot.html",root),"utf8");
const runtime=(await readFile(new URL("web/runtime.js",root),"utf8")).trimEnd();
assert.ok(html.includes("// BEGIN RUNTIME\n"+runtime+"\n// END RUNTIME"));
assert.ok(html.includes("const PIN="+JSON.stringify(pin)+";"));
assert.ok(!/<input[^>]*type="file"[^>]*accept=/i.test(html));
assert.ok(!html.includes("fetch("));
const binary=await readFile(process.argv[2]);
assert.equal(binary.length,pin.bytes);
assert.equal(createHash("sha256").update(binary).digest("hex"),pin.sha256);
const bytes=binary.buffer.slice(binary.byteOffset,binary.byteOffset+binary.byteLength);
const source=html.split("<script>")[1].split("</script>")[0];
const elements=()=>Object.fromEntries(["screen","boot","message","install","remember","file","retry","pause","reset","chapter","speed","status","progress"].map(id=>[id,{style:{},hidden:true,disabled:true,value:"0",textContent:"",checked:false,files:[]}]));
// Mock same-origin IndexedDB with an initially absent database; count writes.
let stored,created=false,writes=0,frames=0;
const idb={open(name,version){
 assert.equal(name,"SPECTACLE_DEMO");
 const req={};
 queueMicrotask(()=>{
  let aborted=false;
  req.transaction={abort(){aborted=true}};
  req.result={objectStoreNames:{contains:()=>created},createObjectStore(){created=true},close(){},transaction(store,mode){
   assert.equal(store,"modules");
   const tx={objectStore(){return {
    get(key){assert.equal(key,pin.sha256);const q={};queueMicrotask(()=>{q.result=stored;q.onsuccess?.();tx.oncomplete?.()});return q},
    put(value,key){assert.equal(mode,"readwrite");assert.equal(key,pin.sha256);writes++;stored=value;const q={};queueMicrotask(()=>{q.result=key;q.onsuccess?.();tx.oncomplete?.()});return q}
   }}};
   return tx;
  }};
  if(!created)req.onupgradeneeded?.();
  if(aborted){req.onerror?.();return}
  req.onsuccess?.();
 });
 return req;
}};
async function mount(){
 const el=elements();
 el.screen.getContext=()=>({createImageData:(w,h)=>({data:new Uint8ClampedArray(w*h*4)}),putImageData(img){assert.equal(img.data.length,1280*720*4);frames++}});
 const ctx=vm.createContext({document:{getElementById:id=>el[id]},indexedDB:idb,crypto:webcrypto,WebAssembly,ArrayBuffer,Uint8Array,Uint8ClampedArray,DataView,performance,requestAnimationFrame:()=>1});
 await vm.runInContext(source,ctx);
 return el;
}
const a=await mount();assert.equal(a.status.textContent,"NOT LOADED");assert.equal(writes,0);assert.equal(created,false);
a.file.files=[{name:"wrong.wasm",arrayBuffer:async()=>new ArrayBuffer(7)}];await a.file.onchange();assert.match(a.message.textContent,/Wrong WASM size/);assert.equal(writes,0);
a.file.files=[{name:"spectacle.wasm",arrayBuffer:async()=>bytes}];a.remember.checked=true;await a.file.onchange();
assert.match(a.status.textContent,/RAITH ACTIVE.*SAVED/);assert.equal(writes,1);assert.equal(frames,1);
const b=await mount();assert.match(b.status.textContent,/RAITH ACTIVE/);assert.equal(writes,1);assert.equal(frames,2);
b.chapter.value="3";b.chapter.onchange();assert.equal(frames,3);
console.log("Demo boot PASS: no automatic writes, wrong size rejected, verified file opt-in, fresh context cache hit, native frame and chapter switch");
