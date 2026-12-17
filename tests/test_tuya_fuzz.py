# SPDX-License-Identifier: MIT
"""Fixed-seed fuzz corpus for the UART parser and controller under sanitizers."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class TuyaFuzzTests(unittest.TestCase):
    def test_fixed_seed_corpus_under_sanitizers(self):
        compiler = shutil.which("clang++") or shutil.which("g++")
        if not compiler:
            self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "tuya_fuzz"
            subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O1", "-g",
                            "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined",
                            "-DWINDCALM_FUZZ_STANDALONE", "-I", str(ROOT / "firmware/WindCalmController"),
                            str(ROOT / "tests/fuzz/tuya_fuzz.cpp"), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True, timeout=120)


if __name__ == "__main__":
    unittest.main()
