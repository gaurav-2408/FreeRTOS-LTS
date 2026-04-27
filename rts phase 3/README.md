# RTS Phase 3: ccEDF

This phase contains the two ccEDF implementations requested from the lecture PDF:

- `PartA_Normal_ADT_ccEDF`: standalone ADT-based ccEDF simulator.
- `PartB_FreeRTOS_ccEDF`: FreeRTOS application-level ccEDF scheduler/demo.

Both parts use the same task input format:

```text
<number of tasks>
<phase> <period> <wcet> <relative deadline>
...
```

`actual.txt` stores one row per task with the actual computation time of each invocation at maximum frequency.

From the repository root, the helper runners support individual execution:

```sh
./run_rts.sh phase2
./run_rts.sh phase3-parta
./run_rts.sh phase3-partb
```

`run_rts.sh` uses the FreeRTOS POSIX port on WSL/Linux and the MSVC-MingW port on Windows Git Bash/MSYS.

On Windows PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase2
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-parta
powershell -ExecutionPolicy Bypass -File .\run_rts.ps1 phase3-partb
```
