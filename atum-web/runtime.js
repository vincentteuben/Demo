// Browser application adapter. ATUM is generic and RAITH is a separate module.
const RAITH_ADDRESS=256, APP_ADDRESS=65536, W=1280,H=720,N=W*H;
async function sha256(bytes){
    if(!globalThis.crypto?.subtle)throw Error("SHA-256 unavailable in this host");
    return Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256",bytes)),x=>x.toString(16).padStart(2,"0")).join("");
}
async function verify(bytes,size,hash,label){
    if(bytes.length!==size||await sha256(bytes)!==hash)throw Error(label+" integrity check failed");
}
function bootApplication(bytes){
    const mod=new WebAssembly.Module(bytes);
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
    for(const i of WebAssembly.Module.imports(mod))
        if(i.kind!=="function"||typeof imports[i.module]?.[i.name]!=="function")
            throw Error("Unsupported application import "+i.module+"."+i.name);
    e=new WebAssembly.Instance(mod,imports).exports;
    for(const n of ["demo_width","demo_height","demo_pixels","demo_init","demo_frame","demo_original_frame","demo_duration","demo_chapter","_initialize"])
        if(typeof e[n]!=="function")throw Error("Missing application export "+n);
    if(!(e.memory instanceof WebAssembly.Memory))throw Error("Missing application memory");
    e._initialize();
    if(e.demo_width()!==W||e.demo_height()!==H||e.demo_init()!==0)throw Error("Spectacle init failed");
    return e;
}
async function atumSpectacle(storage,burner,raithImage,manifest,installApp){
    await verify(burner,manifest.burner_bytes,manifest.burner_sha256,"ATUM");
    await verify(raithImage,manifest.raith_bytes,manifest.raith_sha256,"RAITH");
    const store=atumStore(storage,"ATUM:SPECTACLE:"+manifest.app_sha256.slice(0,16));
    if(!store.capacity())throw Error("Persistent storage unavailable");
    if(RAITH_ADDRESS+raithImage.length>APP_ADDRESS||APP_ADDRESS+manifest.app_bytes>store.capacity())throw Error("Image exceeds storage");
    if(installApp!==undefined){
        await verify(installApp,manifest.app_bytes,manifest.app_sha256,"Application");
        if(!store.install(RAITH_ADDRESS,raithImage)||!store.install(APP_ADDRESS,installApp))throw Error("Installation failed");
    }
    return bootStoredSpectacle(store,burner,manifest);
}
async function bootStoredSpectacle(store,burner,manifest){
    await verify(burner,manifest.burner_bytes,manifest.burner_sha256,"ATUM");
    if(!store.capacity()||RAITH_ADDRESS+manifest.raith_bytes>APP_ADDRESS||APP_ADDRESS+manifest.app_bytes>store.capacity())throw Error("Invalid persistent address space");
    function read(address,size){
        const bytes=new Uint8Array(size);
        for(let i=0;i<size;i++){const value=store.read(address+i);if(value<0)throw Error("Persistent read failed");bytes[i]=value}
        return bytes;
    }
    const savedRaith=read(RAITH_ADDRESS,manifest.raith_bytes),savedApp=read(APP_ADDRESS,manifest.app_bytes);
    await verify(savedRaith,manifest.raith_bytes,manifest.raith_sha256,"Stored RAITH");
    await verify(savedApp,manifest.app_bytes,manifest.app_sha256,"Stored application");
    let instance,app=null,original=false,frames=0;
    const invoke=bytes=>{
        const mod=new WebAssembly.Module(bytes);
        const imports=WebAssembly.Module.imports(mod);
        if(imports.length!==1||imports[0].module!=="raith"||imports[0].name!=="render"||imports[0].kind!=="function")throw Error("Unexpected RAITH imports");
        instance=new WebAssembly.Instance(mod,{raith:{render:(seconds,ptr,count)=>{
            if(count!==N)return 1;
            // Application is initialized only after ATUM has booted RAITH.
            if(!app)app=bootApplication(savedApp);
            if((original?app.demo_original_frame(seconds):app.demo_frame(seconds))!==0)return 1;
            const source=new Uint16Array(app.memory.buffer,app.demo_pixels(),count);
            new Uint16Array(instance.exports.memory.buffer,ptr,count).set(source);
            return 0;
        }}});
        const e=instance.exports;
        for(const n of ["kernel","raith_frame","raith_width","raith_height","raith_pixels"])
            if(typeof e[n]!=="function")throw Error("Missing RAITH export "+n);
        if(e.raith_width()!==W||e.raith_height()!==H)throw Error("RAITH resolution mismatch");
        return {result:e.kernel(),instance};
    };
    const loader=atumBootloader(burner,store,invoke);
    const boot=loader.boot(RAITH_ADDRESS);
    if(!boot||boot.result!==0)throw Error("ATUM CRC / RAITH boot failed");
    const e=boot.instance.exports;
    return {
        frame(t,useOriginal=false){
            original=useOriginal;
            if(e.raith_frame(t)!==0)throw Error("RAITH frame failed");
            ++frames;
        },
        pixels:()=>new Uint8Array(e.memory.buffer,e.raith_pixels(),N*2),
        duration:()=>app?app.demo_duration():120,
        chapter:t=>app?app.demo_chapter(t):0,
        audioBeat(beat){
            if(!app||typeof app.demo_audio_beat!=="function")throw Error("IRIE unavailable");
            const ptr=app.demo_audio_beat(beat);
            if(!ptr||app.demo_audio_rate()!==48000||app.demo_audio_count()!==19200)throw Error("IRIE PCM unavailable");
            return new Int16Array(app.memory.buffer,ptr,19200).slice();
        },
        frameCount:()=>frames
    };
}
async function ungzip(bytes){
    if(typeof DecompressionStream!=="function")throw Error("Gzip unsupported; use the raw application file");
    return new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
}
