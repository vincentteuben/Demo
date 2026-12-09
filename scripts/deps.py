Import("env")
from pathlib import Path
import runpy
import subprocess
root = Path(env.subst("$PROJECT_DIR")) / ".pio" / "demo-deps"
root.mkdir(parents=True, exist_ok=True)
deps = [
    ("raith", "vincentteuben/raith", "b0142449581e58d57a383e686acaf03a877ba2ef"),
    ("contracts", "vincentteuben/PocketOS-Contracts", "b84042492a00d497d0939b10d534b3abf23e6bcb"),
    ("rasta", "vincentteuben/rasta", "c614e76c3ce530ec45152298b553bc685d46770a"),
    ("kehmra", "vincentteuben/kehmra", "d07d822e785edba4ca03d63be201cbe07eafd5ce"),
    ("tinyxml2", "leethomason/tinyxml2", "10.0.0"),
]
for name, repo, revision in deps:
    path = root / name
    print("Dependency:", name, flush=True)
    if not (path / ".git").is_dir():
        subprocess.check_call(["git", "clone", "--no-checkout", "https://github.com/" + repo + ".git", str(path)])
    if subprocess.call(["git", "-C", str(path), "checkout", "--detach", revision]):
        subprocess.check_call(["git", "-C", str(path), "fetch", "origin", revision])
        subprocess.check_call(["git", "-C", str(path), "checkout", "--detach", revision])
patched = root.with_name("demo-patched")
prepare = runpy.run_path(str(Path(env.subst("$PROJECT_DIR")) / "scripts/patched_deps.py"))["prepare"]
prepare(root, patched)
env.Append(CPPPATH=[str(patched / "raith/include"), str(patched), str(root / "raith/include"), str(root / "contracts"), str(root / "rasta/include"), str(root / "kehmra/include"), str(root / "tinyxml2"), str(root)])
