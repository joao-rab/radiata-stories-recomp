"""Checks the preparing program's refusals, without any game data."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

program = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    env = {**os.environ, "RECOMPLAUNCHER": "1", "RECOMPLAUNCHER_DATA": str(root / "data")}

    def run(*args):
        result = subprocess.run([program, *args], cwd=root, env=env, capture_output=True, text=True)
        print(result.returncode, result.stdout, result.stderr)
        return result

    assert run().returncode == 2
    wrong = root / "wrong.iso"
    wrong.write_bytes(bytes(40000))
    result = run("--prepare", f"--game={wrong}")
    assert result.returncode == 2 and "wrong-input game" in result.stderr
    assert not (root / "data" / "prepared-version").exists()
