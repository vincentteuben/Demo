"""Prepare local changes on top of pinned dependency blobs without editing checkouts."""

from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


PATCHES = (
    ("kehmra", "src/kehmra.cpp", "kehmra-coverage.patch"),
    ("raith", "include/tab5_framebuffer.h", "raith-native-rows.patch"),
)


def prepare(checkouts, output):
    patches = Path(__file__).resolve().parents[1] / "patches"
    with TemporaryDirectory(prefix="demo-deps-") as temp:
        scratch = Path(temp)
        for library, relative_path, patch in PATCHES:
            original = subprocess.check_output(
                ["git", "-C", str(checkouts / library), "show", f"HEAD:{relative_path}"]
            )
            source = scratch / relative_path
            source.parent.mkdir(parents=True, exist_ok=True)
            source.write_bytes(original)
            subprocess.check_call(
                ["git", "apply", "--no-index", str(patches / patch)], cwd=scratch
            )
            destination = output / library / relative_path
            destination.parent.mkdir(parents=True, exist_ok=True)
            content = source.read_bytes()
            if not destination.exists() or destination.read_bytes() != content:
                destination.write_bytes(content)


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkouts", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    prepare(args.checkouts, args.output)
