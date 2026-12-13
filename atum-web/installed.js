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
