"""
CS2 Optimizer E2E Test Suite Orchestrator.
Discovers and executes Tier 1, Tier 2, Tier 3, and Tier 4 test suites.
Outputs formatted results and generates machine-readable test_run_report.json.
Exits with code 0 on 100% pass, non-zero on failure.
"""

import os
import sys
import time
import json
import unittest
from pathlib import Path

TESTS_DIR = Path(__file__).resolve().parent
PROJECT_ROOT = TESTS_DIR.parent.parent


class DetailedTestResult(unittest.TextTestResult):
    def __init__(self, stream, descriptions, verbosity):
        super().__init__(stream, descriptions, verbosity)
        self.test_records = []

    def startTest(self, test):
        super().startTest(test)
        self._start_time = time.time()

    def addSuccess(self, test):
        super().addSuccess(test)
        elapsed = time.time() - self._start_time
        self.test_records.append({
            "test": str(test),
            "status": "PASS",
            "duration_ms": round(elapsed * 1000, 2),
            "error": None
        })

    def addError(self, test, err):
        super().addError(test, err)
        elapsed = time.time() - self._start_time
        self.test_records.append({
            "test": str(test),
            "status": "ERROR",
            "duration_ms": round(elapsed * 1000, 2),
            "error": self._exc_info_to_string(err, test)
        })

    def addFailure(self, test, err):
        super().addFailure(test, err)
        elapsed = time.time() - self._start_time
        self.test_records.append({
            "test": str(test),
            "status": "FAIL",
            "duration_ms": round(elapsed * 1000, 2),
            "error": self._exc_info_to_string(err, test)
        })

    def addSkip(self, test, reason):
        super().addSkip(test, reason)
        elapsed = time.time() - self._start_time
        self.test_records.append({
            "test": str(test),
            "status": "SKIP",
            "duration_ms": round(elapsed * 1000, 2),
            "error": reason
        })


def run_e2e_suite():
    print("===================================================================")
    print("      CS2 OPTIMIZER & UNIVERSAL FRAME GENERATION E2E TEST SUITE     ")
    print("      Tiers 1-4 Verification (Feature, Boundary, Pairwise, Real)   ")
    print("===================================================================\n")

    loader = unittest.TestLoader()
    suite = unittest.TestSuite()

    # Discover all test_tier*.py files
    suite.addTests(loader.discover(start_dir=str(TESTS_DIR), pattern="test_tier*.py"))

    runner = unittest.TextTestRunner(
        resultclass=DetailedTestResult,
        verbosity=2,
        stream=sys.stdout
    )

    start_time = time.time()
    result = runner.run(suite)
    total_duration = time.time() - start_time

    # Run native C++ harness if present
    cxx_harness = TESTS_DIR / "test_harness_cxx.exe"
    cxx_success = True
    cxx_output = ""
    if cxx_harness.exists():
        print("\n-------------------------------------------------------------------")
        print("Executing Native C++ E2E Verification Harness (Direct3D 11 / DXGI)...")
        print("-------------------------------------------------------------------")
        import subprocess
        proc = subprocess.run([str(cxx_harness)], capture_output=True, text=True)
        print(proc.stdout)
        if proc.returncode != 0:
            cxx_success = False
            print(f"[ERROR] Native C++ harness failed with code {proc.returncode}")

    overall_success = result.wasSuccessful() and cxx_success

    # Generate JSON summary
    report = {
        "timestamp": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "total_tests": result.testsRun + (5 if cxx_harness.exists() else 0),
        "passed": (result.testsRun - len(result.failures) - len(result.errors) - len(result.skipped)) + (5 if cxx_success and cxx_harness.exists() else 0),
        "failed": len(result.failures) + (0 if cxx_success else 1),
        "errors": len(result.errors),
        "skipped": len(result.skipped),
        "duration_seconds": round(total_duration, 3),
        "success": overall_success,
        "records": result.test_records
    }

    report_path = TESTS_DIR / "test_run_report.json"
    with open(report_path, "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)

    print("\n-------------------------------------------------------------------")
    print(f"Summary: {report['total_tests']} Total Tests Run in {report['duration_seconds']}s")
    print(f"Passed: {report['passed']} | Failed: {report['failed']} | Errors: {report['errors']} | Skipped: {report['skipped']}")
    print(f"Detailed Report: {report_path}")
    print("-------------------------------------------------------------------")

    return 0 if overall_success else 1


if __name__ == "__main__":
    sys.exit(run_e2e_suite())
