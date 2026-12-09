# Testing and benchmarking with `bench_mwr.bat`

English · [Tiếng Việt](../vi/TESTING.md) · [Documentation index](../README.md)

`bench_mwr.bat` (repository root) runs `MiniWinrar.exe` through its own command line and writes a benchmark table. It is one file of plain cmd commands: no PowerShell, Python or `wmic`, so it runs from any `cmd.exe` and from old Windows PowerShell.

It does everything by itself:

1. Creates its own key store and key (`MiniWinrar keygen`) in the work folder and reads the Key ID from the output. Your keys in `%APPDATA%\MiniWinrar` are not touched.
2. Generates a data set (about `--mb` MB), or uses your file or folder given with `--data`.
3. For every compression mode: `encrypt`, `info`, `decrypt`, then compares every restored file with the original (`fc /b`) and the file counts.
4. Writes a Markdown table to the console and to the report file.

```bat
:: Build first (see README, Build), then:
bench_mwr.bat
```

From PowerShell: `.\bench_mwr.bat` (or `cmd /c ".\bench_mwr.bat --mb 500"`).

## Sample output

Default run (x64 Release, 200 MB requested, 86 s in total):

```text
# MiniWinrar benchmark

- Date: Wed 12/09/2026 23:05:42.49
- MiniWinrar: <repo>\Bin\x64\Release\MiniWinrar.exe
- CPU: <processor name> (<N> logical processors)
- OS: Microsoft Windows [Version <...>]
- Data: <repo>\verify\bench\data (generated: 50 % text, 30 % random bytes, 20 % folder tree of small files), 406 file(s), 202.8 MB
- Startup: MiniWinrar version takes 11 ms (average of 10 runs)
- Runs per mode: 1 (the fastest is reported). MB = 1,000,000 bytes; time includes reading and writing files

| Compression | Data MB | Archive MB | Saved % | Encrypt s | Encrypt MB/s | Decrypt s | Decrypt MB/s | Check |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| none | 202.8 | 202.9 | 0.0 | 0.52 | 390.1 | 0.66 | 307.3 | OK |
| deflate | 202.8 | 88.6 | 56.3 | 4.31 | 47.0 | 0.84 | 241.4 | OK |
| lzma | 202.8 | 62.0 | 69.4 | 27.59 | 7.3 | 0.65 | 312.0 | OK |

Result: all checks passed.
```

`Check` is `OK` when `encrypt`, `info` and `decrypt` exit with `0` and every restored file is byte-identical to the original. Otherwise it names the failure, for example `FAIL: decrypt exit 4` or `FAIL: 1 restored file(s) differ`.

## Options

Pass options on the command line, or change the `SETTINGS` block at the top of the file (options override it).

| Option | Setting | Default | Meaning |
| --- | --- | --- | --- |
| `--exe PATH` | `EXE` | `Bin\x64\Release\MiniWinrar.exe`, then `MiniWinrar.exe` next to the script, then `PATH` | The `MiniWinrar.exe` to measure |
| `--mb N` | `DATA_MB` | `200` | Size of the generated data set in MB (1 – 20000) |
| `--comp "LIST"` | `COMPRESSIONS` | `none` + the modes in `MiniWinrar version` | Compression modes, one table row each |
| `--runs N` | `RUNS` | `1` | Runs per mode; the fastest is reported |
| `--data PATH` | `DATA` | (generated) | Measure your own file or folder instead |
| `--work DIR` | `WORK` | `verify\bench` | Work folder; deleted and created again at every run |
| `--report FILE` | `REPORT` | `verify\bench-report.md` | Report file, overwritten |
| `--log FILE` | `LOG` | `verify\bench-log.txt` | Log file (text); each run is appended under a `# bench_mwr run: <date time>` header. It holds everything shown on screen and, for every `MiniWinrar` call, the exact command line (`$ "...\MiniWinrar.exe" encrypt "..." --key ... --out "..." --compression lzma`, with `set MWR_KEYSTORE=...`) followed by `->` exit code, time and the output of `MiniWinrar` (only the `Compression` line for `MiniWinrar info`), the `fc /b` result and `# exit code N` |
| `--keep` | `KEEP` | off | Keep the data, archives and restored files after a passing run (always kept after a failure) |

```bat
bench_mwr.bat --mb 1000 --runs 3                              :: 1 GB, fastest of 3 runs
bench_mwr.bat --exe Bin\Win32\Release\MiniWinrar.exe                 :: the x86 build
bench_mwr.bat --comp "deflate lzma"                           :: only two modes
bench_mwr.bat --data D:\Projects --comp "deflate lzma"        :: your own data
bench_mwr.bat --work verify\b-x86 --report verify\x86.md --exe Bin\Win32\Release\MiniWinrar.exe
bench_mwr.bat --help                                          :: all options
```

Exit code: `0` = every check passed, `1` = at least one mode failed, `2` = bad option or setup failure (for example `MiniWinrar.exe` not found). Use it in another script: `call bench_mwr.bat --mb 20` then `if errorlevel 1 ...`.

## Generated data

| Part | Share | Content |
| --- | ---: | --- |
| `text\` | 50 % | Four large files (log, CSV, JSON, C++-like code), each grown from 3,000 random lines by repetition |
| `random\` | 30 % | One incompressible file: text encrypted with `--compression none` (AES output looks random) |
| `tree\` | 20 % | Up to 400 small files in nested folders with spaces in their names, every 8th one random bytes; an empty file and an empty folder |

The data is generated with `%RANDOM%`, so it differs slightly between runs. Because the text repeats every few hundred KB, `lzma` (32 MiB dictionary) finds far more repetition in it than `deflate` (32 KiB window): compare the algorithms on real data with `--data`.

## Limits

- Time comes from `%TIME%`: resolution 10 ms, so very short runs are imprecise. Use more data or `--runs`.
- Peak memory and CPU time are not measured (plain cmd cannot read them).
- The work folder needs about 3 × the data size of free disk (data, one archive, one restored copy).
- Sizes come from `%~z` and are summed without 32-bit overflow; percentages and MB/s are computed with integers, one decimal.
- Accented file names in `--data` are compared correctly on Windows 10 and later (the script switches the console to UTF-8 and restores the previous code page at the end).

## Unit tests: `TestTask`

`TestTask.exe` (built next to `MiniWinrar.exe`) checks exit codes and output texts: one test is one row of the `kTests` table in `TestTask/TestTask.cpp`. `TestTask list` lists the tests, `TestTask <n>` runs one, `TestTask check <exit> <args...>` tries your own arguments.
