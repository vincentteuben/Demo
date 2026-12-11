"""Fetch the CI-tested self-contained browser bundle and serve on loopback."""
import hashlib,http.server,json,os,pathlib,sys,urllib.request
root=pathlib.Path(__file__).resolve().parents[1]
dist=root/'build-atum-web/dist'
if not (dist/'inline.html').is_file():
    dist.mkdir(parents=True,exist_ok=True)
    base='https://raw.githubusercontent.com/vincentteuben/Demo/atum-dist/'
    def get(name):
        with urllib.request.urlopen(base+name,timeout=60) as response:
            return response.read()
    metadata=json.loads(get('delivery.json'))
    data=get('inline.html')
    if hashlib.sha256(data).hexdigest()!=metadata['inline_sha256']:
        raise RuntimeError('Distribution checksum mismatch')
    (dist/'inline.html').write_bytes(data)
    (dist/'delivery.json').write_text(json.dumps(metadata))
data=(dist/'inline.html').read_bytes()
metadata=json.loads((dist/'delivery.json').read_text())
if hashlib.sha256(data).hexdigest()!=metadata['inline_sha256']:
    raise RuntimeError('Cached distribution checksum mismatch; remove stale build-atum-web/dist and retry')
(dist/'index.html').write_bytes(data)
print('ATUM / RAITH / SPECTACLE: http://localhost:8080',flush=True)
os.chdir(dist)
http.server.ThreadingHTTPServer(('127.0.0.1',8080),http.server.SimpleHTTPRequestHandler).serve_forever()
