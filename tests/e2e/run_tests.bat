@echo off
echo ===================================================================
echo   CS2 OPTIMIZER ^& UNIVERSAL FRAME GENERATION - E2E TEST SUITE
echo ===================================================================

python "%~dp0run_tests.py" %*
if errorlevel 1 (
    echo [FAIL] E2E test suite encountered errors.
    exit /b 1
) else (
    echo [PASS] All E2E test suites passed successfully!
    exit /b 0
)
