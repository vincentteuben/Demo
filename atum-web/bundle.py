import base64,gzip,hashlib,json,pathlib,shutil,subprocess,sys
out=pathlib.Path(sys.argv[1])
dist=out/'dist'
dist.mkdir(exist_ok=True)
sha=lambda b:hashlib.sha256(b).hexdigest()
enc=lambda b:base64.b64encode(b).decode('ascii')
app=(out/'application.wasm').read_bytes()
burner=(out/'atum/burner.wasm').read_bytes()
raith=(out/'raith/raith.img').read_bytes()
zipped=gzip.compress(app,compresslevel=9,mtime=0)
assert len(app)<1024*1024-65536 and len(raith)<65536-256
manifest={
    'source':subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),
    'atum':'d2ada88328e58b2dc6575d9a066e4eb950cc0cc9',
    'raith':'9897424ded107034befc08753e9419e2845d12ac',
    'irie':'f8cd1f5c893c33da6633ca8cea05a0be22335944',
    'app_bytes':len(app),'app_sha256':sha(app),
    'burner_bytes':len(burner),'burner_sha256':sha(burner),
    'raith_bytes':len(raith),'raith_sha256':sha(raith),
    'gzip_bytes':len(zipped),'gzip_sha256':sha(zipped),
    'app_url':'https://raw.githubusercontent.com/vincentteuben/Demo/atum-dist/application.wasm',
    'packets':[]}
packets=dist/'packets';packets.mkdir(exist_ok=True)
batch=dist/'batches';batch.mkdir(exist_ok=True)
items=[]
for i,off in enumerate(range(0,len(zipped),4096)):
    b=zipped[off:off+4096]
    manifest['packets'].append({'bytes':len(b),'sha256':sha(b)})
    item={'index':i,'data':enc(b)}
    items.append(item)
    (packets/f'{i:03}.json').write_text(json.dumps(item,separators=(',',':')))
for i in range(0,len(items),4):
    (batch/f'{i:03}-{min(i+3,len(items)-1):03}.json').write_text(json.dumps(items[i:i+4],separators=(',',':')))
(dist/'manifest.json').write_text(json.dumps(manifest,indent=2))
template=pathlib.Path('atum-web/index.html').read_text()
runtime=pathlib.Path('atum-web/runtime.js').read_text()
atum=(out/'deps/atum/web/burner.js').read_text()
page=template.replace('__ATUM__',atum).replace('__RUNTIME__',runtime).replace('__MANIFEST__',json.dumps(manifest,separators=(',',':'))).replace('__BURNER__',enc(burner)).replace('__RAITH__',enc(raith))
for name,payload in [('launcher.html',''),('inline.html',enc(zipped))]:
    (dist/name).write_text(page.replace('__INLINE__',payload),encoding='utf-8')
(dist/'delivery.json').write_text(json.dumps({'inline_sha256':sha((dist/'inline.html').read_bytes()),'source':manifest['source']},indent=2))
for name,data in [('application.wasm',app),('burner.wasm',burner),('raith.img',raith),('application.gz',zipped)]:
    (dist/name).write_bytes(data)
(dist/'README.md').write_text('# ATUM / RAITH / SPECTACLE distribution\n\nGenerated after the independent-kernel and all-ten-chapter pixel tests pass. Use launcher.html for explicit install or packet transport; inline.html contains the complete compressed application. No network request or install on normal read-only boot. See manifest.json.\n')
print('App',len(app),'bytes; gzip',len(zipped),'bytes;',len(items),'packets')

# The installed launcher contains code and small integrity pins only.
# No binary literals, network requests or automatic writes.
package=b'ATUMPKG1'+burner+raith+app
(dist/'spectacle.atum').write_bytes(package)
pin={k:manifest[k] for k in ('burner_bytes','burner_sha256','raith_bytes','raith_sha256','app_bytes','app_sha256')}
pin['package_bytes']=len(package)
pin['package_sha256']=sha(package)
(dist/'installed-manifest.json').write_text(json.dumps(pin,indent=2)+'\n')
installed=pathlib.Path('atum-web/installed.html').read_text()
# Reuse the exact ATUM execution bridge and common Spectacle boot code.
bridge=atum[atum.index('function atumBootloader('):]
core=runtime[:runtime.index('async function atumSpectacle(')]+runtime[runtime.index('async function bootStoredSpectacle('):runtime.index('async function ungzip(')]
installed=installed.replace('__ATUM_BOOT__',bridge).replace('__CORE__',core).replace('__STORAGE__',pathlib.Path('atum-web/installed.js').read_text()).replace('__PIN__',json.dumps(pin,separators=(',',':')))
assert '__ATUM_BOOT__' not in installed and '__PIN__' not in installed
(dist/'installed.html').write_text(installed,encoding='utf-8')
with (dist/'README.md').open('a') as readme:
    readme.write('\nChat target: installed.html automatically checks IndexedDB and boots the exact package. On failure select spectacle.atum explicitly. No embedded binary or network dependency.\n')
print('Installed launcher',len(installed.encode('utf-8')),'bytes; package',len(package),'bytes')
