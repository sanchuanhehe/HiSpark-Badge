"""Run a real Ninja edge with closed stdin and captured output, outside the project."""

import os
import subprocess
import sys
import tempfile
from pathlib import Path


def check(executable, timeout=15):
    with tempfile.TemporaryDirectory(dir=Path(__file__).parent) as tmp:
        work = Path(tmp)
        command = "cmd.exe /d /c echo PH3>result" if os.name == "nt" else "echo PH3 >result"
        (work / "build.ninja").write_text(
            f"rule check\n  command = {command}\nbuild result: check\n", encoding="ascii"
        )
        try:
            run = subprocess.run(
                [str(executable), "-j2", "result"],
                cwd=work,
                stdin=subprocess.DEVNULL,
                capture_output=True,
                timeout=timeout,
                creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0,
            )
        except subprocess.TimeoutExpired:
            raise SystemExit(f"Ninja noninteractive test timed out after {timeout}s: {executable}")
        result = work / "result"
        if run.returncode or not result.is_file() or result.read_bytes().strip() != b"PH3":
            raise SystemExit(f"Ninja probe failed: {executable} {run.stdout!r} {run.stderr!r}")
        print("Ninja noninteractive build OK:", executable)


if __name__ == "__main__":
    check(Path(sys.argv[1]).resolve())
