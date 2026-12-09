@echo off
rem ============================================================================
rem  bench_mwr.bat - benchmark of the MiniWinrar command line, written as a table.
rem
rem  One file, plain cmd only (no PowerShell, Python or wmic), so it runs from
rem  any cmd.exe and from old Windows PowerShell (.\bench_mwr.bat ...).
rem
rem  What it does:
rem    1. Creates its own key store and key (MiniWinrar keygen) and reads the Key ID.
rem    2. Generates a test data set (text, random bytes, a folder tree), or
rem       uses your folder given with --data.
rem    3. For every compression mode: encrypt, info, decrypt, and checks that
rem       every restored file equals the original (fc /b).
rem    4. Writes the results as a Markdown table to the console and the report.
rem    5. Appends everything it shows, plus every MiniWinrar command with its exit
rem       code and time (and its output when it fails), to a .txt log file.
rem
rem  Usage:   bench_mwr.bat [options]      (bench_mwr.bat --help lists them)
rem  Exit:    0 = every check passed, 1 = a check failed, 2 = bad option/setup
rem
rem  Units: MB = 1,000,000 bytes. MB/s = MB of original data per second of
rem  wall-clock time of the MiniWinrar process (reading and writing files included).
rem  Time resolution is 10 ms (%TIME%).
rem ============================================================================
setlocal EnableExtensions EnableDelayedExpansion
rem  Folder of this file. Read before "shift", which also moves %0.
set "HERE=%~dp0"
rem  Options as typed, for the log.
set "ARGS=%*"

rem ---------------------------------------------------------------- SETTINGS
rem  Command-line options override these values.
rem  EXE           MiniWinrar.exe to test; empty = Bin\x64\Release\MiniWinrar.exe next to
rem                this file, then MiniWinrar.exe next to this file, then PATH
set "EXE="
rem  DATA_MB       size of the generated data set in MB (1 - 20000)
set "DATA_MB=200"
rem  COMPRESSIONS  modes to measure, separated by spaces; empty = "none" plus
rem                every mode listed by "MiniWinrar version" (a build made with
rem                MwrCompression=zlib or lzma has only one of deflate/lzma)
set "COMPRESSIONS="
rem  RUNS          runs per mode; the fastest run is reported
set "RUNS=1"
rem  DATA          your own file or folder to measure; empty = generated data
set "DATA="
rem  WORK          work folder (key store, archives, restored files)
set "WORK=!HERE!verify\bench"
rem  REPORT        report file (overwritten); the table is also on screen
set "REPORT=!HERE!verify\bench-report.md"
rem  LOG           log file (.txt); each run is appended with a header line
set "LOG=!HERE!verify\bench-log.txt"
set "LOG_ON=0"
rem  KEEP          1 = keep generated data, archives and restored files after
rem                a passing run (they are always kept after a failure)
set "KEEP=0"

rem ------------------------------------------------------------ options
:args
if "%~1"=="" goto args_done
if /i "%~1"=="--help" goto help
if /i "%~1"=="-h" goto help
if /i "%~1"=="/?" goto help
if /i "%~1"=="--keep" (
    set "KEEP=1"
    shift
    goto args
)
if "%~2"=="" (
    echo Error: option %1 needs a value. See bench_mwr.bat --help
    exit /b 2
)
if /i "%~1"=="--exe" (
    set "EXE=%~2"
) else if /i "%~1"=="--mb" (
    set "DATA_MB=%~2"
) else if /i "%~1"=="--comp" (
    set "COMPRESSIONS=%~2"
) else if /i "%~1"=="--runs" (
    set "RUNS=%~2"
) else if /i "%~1"=="--data" (
    set "DATA=%~2"
) else if /i "%~1"=="--work" (
    set "WORK=%~2"
) else if /i "%~1"=="--log" (
    set "LOG=%~2"
) else if /i "%~1"=="--report" (
    set "REPORT=%~2"
) else (
    echo Error: unknown option %1. See bench_mwr.bat --help
    exit /b 2
)
shift
shift
goto args
:args_done

rem ------------------------------------------------------------ checks
echo(%DATA_MB%| findstr /r "^[1-9][0-9]*$" >nul || (
    echo Error: --mb must be a whole number of MB, got "!DATA_MB!"
    exit /b 2
)
if !DATA_MB! GTR 20000 (
    echo Error: --mb is limited to 20000
    exit /b 2
)
echo(%RUNS%| findstr /r "^[1-9][0-9]*$" >nul || (
    echo Error: --runs must be a whole number, got "!RUNS!"
    exit /b 2
)

if "!EXE!"=="" (
    if exist "!HERE!Bin\x64\Release\MiniWinrar.exe" (
        set "EXE=!HERE!Bin\x64\Release\MiniWinrar.exe"
    ) else if exist "!HERE!MiniWinrar.exe" (
        set "EXE=!HERE!MiniWinrar.exe"
    ) else (
        for /f "delims=" %%P in ('where MiniWinrar.exe 2^>nul') do if "!EXE!"=="" set "EXE=%%P"
    )
)
if "!EXE!"=="" (
    echo Error: MiniWinrar.exe not found. Build it or pass --exe PATH
    exit /b 2
)
for %%I in ("!EXE!") do set "EXE=%%~fI"
if not exist "!EXE!" (
    echo Error: MiniWinrar.exe not found: "!EXE!"
    exit /b 2
)
set "COMP_FROM=--comp"
if "!COMPRESSIONS!"=="" (
    set "COMP_FROM=detected with: "!EXE!" version"
    rem  Lines of "MiniWinrar version" such as "  Compression 3    lzma: LZMA2 ..."
    set "COMPRESSIONS=none"
    for /f "tokens=1,3" %%A in ('""!EXE!" version"') do (
        if /i "%%A"=="Compression" (
            set "MODE=%%B"
            set "MODE=!MODE::=!"
            if /i not "!MODE!"=="none" set "COMPRESSIONS=!COMPRESSIONS! !MODE!"
        )
    )
)
for %%I in ("!WORK!") do set "WORK=%%~fI"
for %%I in ("!REPORT!") do set "REPORT=%%~fI"
for %%I in ("!LOG!") do set "LOG=%%~fI"
if not "!DATA!"=="" (
    for %%I in ("!DATA!") do set "DATA=%%~fI"
    if not exist "!DATA!" (
        echo Error: --data not found: "!DATA!"
        exit /b 2
    )
)

rem  UTF-8 console on Windows 10 and later, so file names with accents in
rem  --data survive "dir /b" and "fc". Older Windows keeps its code page.
set "OLD_CP="
for /f "tokens=2 delims=:" %%A in ('chcp') do set "OLD_CP=%%A"
if defined OLD_CP set "OLD_CP=!OLD_CP: =!"
if defined OLD_CP set "OLD_CP=!OLD_CP:.=!"
ver | findstr /c:" 10." >nul && chcp 65001 >nul

rem ------------------------------------------------------------ log
for %%I in ("!LOG!") do if not exist "%%~dpI" mkdir "%%~dpI" 2>nul
(type nul >>"!LOG!") 2>nul || (
    echo Error: cannot write the log file "!LOG!"
    call :finish 2
    exit /b 2
)
set "LOG_ON=1"
>>"!LOG!" echo ############################################################
>>"!LOG!" echo # bench_mwr run: %DATE% %TIME%
set "L=# options: !ARGS!"
call :logvar L
set "L=# compressions: !COMPRESSIONS!   (!COMP_FROM!)"
call :logvar L
set "L=# Each MiniWinrar command below is logged as it was run ($ line), then its exit"
call :logvar L
set "L=# code, time and output (-> lines). Commands use the key store from"
call :logvar L
set "L=# MWR_KEYSTORE, so they need no --keystore option."
call :logvar L
>>"!LOG!" echo ############################################################

rem ------------------------------------------------------------ work folder
if exist "!WORK!" rd /s /q "!WORK!"
mkdir "!WORK!" 2>nul
if not exist "!WORK!" (
    set "L=Error: cannot create the work folder "!WORK!""
    call :outlog L
    call :finish 2
    exit /b 2
)
for %%I in ("!REPORT!") do if not exist "%%~dpI" mkdir "%%~dpI"
set "MWR_KEYSTORE=!WORK!\keystore"
set "FAILED=0"

set "L============================================================="
call :outlog L
set "L= bench_mwr: !EXE!"
call :outlog L
set "L= work     : !WORK!"
call :outlog L
set "L= log      : !LOG!"
call :outlog L
set "L============================================================="
call :outlog L

rem ------------------------------------------------------------ key
set "L=[1/4] Creating a key in !MWR_KEYSTORE!"
call :outlog L
set "L=      $ set MWR_KEYSTORE=!MWR_KEYSTORE!"
call :logvar L
set "L=      $ "!EXE!" keygen --name bench"
call :logvar L
"!EXE!" keygen --name bench >"!WORK!\keygen.txt" 2>&1
set "RC=!errorlevel!"
set "L=        -> exit !RC!"
call :logvar L
call :logfile "!WORK!\keygen.txt"
if not "!RC!"=="0" (
    type "!WORK!\keygen.txt"
    set "L=Error: MiniWinrar keygen failed"
    call :outlog L
    call :finish 2
    exit /b 2
)
set "KEY="
for /f "tokens=2 delims=:" %%K in ('findstr /c:"Key ID:" "!WORK!\keygen.txt"') do set "KEY=%%K"
if defined KEY set "KEY=!KEY: =!"
if "!KEY!"=="" (
    type "!WORK!\keygen.txt"
    set "L=Error: no Key ID in the keygen output"
    call :outlog L
    call :finish 2
    exit /b 2
)
set "L=      Key ID: !KEY!"
call :outlog L

rem ------------------------------------------------------------ data
if "!DATA!"=="" (
    set "SRC=!WORK!\data"
    set "L=[2/4] Generating about !DATA_MB! MB of test data in !SRC!"
    call :outlog L
    call :generate "!SRC!" !DATA_MB!
    if errorlevel 1 (
        set "L=Error: generating the data set failed"
        call :outlog L
        call :finish 2
        exit /b 2
    )
    set "DATA_KIND=generated: 50 %% text, 30 %% random bytes, 20 %% folder tree of small files"
) else (
    set "SRC=!DATA!"
    set "L=[2/4] Using your data: !SRC!"
    call :outlog L
    set "DATA_KIND=your data"
)
call :tree_size "!SRC!" SRC_KB SRC_FILES
for %%I in ("!SRC!") do set "SRC_NAME=%%~nxI"
call :strlen SRC_LEN "!SRC!"
call :fmt1 SRC_MB !SRC_KB! 100
set "L=      !SRC_FILES! file(s), !SRC_MB! MB"
call :outlog L

rem ------------------------------------------------------------ startup
set "L=[3/4] Startup time: MiniWinrar version x 10"
call :outlog L
set "L=      $ "!EXE!" version     (10 times, output discarded)"
call :logvar L
call :now T1
for /l %%N in (1,1,10) do "!EXE!" version >nul 2>&1
call :now T2
call :elapsed STARTUP_CS !T1! !T2!
rem  10 runs: total centiseconds = average milliseconds
set "STARTUP_MS=!STARTUP_CS!"
set "L=        -> average !STARTUP_MS! ms per run"
call :logvar L

rem ------------------------------------------------------------ measure
set "L=[4/4] Measuring: !COMPRESSIONS! (!RUNS! run(s) each)"
call :outlog L
set "ROWS=0"
for %%C in (!COMPRESSIONS!) do call :bench_one %%C

rem ------------------------------------------------------------ report
type nul >"!REPORT!"
set "CPU=unknown"
for /f "tokens=2,*" %%A in ('reg query "HKLM\HARDWARE\DESCRIPTION\System\CentralProcessor\0" /v ProcessorNameString 2^>nul ^| findstr /i "ProcessorNameString"') do set "CPU=%%B"
set "OSVER=unknown"
for /f "delims=" %%V in ('ver') do set "OSVER=%%V"
set "L=# MiniWinrar benchmark"
call :outvar L
call :blank
set "L=- Date: %DATE% %TIME%"
call :outvar L
set "L=- MiniWinrar: !EXE!"
call :outvar L
set "L=- CPU: !CPU! (!NUMBER_OF_PROCESSORS! logical processors)"
call :outvar L
set "L=- OS: !OSVER!"
call :outvar L
set "L=- Data: !SRC! (!DATA_KIND!), !SRC_FILES! file(s), !SRC_MB! MB"
call :outvar L
set "L=- Startup: MiniWinrar version takes !STARTUP_MS! ms (average of 10 runs)"
call :outvar L
set "L=- Runs per mode: !RUNS! (the fastest is reported). MB = 1,000,000 bytes; time includes reading and writing files"
call :outvar L
call :blank
set "L=| Compression | Data MB | Archive MB | Saved %% | Encrypt s | Encrypt MB/s | Decrypt s | Decrypt MB/s | Check |"
call :outvar L
set "L=| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |"
call :outvar L
for /l %%R in (1,1,!ROWS!) do call :outvar ROW%%R
call :blank
if "!FAILED!"=="0" (
    set "L=Result: all checks passed."
) else (
    set "L=Result: !FAILED! mode(s) FAILED; see the *.txt logs in !WORK!"
)
call :outvar L
call :blank
set "L=Report: !REPORT!"
call :outlog L
set "L=Log   : !LOG!"
call :outlog L

if "!FAILED!"=="0" if "!KEEP!"=="0" (
    for %%C in (!COMPRESSIONS!) do (
        if exist "!WORK!\%%C.mwr" del /q "!WORK!\%%C.mwr"
        if exist "!WORK!\out-%%C" rd /s /q "!WORK!\out-%%C"
    )
    if "!DATA!"=="" if exist "!WORK!\data" rd /s /q "!WORK!\data"
)
if "!FAILED!"=="0" (
    call :finish 0
    exit /b 0
)
call :finish 1
exit /b 1


rem ============================================================================
rem  :bench_one MODE - encrypt, info, decrypt and check one compression mode;
rem  appends one table row ROWn.
rem ============================================================================
:bench_one
set "C=%~1"
set "ARC=!WORK!\!C!.mwr"
set "OUT=!WORK!\out-!C!"
set "BEST_E="
set "BEST_D="
set "STATUS=OK"
set "L=  - !C!"
call :outlog L
for /l %%R in (1,1,!RUNS!) do call :bench_run
if not "!STATUS!"=="OK" goto bench_row

set "L=      $ "!EXE!" info "!ARC!""
call :logvar L
"!EXE!" info "!ARC!" >"!WORK!\!C!-info.txt" 2>&1
set "RC=!errorlevel!"
set "L=        -> exit !RC!   (output: only the Compression line is logged)"
call :logvar L
for /f "delims=" %%O in ('findstr /c:"Compression" "!WORK!\!C!-info.txt" 2^>nul') do >>"!LOG!" echo(        %%O
if not "!RC!"=="0" (
    call :logfile "!WORK!\!C!-info.txt"
    set "STATUS=FAIL: info exit !RC!"
    goto bench_row
)
call :verify "!SRC!" "!OUT!\!SRC_NAME!"
set "L=      $ fc /b ^<each source file^> ^<restored file^>   (!SRC_FILES! file(s), compared with "!OUT!\!SRC_NAME!")"
call :logvar L
set "L=        -> !STATUS!"
call :logvar L

:bench_row
set "ARC_KB=0"
if exist "!ARC!" call :tree_size "!ARC!" ARC_KB ARC_FILES
call :fmt1 ARC_MB !ARC_KB! 100
set "SAVED=-"
if !SRC_KB! GTR 0 if !ARC_KB! GTR 0 call :saved SAVED !SRC_KB! !ARC_KB!
set "E_S=-"
set "E_MBPS=-"
set "D_S=-"
set "D_MBPS=-"
if defined BEST_E (
    call :fmt2 E_S !BEST_E!
    call :mbps E_MBPS !SRC_KB! !BEST_E!
)
if defined BEST_D (
    call :fmt2 D_S !BEST_D!
    call :mbps D_MBPS !SRC_KB! !BEST_D!
)
set /a ROWS+=1
set "ROW!ROWS!=| !C! | !SRC_MB! | !ARC_MB! | !SAVED! | !E_S! | !E_MBPS! | !D_S! | !D_MBPS! | !STATUS! |"
if not "!STATUS!"=="OK" set /a FAILED+=1
set "L=    encrypt !E_S! s, decrypt !D_S! s, archive !ARC_MB! MB, check: !STATUS!"
call :outlog L
exit /b 0

rem  :bench_run - one encrypt + decrypt run of mode C; keeps the fastest times
:bench_run
if not "!STATUS!"=="OK" exit /b 0
if exist "!ARC!" del /q "!ARC!"
if exist "!OUT!" rd /s /q "!OUT!"
mkdir "!OUT!"
set "L=      $ "!EXE!" encrypt "!SRC!" --key !KEY! --out "!ARC!" --compression !C!"
call :logvar L
call :now T1
"!EXE!" encrypt "!SRC!" --key !KEY! --out "!ARC!" --compression !C! >"!WORK!\!C!-encrypt.txt" 2>&1
set "RC=!errorlevel!"
call :now T2
call :elapsed DT !T1! !T2!
call :fmt2 DT_S !DT!
set "L=        -> exit !RC!, !DT_S! s"
call :logvar L
call :logfile "!WORK!\!C!-encrypt.txt"
if not "!RC!"=="0" (
    set "STATUS=FAIL: encrypt exit !RC!"
    exit /b 0
)
if not defined BEST_E set "BEST_E=!DT!"
if !DT! LSS !BEST_E! set "BEST_E=!DT!"

set "L=      $ "!EXE!" decrypt "!ARC!" --out "!OUT!""
call :logvar L
call :now T1
"!EXE!" decrypt "!ARC!" --out "!OUT!" >"!WORK!\!C!-decrypt.txt" 2>&1
set "RC=!errorlevel!"
call :now T2
call :elapsed DT !T1! !T2!
call :fmt2 DT_S !DT!
set "L=        -> exit !RC!, !DT_S! s"
call :logvar L
call :logfile "!WORK!\!C!-decrypt.txt"
if not "!RC!"=="0" (
    set "STATUS=FAIL: decrypt exit !RC!"
    exit /b 0
)
if not defined BEST_D set "BEST_D=!DT!"
if !DT! LSS !BEST_D! set "BEST_D=!DT!"
exit /b 0


rem ============================================================================
rem  :verify SOURCE RESTORED - sets STATUS=FAIL... unless every file of SOURCE
rem  exists in RESTORED with the same bytes and the file counts are equal.
rem ============================================================================
:verify
set "V_SRC=%~1"
set "V_DST=%~2"
if not exist "!V_SRC!\*" (
    fc /b "!V_SRC!" "!V_DST!" >nul 2>&1 || set "STATUS=FAIL: restored file differs"
    exit /b 0
)
set "V_BAD=0"
set "V_N=0"
for /f "delims=" %%F in ('dir /s /b /a-d "!V_SRC!" 2^>nul') do (
    set /a V_N+=1
    set "V_F=%%F"
    set "V_REL=!V_F:~%SRC_LEN%!"
    fc /b "%%F" "!V_DST!!V_REL!" >nul 2>&1 || set /a V_BAD+=1
)
set "V_M=0"
for /f "delims=" %%F in ('dir /s /b /a-d "!V_DST!" 2^>nul') do set /a V_M+=1
if not "!V_BAD!"=="0" (
    set "STATUS=FAIL: !V_BAD! restored file(s) differ"
    exit /b 0
)
if not "!V_N!"=="!V_M!" set "STATUS=FAIL: !V_N! files in, !V_M! restored"
exit /b 0


rem ============================================================================
rem  :generate FOLDER MB - writes about MB megabytes of test data:
rem    text\    50 %  four large text files (log, CSV, JSON, source code)
rem    random\  30 %  incompressible bytes (an archive made with --compression none)
rem    tree\    20 %  folder tree of small unique files, an empty file and folder
rem ============================================================================
:generate
set "G=%~1"
set /a G_KB=%~2*1000
set /a G_TEXT=G_KB/2, G_RAND=G_KB*3/10, G_TREE=G_KB-G_TEXT-G_RAND
mkdir "!G!\text" "!G!\random" "!G!\tree\empty folder" "!G!\seed" 2>nul
if not exist "!G!\seed" exit /b 1

rem  Seeds: 3000 unique lines each, about 200-300 KB
for %%S in (log csv json code) do call :seed "!G!\seed\%%S.txt" %%S 3000

rem  Text: one large file per seed, grown by doubling
set /a G_PART=G_TEXT/4
call :grow "!G!\text\server.log" "!G!\seed\log.txt" !G_PART!
call :grow "!G!\text\orders.csv" "!G!\seed\csv.txt" !G_PART!
call :grow "!G!\text\items.json" "!G!\seed\json.txt" !G_PART!
call :grow "!G!\text\module.cpp" "!G!\seed\code.txt" !G_PART!

rem  Random: encrypt text with --compression none; AES output looks random
call :grow "!G!\seed\plain.txt" "!G!\seed\csv.txt" !G_RAND!
set "L=      $ "!EXE!" encrypt "!G!\seed\plain.txt" --key !KEY! --out "!G!\random\blob.bin" --compression none"
call :logvar L
"!EXE!" encrypt "!G!\seed\plain.txt" --key !KEY! --out "!G!\random\blob.bin" --compression none >"!WORK!\gen-encrypt.txt" 2>&1
set "RC=!errorlevel!"
set "L=        -> exit !RC!   (random bytes for the data set)"
call :logvar L
call :logfile "!WORK!\gen-encrypt.txt"
if not "!RC!"=="0" exit /b 1
call :seed "!G!\seed\small.txt" log 300
set "L=      $ "!EXE!" encrypt "!G!\seed\small.txt" --key !KEY! --out "!G!\seed\small.bin" --compression none"
call :logvar L
"!EXE!" encrypt "!G!\seed\small.txt" --key !KEY! --out "!G!\seed\small.bin" --compression none >"!WORK!\gen-encrypt.txt" 2>&1
set "RC=!errorlevel!"
set "L=        -> exit !RC!   (random bytes for the folder tree)"
call :logvar L
call :logfile "!WORK!\gen-encrypt.txt"
if not "!RC!"=="0" exit /b 1

rem  Tree: up to 400 small files, each from its own unique seed of 300 lines
rem  (about 40 kB)
set /a G_N=G_TREE/40
if !G_N! GTR 400 set "G_N=400"
if !G_N! LSS 1 set "G_N=1"
set /a G_EACH=G_TREE/G_N
for /l %%I in (1,1,!G_N!) do call :tree_file %%I
type nul >"!G!\tree\empty.txt"
rd /s /q "!G!\seed"
exit /b 0

rem  :tree_file N - one file of the tree; every 8th file is random bytes
:tree_file
set /a T_A=%1 %% 4 + 1, T_B=%1 %% 3 + 1, T_D=%1 %% 2, T_K=%1 %% 4, T_R=%1 %% 8
set "T_DIR=!G!\tree\dept !T_A!\team!T_B!"
if "!T_D!"=="1" set "T_DIR=!T_DIR!\archive\2026"
if not exist "!T_DIR!" mkdir "!T_DIR!"
if "!T_R!"=="0" (
    copy /b "!G!\seed\small.bin" "!T_DIR!\blob%1.bin" >nul
    exit /b 0
)
set "T_KIND=log"
if "!T_K!"=="1" set "T_KIND=csv"
if "!T_K!"=="2" set "T_KIND=json"
if "!T_K!"=="3" set "T_KIND=code"
call :seed "!G!\seed\t.txt" !T_KIND! 300
call :grow "!T_DIR!\file%1.!T_KIND!.txt" "!G!\seed\t.txt" !G_EACH!
exit /b 0

rem  :seed FILE KIND LINES - writes LINES lines of random-looking text
:seed
if /i "%2"=="log" (
    (for /l %%N in (1,1,%3) do echo 2026-12-09 10:!random! INFO  [worker-!random!] GET /api/v1/items/!random!?page=%%N status=200 bytes=!random! time_ms=!random! user=u!random!) >"%~1"
) else if /i "%2"=="csv" (
    (for /l %%N in (1,1,%3) do echo %%N,customer_!random!,Ha Noi,!random!.!random!,2026-12-!random!,paid,!random!,VN!random!) >"%~1"
) else if /i "%2"=="json" (
    (for /l %%N in (1,1,%3) do echo {"id": %%N, "name": "item-!random!", "price": !random!, "stock": !random!, "tags": ["a!random!", "b"], "active": true},) >"%~1"
) else (
    (for /l %%N in (1,1,%3) do echo     int value_%%N = compute^(!random!, !random!^) + table[!random!]; // step %%N of !random!) >"%~1"
)
exit /b 0

rem  :grow FILE SEED KB - FILE = SEED repeated until it holds about KB kB
:grow
copy /b "%~2" "%~1" >nul
:grow_loop
call :file_kb "%~1" GR_KB
set /a GR_TWICE=GR_KB*2
if !GR_KB! GEQ %3 exit /b 0
if !GR_TWICE! LEQ %3 (
    copy /b "%~1"+"%~1" "%~1.tmp" >nul
) else (
    copy /b "%~1"+"%~2" "%~1.tmp" >nul
)
move /y "%~1.tmp" "%~1" >nul
goto grow_loop


rem ============================================================================
rem  Helpers
rem ============================================================================

rem  :now VAR - centiseconds since midnight
:now
for /f "tokens=1-4 delims=:.," %%a in ("%TIME: =0%") do (
    set /a "%1=(((1%%a-100)*60+(1%%b-100))*60+(1%%c-100))*100+(1%%d-100)"
)
exit /b 0

rem  :elapsed VAR START END - centiseconds between two :now values (min 1)
:elapsed
set /a "%1=%3-%2"
if !%1! LSS 0 set /a "%1+=8640000"
if !%1! LSS 1 set "%1=1"
exit /b 0

rem  :file_kb FILE VAR - size in kB (1000 bytes), any size
:file_kb
set "FK=0"
for %%F in ("%~1") do set "FK=%%~zF"
call :bytes_kb FK "!FK!"
set "%2=!FK!"
exit /b 0

rem  :bytes_kb VAR "BYTES" - BYTES / 1000 by dropping 3 digits (no 32-bit overflow)
:bytes_kb
set "BK=%~2"
if "!BK:~3!"=="" (
    set "%1=0"
) else (
    set "%1=!BK:~0,-3!"
)
exit /b 0

rem  :tree_size PATH KBVAR COUNTVAR - total size in kB and file count of a
rem  file or folder (hidden files included)
:tree_size
set "TS_KB=0"
set "TS_REM=0"
set "TS_N=0"
if exist "%~1\*" (
    for /f "delims=" %%F in ('dir /s /b /a-d "%~1" 2^>nul') do call :tree_add "%%F"
) else (
    call :tree_add "%~1"
)
set /a TS_KB+=TS_REM/1000
set "%2=!TS_KB!"
set "%3=!TS_N!"
exit /b 0

:tree_add
set "TA=0"
for %%F in ("%~1") do set "TA=%%~zF"
set /a TS_N+=1
if "!TA:~3!"=="" (
    set /a TS_REM+=TA
) else (
    set /a TS_KB+=!TA:~0,-3!
    set /a TS_REM+=1!TA:~-3!-1000
)
exit /b 0

rem  :fmt1 VAR VALUE DIV - VALUE/(DIV*10) with one decimal (DIV = 100: kB -> MB)
:fmt1
set /a "F_X=%2/%3"
set /a "F_I=F_X/10, F_F=F_X%%10"
set "%1=!F_I!.!F_F!"
exit /b 0

rem  :fmt2 VAR CS - centiseconds as seconds with two decimals
:fmt2
set /a "F_I=%2/100, F_F=%2%%100"
set "F_F=0!F_F!"
set "%1=!F_I!.!F_F:~-2!"
exit /b 0

rem  :mbps VAR KB CS - throughput in MB/s with one decimal: KB / CS = MB/s x 10
:mbps
set /a "M_X=%2/%3"
set /a "M_I=M_X/10, M_F=M_X%%10"
set "%1=!M_I!.!M_F!"
exit /b 0

rem  :saved VAR SRCKB ARCKB - space saved in percent with one decimal
rem  (negative when the archive is larger); scaled to stay within 32 bits
:saved
set "S_S=%2"
set "S_A=%3"
:saved_scale
if !S_A! GTR 2000000 (
    set /a "S_S/=10, S_A/=10"
    goto saved_scale
)
if !S_S! LSS 1 set "S_S=1"
set /a "S_X=1000-S_A*1000/S_S"
set "S_SIGN="
if !S_X! LSS 0 (
    set "S_SIGN=-"
    set /a "S_X=-S_X"
)
set /a "S_I=S_X/10, S_F=S_X%%10"
set "%1=!S_SIGN!!S_I!.!S_F!"
exit /b 0

rem  :strlen VAR "TEXT" - length of TEXT
:strlen
set "SL=%~2"
set "SL_N=0"
for %%P in (4096 2048 1024 512 256 128 64 32 16 8 4 2 1) do (
    if not "!SL:~%%P,1!"=="" (
        set /a SL_N+=%%P
        set "SL=!SL:~%%P!"
    )
)
if not "!SL!"=="" set /a SL_N+=1
set "%1=!SL_N!"
exit /b 0

rem  :blank - an empty line on the console, in the report and in the log
:blank
echo.
>>"!REPORT!" echo.
if "!LOG_ON!"=="1" >>"!LOG!" echo.
exit /b 0

rem  :outvar VAR - prints the value of VAR (safe for | and other symbols) on
rem  the console, in the report and in the log
:outvar
echo(!%1!
>>"!REPORT!" echo(!%1!
if "!LOG_ON!"=="1" >>"!LOG!" echo(!%1!
exit /b 0

rem  :outlog VAR - prints the value of VAR on the console and in the log
:outlog
echo(!%1!
if "!LOG_ON!"=="1" >>"!LOG!" echo(!%1!
exit /b 0

rem  :logvar VAR - writes the value of VAR to the log only
:logvar
>>"!LOG!" echo(!%1!
exit /b 0

rem  :logfile FILE - copies the output of an MiniWinrar command into the log,
rem  indented
:logfile
if not exist "%~1" exit /b 0
for /f "usebackq delims=" %%O in ("%~1") do >>"!LOG!" echo(        %%O
exit /b 0

rem  :finish CODE - writes the exit code to the log and restores the console
rem  code page
:finish
if "!LOG_ON!"=="1" >>"!LOG!" echo # exit code %1
if "!LOG_ON!"=="1" >>"!LOG!" echo.
if defined OLD_CP chcp !OLD_CP! >nul 2>&1
exit /b %1

rem ============================================================================
:help
echo bench_mwr.bat - benchmark of MiniWinrar.exe, written as a Markdown table
echo.
echo Usage: bench_mwr.bat [options]
echo.
echo   --exe PATH     MiniWinrar.exe to test (default: Bin\x64\Release\MiniWinrar.exe next to
echo                  this file, then MiniWinrar.exe next to this file, then PATH)
echo   --mb N         size of the generated data set in MB (default: 200)
echo   --comp "LIST"  compression modes (default: none + every mode in
echo                  "MiniWinrar version", e.g. "none deflate lzma")
echo   --runs N       runs per mode, the fastest is reported (default: 1)
echo   --data PATH    measure your own file or folder instead of generated data
echo   --work DIR     work folder, deleted at start (default: verify\bench)
echo   --report FILE  report file, overwritten (default: verify\bench-report.md)
echo   --log FILE     log file, each run appended (default: verify\bench-log.txt)
echo   --keep         keep the data, archives and restored files after a passing run
echo.
echo The key store and key are created in the work folder; your own keys
echo (%%APPDATA%%\MiniWinrar) are not touched.
echo.
echo Examples:
echo   bench_mwr.bat
echo   bench_mwr.bat --mb 1000 --runs 3
echo   bench_mwr.bat --exe Bin\Win32\Release\MiniWinrar.exe --comp "deflate lzma"
echo   bench_mwr.bat --exe Bin\x64\Release-zlib\MiniWinrar.exe   (build with MwrCompression=zlib)
echo   bench_mwr.bat --data D:\Photos --comp "none deflate"
echo.
echo Exit code: 0 all checks passed, 1 a check failed, 2 bad option or setup
exit /b 0
