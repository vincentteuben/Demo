import base64, hashlib, json, pathlib, sys
out=pathlib.Path(sys.argv[1])
b=(out/"spectacle.wasm").read_bytes()
runtime=pathlib.Path("web/runtime.js").read_text()
template=pathlib.Path("web/index.html").read_text()
manifest={"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest(),"width":1280,"height":720,"format":"RGB565","show_seconds":120,"chapters":10}
(out/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
(out/"spectacle.html").write_text(template.replace("__RUNTIME__",runtime).replace("__PAYLOAD__",base64.b64encode(b).decode()))
