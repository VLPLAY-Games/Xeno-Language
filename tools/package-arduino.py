#!/usr/bin/env python3
"""Package tracked Arduino-library files from a Git revision, reproducibly."""
import argparse
from pathlib import Path, PurePosixPath
import re
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parent.parent


def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args])


def package(ref, output):
    # Resolve once so a moving branch cannot mix revisions during packaging.
    revision = git("rev-parse", "--verify", ref + "^{commit}").decode().strip()
    properties = git("show", revision + ":library.properties")
    match = re.search(rb"^version=(\d+\.\d+\.\d+)\s*$", properties, re.MULTILINE)
    if not match:
        raise ValueError("library.properties needs a release version")
    version = match.group(1).decode()
    output = output or ROOT / "build" / ("Xeno-Language-v" + version + ".zip")
    entries = git("ls-tree", "-rz", revision).split(b"\0")
    selected = []
    root_files = {"library.properties", "LICENSE", "NOTICE", "CHANGELOG.md",
                  "README.md", "README.ru.md", "README.ja.md"}
    for entry in entries:
        if not entry:
            continue
        metadata, name = entry.split(b"\t", 1)
        mode, kind, oid = metadata.decode().split()
        path = name.decode()
        parts = PurePosixPath(path).parts
        if parts[0] not in {"src", "examples", "extras", "docs", "data"} and path not in root_files:
            continue
        if mode != "100644" and mode != "100755":
            raise ValueError("Only regular library files are allowed: " + path)
        if ".." in parts or any(part.startswith(".") for part in parts):
            raise ValueError("Unexpected library path: " + path)
        selected.append((path, oid))
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        for path, oid in sorted(selected):
            info = zipfile.ZipInfo("Xeno-Language/" + path, (1980, 1, 1, 0, 0, 0))
            info.external_attr = 0o100644 << 16
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, git("cat-file", "blob", oid))
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None
        names = set(archive.namelist())
        required = {"library.properties", "src/XenoLanguage.h", "src/XenoRepl.h",
                    "LICENSE", "examples/serial_repl/serial_repl.ino",
                    "extras/hardware/memory_baseline/memory_baseline.ino",
                    "extras/hardware/release_smoke/release_smoke.ino"}
        if not all("Xeno-Language/" + path in names for path in required):
            raise ValueError("Incomplete Arduino library")
    print(f"{output}: {len(selected)} files; version {version}; source {revision}")
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ref", default="HEAD")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    package(args.ref, args.output)
