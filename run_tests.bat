@echo off
rem ============================================================
rem  Run every test script and save the console output to
rem  test\*.out  (run build.bat first).
rem ============================================================
setlocal
cd /d "%~dp0"

if not exist build\CampusActivity.exe (
    echo build\CampusActivity.exe not found. Run build.bat first.
    exit /b 1
)

for %%t in (T1_lecture_rule T2_competition_rule T3_polymorphic_collection T4_regression robustness T1_combined_query T2_sort T3_empty_query T2_missing_file T3_broken_record) do (
    echo === Running %%t ===
    build\CampusActivity.exe < test\%%t.in > test\%%t.out 2>&1
    if errorlevel 1 (
        echo %%t FAILED
    ) else (
        echo wrote test\%%t.out
    )
)

rem T1_save_restart needs two program runs: phase 1 saves and exits,
rem phase 2 starts again and loads the same file, proving the data
rem survives a restart. Both outputs are appended into one file.
echo === Running T1_save_restart ===
build\CampusActivity.exe < test\T1_save_restart_phase1.in > test\T1_save_restart.out 2>&1
build\CampusActivity.exe < test\T1_save_restart_phase2.in >> test\T1_save_restart.out 2>&1
if errorlevel 1 (
    echo T1_save_restart FAILED
) else (
    echo wrote test\T1_save_restart.out
)

echo.
echo All tests finished. Results are in test\*.out
endlocal
