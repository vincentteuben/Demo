# ATUM original launcher source

Exact HTML from `atum-dist/installed.html`, Git blob `eaf708cc91d59929fa43829f0cda3319a1d455ce`. Extract only the fenced content; preserve all source bytes including the final newline.

````html
<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>SPECTACLE / PocketOS</title>
<style>
#spectacle{background:#10141b;color:#f5f7fa;border-radius:16px;overflow:hidden;font:14px system-ui}
#spectacle button,#spectacle select{font:inherit;background:#253142;color:#fff;border:1px solid #536478;border-radius:8px;padding:10px}
#spectacle button:disabled,#spectacle select:disabled{opacity:.45}
#spectacle a{color:#90e3b2}
#spectacle .bar{padding:12px 16px;display:flex;align-items:center;gap:8px;flex-wrap:wrap}
#spectacle .muted{color:#b4c0ce}
#spectacle label{cursor:pointer}
#spectacle [hidden]{display:none!important}
</style>
<div id="spectacle">
<div class="bar" style="border-bottom:1px solid #314052"><strong style="letter-spacing:2px">SPECTACLE</strong><span class="muted">/ PocketOS</span><span id="mode" style="margin-left:auto;color:#90e3b2">BOOT</span></div>
<canvas id="screen" width="1280" height="720" style="display:none;width:100%;height:auto;background:black"></canvas>
<section id="setup" style="padding:24px 16px">
<h2 style="margin:0 0 8px">Ready for first light.</h2>
<p class="muted">ATUM loads RAITH. RAITH presents the original C++ Spectacle. IRIE supplies the soundtrack.</p>
<button id="boot">Boot stored</button>
<div id="repair" hidden>
<p>First time? <a href="https://raw.githubusercontent.com/vincentteuben/Demo/atum-dist/spectacle.atum" target="_blank" rel="noopener">Download spectacle.atum</a> and select it below.</p>
<label><input id="persist" type="checkbox" checked> Remember on this host (IndexedDB)</label>
<p><label>Choose package <input type="file" id="file" accept=".atum,application/octet-stream"></label></p>
<p class="muted">Uncheck Remember to play the verified file for this session only. No storage is promised between chats.</p>
</div></section>
<div class="bar" id="controls" hidden>
<button id="pause">Pause</button><button id="reset">Reset</button><button id="sound">Sound on</button>
<select id="chapter"><option value="0">01 Genesis</option><option value="1">02 RASTA Rampage</option><option value="2">03 Type Gallery</option><option value="3">04 Prism</option><option value="4">05 Pocket GUI</option><option value="5">06 Hyperspace</option><option value="6">07 Neon Circuit</option><option value="7">08 Impossible Cube</option><option value="8">09 Kaleidoscope</option><option value="9">10 Apotheosis</option><option value="original">Original</option></select>
<label>Speed <input id="speed" type="range" min=".2" max="3" step=".1" value="1"></label>
</div>
<div class="bar" style="border-top:1px solid #314052"><span id="status" role="status" aria-live="polite">Checking host…</span><span class="muted" id="metrics" style="margin-left:auto"></span></div>
<div class="bar muted" id="audioStatus">IRIE · sound requires a tap</div>
</div>
<script>
function atumBootloader(wasm, store, invoke) {
    let e, loaded=null;
    const run=invoke||function(bytes) {
        const module=new WebAssembly.Module(bytes);
        if(WebAssembly.Module.imports(module).length)throw Error("Kernel imports require an explicit host adapter");
        const instance=new WebAssembly.Instance(module,{});
        if(typeof instance.exports.kernel!=="function")throw Error("Missing kernel entry");
        return {result:instance.exports.kernel(),instance};
    };
    const imports={atum:{
        capacity:store.capacity,
        read:store.read,
        write:store.write,
        execute(ptr,size,resultPtr) {
            try {
                const bytes=new Uint8Array(e.memory.buffer,ptr,size).slice();
                const outcome=run(bytes);
                if(!Number.isInteger(outcome.result)||outcome.result<-2147483648||outcome.result>2147483647)return 0;
                new DataView(e.memory.buffer).setInt32(resultPtr,outcome.result,true);
                loaded=outcome.instance;return 1;
            }catch(_){return 0}
        }
    }};
    e=new WebAssembly.Instance(new WebAssembly.Module(wasm),imports).exports;
    return {
        tx:e.burner_tx, rx:e.burner_rx, capacity:e.burner_capacity,
        write:e.burner_write, read:e.burner_read,
        boot(address) {loaded=null;if(!e.burner_boot(address))return null;return {result:e.burner_result(),instance:loaded}}
    };
}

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

// Explicit binary installation, same-origin IndexedDB, read-only normal boot.
const PACKAGE_MAGIC="ATUMPKG1", DB="ATUM_SPECTACLE", STORE="images";
function packageKey(m){return [m.burner_sha256,m.raith_sha256,m.app_sha256].join(":")}
async function unpackPackage(bytes,m){
    const b=new Uint8Array(bytes);
    if(b.length!==8+m.burner_bytes+m.raith_bytes+m.app_bytes||
       String.fromCharCode(...b.subarray(0,8))!==PACKAGE_MAGIC)
        throw Error("Wrong spectacle.atum package or size");
    const a=8+m.burner_bytes,r=a+m.raith_bytes;
    const burner=b.slice(8,a),raith=b.slice(a,r),app=b.slice(r);
    await verify(burner,m.burner_bytes,m.burner_sha256,"ATUM");
    await verify(raith,m.raith_bytes,m.raith_sha256,"RAITH");
    await verify(app,m.app_bytes,m.app_sha256,"Spectacle");
    return {burner,raith,app};
}
async function openPackageDB(idb,write=false){
    // Avoid even a provisional database creation on normal cold startup.
    // Older hosts without databases() retain the aborted-upgrade guard.
    if(!write&&typeof idb.databases==="function"){
        const databases=await idb.databases();
        if(!databases.some(d=>d.name===DB&&d.version>=1))
            throw Error("Package not installed");
    }
    return new Promise((resolve,reject)=>{
        const req=idb.open(DB,1);let absent=false,blocked=false;
        req.onupgradeneeded=()=>{
            if(!write){absent=true;req.transaction.abort();return}
            if(!req.result.objectStoreNames.contains(STORE))req.result.createObjectStore(STORE);
        };
        req.onblocked=()=>{blocked=true;reject(Error("IndexedDB blocked"))};
        req.onerror=()=>reject(absent?Error("Package not installed"):req.error||Error("IndexedDB unavailable"));
        req.onsuccess=()=>{if(blocked)req.result.close();else resolve(req.result)};
    });
}
async function packageTransaction(idb,m,bytes){
    const write=bytes!==undefined,db=await openPackageDB(idb,write);
    try{
        return await new Promise((resolve,reject)=>{
            const tx=db.transaction(STORE,write?"readwrite":"readonly");
            let result;
            tx.oncomplete=()=>resolve(result);
            tx.onerror=tx.onabort=()=>reject(tx.error||Error("IndexedDB transaction failed"));
            const s=tx.objectStore(STORE);
            const req=write?s.put(new Uint8Array(bytes),packageKey(m)):s.get(packageKey(m));
            req.onsuccess=()=>{result=req.result};
        });
    }finally{db.close()}
}
async function installPackage(idb,m,bytes){
    const snapshot=new Uint8Array(bytes).slice();
    await unpackPackage(snapshot,m);
    await packageTransaction(idb,m,snapshot);
}
async function readPackage(idb,m){
    const data=await packageTransaction(idb,m);
    if(data===undefined)throw Error("Package not installed");
    if(!(data instanceof Uint8Array)&&!(data instanceof ArrayBuffer))throw Error("Invalid stored package");
    return unpackPackage(data,m);
}
async function bootInstalled(idb,m){
    return bootPackageSnapshot(await readPackage(idb,m),m);
}
// Explicit session-only boot uses the same verified modules, not persistent storage.
async function bootSession(bytes,m){return bootPackageSnapshot(await unpackPackage(bytes,m),m)}
async function bootPackageSnapshot({burner,raith,app},m){
    // Verified snapshot of committed persistent storage or explicit session file. The boot path
    // is deliberately read-only; it does not claim synchronous durable writes.
    const cap=1024*1024;
    if(RAITH_ADDRESS+raith.length>APP_ADDRESS||APP_ADDRESS+app.length>cap)throw Error("Image exceeds storage");
    const image=new Uint8Array(cap);
    image.set(raith,RAITH_ADDRESS);image.set(app,APP_ADDRESS);
    const store={capacity:()=>cap,read:a=>Number.isInteger(a)&&a>=0&&a<cap?image[a]:-1,write:()=>0};
    return bootStoredSpectacle(store,burner,m);
}

const manifest={"burner_bytes":1154,"burner_sha256":"782bb01015814cb470a409f2ce4d219d0db32987cb3bac48bc7b742b80d87611","raith_bytes":532,"raith_sha256":"2b3ca415471341346b5c8c91f571df9b4951676926813e73295c89a80b7a6d58","app_bytes":282560,"app_sha256":"a231f05b93e99255d165c75d36d36749f79a9eb9d344c1b498748440c36ad426","package_bytes":284254,"package_sha256":"9c7ef03bd06d61da62ee3fd25945efcad376e7ca03a6eb49bb6e982df1f31759"};
const $=id=>document.getElementById(id);
let generation=0,busy=false,selected=null;
function report(s){$("status").textContent=s}
async function start(runtime,mode){
    const cv=$("screen"),ctx=cv.getContext("2d",{alpha:false});
    if(!ctx)throw Error("Canvas unavailable");
    const img=ctx.createImageData(W,H);
    let t=0,last=performance.now(),stamp=last,count=0,playing=true,speed=1,original=false;
    const id=++generation;
    let audio=null,gain=null,enabled=false,sources=[],nextBeat=0,nextWhen=0;
    function stopAudio(){for(const s of sources){try{s.stop()}catch(_){}}sources=[];nextWhen=0}
    function schedule(){
        if(!enabled||!playing||audio.state!=="running")return;
        const now=audio.currentTime;
        if(!nextWhen||nextWhen<now-.03){stopAudio();nextBeat=Math.floor(t/.4);nextWhen=now+.04}
        while(nextWhen<now+.16&&sources.length<8){
            const pcm=runtime.audioBeat(nextBeat%300),b=audio.createBuffer(1,pcm.length,48000);
            const o=b.getChannelData(0);for(let i=0;i<pcm.length;i++)o[i]=pcm[i]/32768;
            const s=audio.createBufferSource();s.buffer=b;s.playbackRate.value=speed;s.connect(gain);
            const offset=Math.max(0,Math.min(.399,t-nextBeat*.4));
            const when=Math.max(now+.005,nextWhen);
            sources.push(s);s.onended=()=>{sources=sources.filter(x=>x!==s);s.disconnect()};
            s.start(when,offset);nextWhen=when+(.4-offset)/speed;nextBeat++;
        }
    }
    function audioError(e){enabled=false;stopAudio();$("sound").textContent="Sound on";$("audioStatus").textContent="IRIE · "+e.message}
    function render(){
        runtime.frame(t,original);
        const p=runtime.pixels(),o=img.data;
        for(let i=0;i<N;i++){const v=p[i*2]*256+p[i*2+1];o[i*4]=(v>>11)*255/31;o[i*4+1]=((v>>5)&63)*255/63;o[i*4+2]=(v&31)*255/31;o[i*4+3]=255}
        ctx.putImageData(img,0,0);cv.style.display="block";count++;
    }
    $("chapter").value="0";$("pause").textContent="Pause";$("speed").value="1";
    $("chapter").onchange=()=>{original=$("chapter").value==="original";t=original?0:12*Number($("chapter").value);stopAudio();render()};
    $("pause").onclick=()=>{playing=!playing;stopAudio();$("pause").textContent=playing?"Pause":"Play"};
    $("reset").onclick=()=>{t=0;stopAudio();render()};
    $("speed").oninput=ev=>{speed=Number(ev.target.value);stopAudio()};
    $("sound").onclick=async()=>{
        if(id!==generation)return;
        if(enabled){enabled=false;stopAudio();$("sound").textContent="Sound on";$("audioStatus").textContent="IRIE · muted";return}
        try{
            const Audio=globalThis.AudioContext||globalThis.webkitAudioContext;
            if(!Audio)throw Error("audio unsupported by host");
            if(!audio){audio=new Audio();gain=audio.createGain();gain.gain.value=.45;gain.connect(audio.destination)}
            await audio.resume();if(audio.state!=="running")throw Error("audio blocked by host");
            enabled=true;stopAudio();schedule();$("sound").textContent="Mute";$("audioStatus").textContent="IRIE · PCM scheduled";
        }catch(e){audioError(e)}
    };
    function tick(now){
        if(id!==generation){stopAudio();if(audio)audio.close().catch(()=>{});return}
        try{
            const dt=Math.max(0,(now-last)/1000);last=now;
            if(playing){const old=t;t=(t+dt*speed)%(original?86400:runtime.duration());if(t<old||dt>.5)stopAudio();render();if(!original)$("chapter").value=String(runtime.chapter(t))}
            try{schedule()}catch(e){audioError(e)}
            if(now-stamp>=1000){$("metrics").textContent=(playing?Math.round(count*1000/(now-stamp))+" FPS":"Paused")+" · "+runtime.frameCount()+" frames";stamp=now;count=0}
            requestAnimationFrame(tick);
        }catch(e){stopAudio();report("Render failed · "+e.message);$("mode").textContent="ERROR"}
    }
    render();$("setup").hidden=true;$("controls").hidden=false;$("mode").textContent=mode;
    report("ATUM CRC ✓ · RAITH first frame ✓ · 1280×720 RGB565");requestAnimationFrame(tick);
}
async function action(install){
    if(busy)return;busy=true;$("boot").disabled=true;$("file").disabled=true;
    try{
        let runtime,mode="STORED";
        if(install){
            const file=$("file").files[0];
            if(file)selected=new Uint8Array(await file.arrayBuffer());
            if(!selected)throw Error("Choose spectacle.atum");
            report("Checking package hashes…");
            await unpackPackage(selected,manifest);
            if($("persist").checked){
                report("Installing verified package…");await installPackage(indexedDB,manifest,selected);
                report("ATUM · booting RAITH from IndexedDB…");runtime=await bootInstalled(indexedDB,manifest);
            }else{
                mode="SESSION";report("ATUM · booting verified session image…");runtime=await bootSession(selected,manifest);
            }
        }else{report("Checking IndexedDB…");runtime=await bootInstalled(indexedDB,manifest)}
        await start(runtime,mode);selected=null;
    }catch(e){
        $("repair").hidden=false;
        report(e.message==="Package not installed"?"First boot · install package":"Boot unavailable · "+e.message);
        if(install&&selected){$("retry").hidden=false}
    }finally{busy=false;$("boot").disabled=false;$("file").disabled=false}
}
const retry=document.createElement("button");retry.id="retry";retry.hidden=true;retry.textContent="Retry selected package";$("repair").appendChild(retry);
$("boot").onclick=()=>action(false);
$("file").onchange=()=>action(true);
retry.onclick=()=>action(true);
action(false);
</script>
````
