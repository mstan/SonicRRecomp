#!/usr/bin/env python3
"""Sonic R release identity and payload are declared beside this wrapper."""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
if __name__ == "__main__":
    raise SystemExit(subprocess.call([sys.executable, str(ROOT / "saturnllr/tools/release/stage_windows.py"),
                                     "--recipe", str(Path(__file__).with_name("release_windows.json")),
                                     "--game-root", str(ROOT), "--ui-root", str(ROOT / "recomp-ui"), *sys.argv[1:]]))
