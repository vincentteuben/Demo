Import("env")
from pathlib import Path
import subprocess
root = Path(env.subst("$PROJECT_DIR")) / ".pio" / "demo-deps"
root.mkdir(parents=True, exist_ok=True)
deps = [
    ("raith", "vincentteuben/raith", "1e6f72d245b734e22430f918aa4361d01dd89ae3"),
    ("contracts", "vincentteuben/PocketOS-Contracts", "b84042492a00d497d0939b10d534b3abf23e6bcb"),
    ("rasta", "vincentteuben/rasta", "c614e76c3ce530ec45152298b553bc685d46770a"),
    ("kehmra", "vincentteuben/kehmra", "7e12c1f9aaf0df1a28f8ccbe1fa06145ee114e5d"),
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
env.Append(CPPPATH=[str(root / "raith/include"), str(root / "contracts"), str(root / "rasta/include"), str(root / "kehmra/include"), str(root / "tinyxml2"), str(root)])
