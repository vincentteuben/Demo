Import("env")
from pathlib import Path
import subprocess
root = Path(env.subst("$PROJECT_DIR")) / ".pio" / "demo-deps"
root.mkdir(parents=True, exist_ok=True)
deps = [
    ("raith", "vincentteuben/raith", "ba34a2188941edbbc787f67b5f2eb1c877ac7deb"),
    ("contracts", "vincentteuben/PocketOS-Contracts", "b84042492a00d497d0939b10d534b3abf23e6bcb"),
    ("rasta", "vincentteuben/rasta", "c614e76c3ce530ec45152298b553bc685d46770a"),
    ("kehmra", "vincentteuben/kehmra", "1930c98814d23299bdccf5d8e73a69babee9b294"),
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

# Embed the original crown from the pinned KEHMRA checkout.
crown = (root / "kehmra/design/crown.svg").read_text(encoding="utf-8")
header = 'static const char crown_svg[] = R"CROWN_SVG(' + crown + ')CROWN_SVG";\n'
destination = root / "crown_svg.h"
if not destination.exists() or destination.read_text(encoding="utf-8") != header:
    destination.write_text(header, encoding="utf-8")
