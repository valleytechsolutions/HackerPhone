"""Package the public installer, verified application and local recovery guide."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
from site_docs import build_docs

ROOT = Path(__file__).resolve().parents[1]

def build(output):
    output = output.resolve()
    if output.exists() and any(output.iterdir()):
        raise ValueError("Choose an empty staging directory.")
    manifest = json.loads((ROOT / "web/manifest.json").read_text())
    relative = Path(manifest["file"])
    source = (ROOT / "web" / relative).resolve()
    if not source.is_relative_to(ROOT / "web"):
        raise ValueError("Firmware path leaves the public web folder.")
    payload = source.read_bytes()
    if len(payload) != manifest["size"] or hashlib.sha256(payload).hexdigest() != manifest["sha256"]:
        raise ValueError("Firmware does not match the release manifest.")
    shutil.copytree(ROOT / "web", output, ignore=shutil.ignore_patterns(".*"), dirs_exist_ok=True)
    subprocess.run(["git", "archive", "--format=zip", "--output=" + str(output / "source.zip"), "HEAD"], cwd=ROOT, check=True)
    build_docs(ROOT, output, repo="HackerPhone", home="https://valleytech-hackerphone.pages.dev/", download=manifest["file"])
    print("Prepared the verified HackerPhone installer and local guides.")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    build(parser.parse_args().output)
