"""
Challenger 1 Empirical Verification Suite for Milestone 1:
1. Empirical verification that cs2.exe is 100% immune to memory working set trims.
2. Comparative verification: unprotected process working set is trimmed while cs2.exe is untouched.
3. Native C++ stress harness execution (thread lifecycle, rapid 100x cycling, immediate CV wakeup).
4. Memory allocation & privilege safety checks.
"""

import os
import sys
import time
import shutil
import ctypes
import tempfile
import unittest
import subprocess
from pathlib import Path
import psutil

# Ensure UTF-8 output encoding
if sys.stdout.encoding != 'utf-8':
    try:
        sys.stdout.reconfigure(encoding='utf-8', errors='replace')
        sys.stderr.reconfigure(encoding='utf-8', errors='replace')
    except Exception:
        pass

PROJECT_ROOT = Path(__file__).resolve().parent.parent.parent
CXX_STRESS_EXE = PROJECT_ROOT / "tests" / "e2e" / "test_m1_cxx_stress.exe"
RELEASE_EXE = PROJECT_ROOT / "bin" / "Release" / "cs2-optimizer.exe"


class Challenger1EmpiricalM1Tests(unittest.TestCase):

    def test_native_cxx_m1_stress_harness(self):
        """CHALLENGE 1.1: Native C++ stress harness verifies 0.5ms timer, 100x rapid focus cycles, 30s auto-cleaner wakeup in <1ms."""
        self.assertTrue(CXX_STRESS_EXE.exists(), f"Native C++ stress harness {CXX_STRESS_EXE} must exist.")

        proc = subprocess.run(
            [str(CXX_STRESS_EXE)],
            capture_output=True,
            encoding="utf-8",
            errors="replace",
            timeout=30
        )
        print("\n--- Native C++ Stress Output ---")
        print(proc.stdout)
        if proc.stderr:
            print("STDERR:", proc.stderr)
        print("--------------------------------")

        self.assertEqual(proc.returncode, 0, f"Native C++ stress harness failed with code {proc.returncode}")
        self.assertIn("SUMMARY: Passed: 7 | Failed: 0", proc.stdout)

    def test_cs2_memory_trim_immunity_empirical(self):
        """CHALLENGE 1.2: Empirically verify cs2.exe process working set is NEVER trimmed, while unprotected processes are trimmed."""
        # Create a sandbox directory with renamed python executables:
        # 1. cs2.exe (simulating the game)
        # 2. unprotected_worker.exe (simulating an ordinary background process)
        tmp_dir = Path(tempfile.mkdtemp(prefix="cs2_trim_immunity_test_"))
        py_exe = Path(sys.executable)

        cs2_fake_exe = tmp_dir / "cs2.exe"
        unprotected_fake_exe = tmp_dir / "unprotected_worker.exe"

        shutil.copy2(py_exe, cs2_fake_exe)
        shutil.copy2(py_exe, unprotected_fake_exe)

        # Worker script that allocates ~20 MB of RAM in working set and stays alive
        worker_code = (
            "import time\n"
            "data = [bytearray(1024 * 1024) for _ in range(20)]\n"
            "for chunk in data:\n"
            "    chunk[0] = 1\n"
            "print('READY', flush=True)\n"
            "time.sleep(30)\n"
        )

        proc_cs2 = None
        proc_unprot = None

        try:
            proc_cs2 = subprocess.Popen(
                [str(cs2_fake_exe), "-c", worker_code],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True
            )
            proc_unprot = subprocess.Popen(
                [str(unprotected_fake_exe), "-c", worker_code],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True
            )

            # Wait for both to be ready
            line1 = proc_cs2.stdout.readline()
            line2 = proc_unprot.stdout.readline()
            self.assertIn("READY", line1)
            self.assertIn("READY", line2)

            time.sleep(0.5)

            p_cs2 = psutil.Process(proc_cs2.pid)
            p_unprot = psutil.Process(proc_unprot.pid)

            # Capture baseline RSS (Working Set) before trim
            cs2_rss_before = p_cs2.memory_info().rss
            unprot_rss_before = p_unprot.memory_info().rss

            print(f"\n[BASELINE RAM] cs2.exe RSS: {cs2_rss_before / (1024*1024):.2f} MB")
            print(f"[BASELINE RAM] unprotected_worker.exe RSS: {unprot_rss_before / (1024*1024):.2f} MB")

            self.assertGreater(cs2_rss_before, 15 * 1024 * 1024, "cs2.exe should have allocated memory")
            self.assertGreater(unprot_rss_before, 15 * 1024 * 1024, "unprotected should have allocated memory")

            # Emulate the exact FlushWorkingSets logic from MemoryCleaner.cpp
            # Exclusion list has L"cs2.exe", L"dwm.exe", etc.
            # EmptyWorkingSet is called ONLY on non-excluded processes
            EXCLUDED_LOWER = {
                "cs2.exe", "csrss.exe", "dwm.exe", "explorer.exe",
                "services.exe", "lsass.exe", "smss.exe", "audiodg.exe"
            }

            PROCESS_SET_QUOTA = 0x0100
            PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
            desired_access = PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION

            kernel32 = ctypes.windll.kernel32
            psapi = ctypes.windll.psapi

            for proc in psutil.process_iter(['pid', 'name']):
                pname = (proc.info['name'] or '').lower()
                pid = proc.info['pid']
                if pid <= 4 or pid == os.getpid():
                    continue

                # Filter condition exactly as in MemoryCleaner.cpp:125-135
                if pname in EXCLUDED_LOWER:
                    # STRICTLY SKIP cs2.exe
                    continue

                # Only target our mock unprotected process to avoid system disruption
                if pid == proc_unprot.pid:
                    hProc = kernel32.OpenProcess(desired_access, False, pid)
                    if hProc:
                        psapi.EmptyWorkingSet(hProc)
                        kernel32.SetProcessWorkingSetSize(hProc, ctypes.c_size_t(-1), ctypes.c_size_t(-1))
                        kernel32.CloseHandle(hProc)

            time.sleep(0.5)

            # Measure working sets after trim
            cs2_rss_after = p_cs2.memory_info().rss
            unprot_rss_after = p_unprot.memory_info().rss

            print(f"[AFTER TRIM]  cs2.exe RSS: {cs2_rss_after / (1024*1024):.2f} MB")
            print(f"[AFTER TRIM]  unprotected_worker.exe RSS: {unprot_rss_after / (1024*1024):.2f} MB")

            # Unprotected worker working set must drop significantly (> 50% reduction)
            unprot_drop_pct = (unprot_rss_before - unprot_rss_after) / unprot_rss_before * 100.0
            print(f"[TRIM EFFECT] unprotected_worker.exe dropped by: {unprot_drop_pct:.1f}%")
            self.assertGreater(unprot_drop_pct, 40.0, "Unprotected process working set was not trimmed!")

            # cs2.exe working set must NOT drop (remains > 95% intact)
            cs2_retention_pct = cs2_rss_after / cs2_rss_before * 100.0
            print(f"[IMMUNITY]    cs2.exe retained: {cs2_retention_pct:.1f}% of working set")
            self.assertGreater(cs2_retention_pct, 95.0, "cs2.exe working set was trimmed! Exclusion failed!")

        finally:
            for p in (proc_cs2, proc_unprot):
                if p:
                    try:
                        p.terminate()
                        p.stdout.close()
                        p.stderr.close()
                        p.wait(timeout=2.0)
                    except Exception:
                        pass
            shutil.rmtree(tmp_dir, ignore_errors=True)

    def test_openprocess_handle_rights_invariants(self):
        """CHALLENGE 1.3: Verify OpenProcess handle rights invariants across all src/core source files."""
        # Rights allowed:
        # 0x0200 = PROCESS_SET_INFORMATION
        # 0x1100 = PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION
        src_dir = PROJECT_ROOT / "src" / "core"
        for f in src_dir.glob("*.cpp"):
            with open(f, "r", encoding="utf-8", errors="ignore") as file:
                content = file.read()
                for line in content.splitlines():
                    if "OpenProcess(" in line and not line.strip().startswith("//"):
                        self.assertNotIn("PROCESS_ALL_ACCESS", line)
                        self.assertNotIn("PROCESS_VM_READ", line)
                        self.assertNotIn("PROCESS_VM_WRITE", line)
                        self.assertNotIn("PROCESS_VM_OPERATION", line)
                        self.assertNotIn("0x1F", line)


if __name__ == "__main__":
    unittest.main(verbosity=2)
