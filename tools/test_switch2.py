"""Build and run the portable USB profile checks with a host C++ compiler."""

from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    with tempfile.TemporaryDirectory() as directory:
        out = Path(directory)
        # The real gip.h types need only these standard definitions on a host.
        (out / "Arduino.h").write_text("#include <stdint.h>\n#include <stddef.h>\n")
        exe = out / ("switch2-test.exe" if os.name == "nt" else "switch2-test")
        subprocess.run([
            os.environ.get("CXX", "c++"), "-std=c++11", "-Wall", "-Wextra", "-Werror",
            "-I", str(out), "-I", str(ROOT / "src"), str(ROOT / "tools/test_switch2.cpp"),
            "-o", str(exe),
        ], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
