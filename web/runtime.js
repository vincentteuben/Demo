async function bootSpectacle(bytes){
 const mod=await WebAssembly.compile(bytes);
 let e;
 const dv=()=>new DataView(e.memory.buffer);
 const wasi={
  proc_exit:code=>{throw Error("WASM exit "+code)},
  fd_write:(fd,iov,n,written)=>{let total=0;const v=dv();for(let i=0;i<n;i++)total+=v.getUint32(iov+i*8+4,true);v.setUint32(written,total,true);return 0},
  fd_close:()=>8,fd_seek:()=>8,fd_read:()=>8,fd_fdstat_get:()=>8,
  environ_sizes_get:(a,b)=>{dv().setUint32(a,0,true);dv().setUint32(b,0,true);return 0},
  environ_get:()=>0,args_sizes_get:(a,b)=>{dv().setUint32(a,0,true);dv().setUint32(b,0,true);return 0},args_get:()=>0,
  clock_time_get:(id,precision,p)=>{dv().setBigUint64(p,BigInt(Math.floor(performance.now()*1e6)),true);return 0}
 };
 const env={emscripten_notify_memory_growth:()=>{},emscripten_resize_heap:()=>0,abort:()=>{throw Error("WASM abort")}};
 const imports={wasi_snapshot_preview1:wasi,env};
 for(const i of WebAssembly.Module.imports(mod)){
  if(i.kind!=="function"||typeof imports[i.module]?.[i.name]!=="function")throw Error("Unsupported WASM import "+i.module+"."+i.name);
 }
 e=(await WebAssembly.instantiate(mod,imports)).exports;
 for(const n of ["demo_width","demo_height","demo_pixels","demo_init","demo_frame","demo_original_frame","demo_duration","demo_chapter"])if(typeof e[n]!=="function")throw Error("Missing export "+n);
 if(!(e.memory instanceof WebAssembly.Memory))throw Error("Missing memory");
 if(typeof e._initialize==="function")e._initialize();else throw Error("Missing reactor initializer");
 if(e.demo_width()!==1280||e.demo_height()!==720||e.demo_init()!==0)throw Error("Spectacle init failed");
 return e;
}
