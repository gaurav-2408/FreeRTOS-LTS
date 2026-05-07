param(
    [string] $Target = "help",
    [double] $HorizonMs = 0,
    [string] $ScenarioDir = ""
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot

if ([string]::IsNullOrWhiteSpace($Root)) {
    $Root = (Get-Location).Path
}

function Invoke-Gcc {
    param(
        [string[]] $Arguments
    )

    & gcc @Arguments

    if ($LASTEXITCODE -ne 0) {
        throw "gcc failed with exit code $LASTEXITCODE"
    }
}

function Invoke-Program {
    param(
        [string] $Program,
        [string[]] $Arguments = @()
    )

    & $Program @Arguments

    if ($LASTEXITCODE -ne 0) {
        throw "$Program failed with exit code $LASTEXITCODE"
    }
}

function Enter-Directory {
    param(
        [string] $Path
    )

    if (-not (Test-Path -LiteralPath $Path)) {
        throw "Directory not found: $Path"
    }

    Push-Location -LiteralPath $Path
}

function Resolve-ScenarioDirectory {
    param(
        [string] $PreferredPath,
        [string] $DefaultPath
    )

    $candidate = $DefaultPath

    if (-not [string]::IsNullOrWhiteSpace($PreferredPath)) {
        if ([System.IO.Path]::IsPathRooted($PreferredPath)) {
            $candidate = $PreferredPath
        }
        else {
            $candidate = Join-Path $Root $PreferredPath
        }
    }

    return (Resolve-Path -LiteralPath $candidate -ErrorAction Stop).Path
}

function Run-Phase2 {
    $phase2 = Join-Path $Root "rts phase 2"

    Write-Host "== RTS Phase 2 =="
    Enter-Directory $phase2

    try {
        Invoke-Gcc @(
            "-Wall",
            "-Wextra",
            "-std=c99",
            "-o",
            "scheduler.exe",
            "main.c",
            "task.c",
            "edf.c",
            "rm.c",
            "queue.c",
            "actual.c",
            "parameters.c"
        )

        & ".\scheduler.exe" "input.txt"
        $schedulerExitCode = $LASTEXITCODE

        if ($schedulerExitCode -ne 0) {
            if (Test-Path -LiteralPath "metrics.txt") {
                Write-Warning "Phase 2 scheduler returned exit code $schedulerExitCode after producing metrics.txt."
            }
            else {
                throw ".\scheduler.exe failed with exit code $schedulerExitCode"
            }
        }

        Write-Host "Phase 2 metrics written to: $phase2\metrics.txt"
    }
    finally {
        Pop-Location
    }
}

function Run-Phase3PartA {
    $partA = Join-Path $Root "rts phase 3\PartA_Normal_ADT_ccEDF"
    $scenarioPath = Resolve-ScenarioDirectory -PreferredPath $ScenarioDir -DefaultPath $partA

    Write-Host "== RTS Phase 3 Part A: Normal ADT ccEDF =="
    Enter-Directory $partA

    try {
        Invoke-Gcc @(
            "-Wall",
            "-Wextra",
            "-std=c99",
            "-o",
            "ccedf_adt.exe",
            "main.c",
            "ccedf_adt.c"
        )

        Enter-Directory $scenarioPath

        try {
            cmd /c "del /f /q ccedf_report.txt 2>nul"
            Start-Sleep -Milliseconds 200
            Invoke-Program "$partA\ccedf_adt.exe" @(
                "input.txt",
                "actual.txt",
                "ccedf_report.txt",
                "$HorizonMs"
            )
            Write-Host "Part A report written to: $scenarioPath\ccedf_report.txt"
        }
        finally {
            Pop-Location
        }
    }
    finally {
        Pop-Location
    }
}

function Run-Phase3PartB {
    $partB = Join-Path $Root "rts phase 3\PartB_FreeRTOS_ccEDF"
    $partA = Join-Path $Root "rts phase 3\PartA_Normal_ADT_ccEDF"
    $kernel = Join-Path $Root "FreeRTOS\FreeRTOS-Kernel"
    $scenarioPath = Resolve-ScenarioDirectory -PreferredPath $ScenarioDir -DefaultPath $partB

    Write-Host "== RTS Phase 3 Part B: FreeRTOS ccEDF =="
    Enter-Directory $partB

    try {
        Invoke-Gcc @(
            "-std=gnu99",
            "-Wall",
            "-Wextra",
            "-I.",
            "-I$partA",
            "-I$kernel\include",
            "-I$kernel\portable\MSVC-MingW",
            "-o",
            "ccedf_demo.exe",
            "main.c",
            "ccedf_freertos.c",
            "$partA\ccedf_adt.c",
            "$kernel\croutine.c",
            "$kernel\event_groups.c",
            "$kernel\list.c",
            "$kernel\queue.c",
            "$kernel\stream_buffer.c",
            "$kernel\tasks.c",
            "$kernel\timers.c",
            "$kernel\portable\MemMang\heap_4.c",
            "$kernel\portable\MSVC-MingW\port.c",
            "-lwinmm",
            "-lkernel32",
            "-luser32",
            "-lgdi32",
            "-lwinspool",
            "-lshell32",
            "-lole32",
            "-loleaut32",
            "-luuid",
            "-lcomdlg32",
            "-ladvapi32"
        )

        Enter-Directory $scenarioPath

        try {
            cmd /c "del /f /q ccedf_report.txt 2>nul"
            Start-Sleep -Milliseconds 200
            Invoke-Program "$partB\ccedf_demo.exe" @(
                "$HorizonMs"
            )
            Write-Host "Part B report written to: $scenarioPath\ccedf_report.txt"
        }
        finally {
            Pop-Location
        }
    }
    finally {
        Pop-Location
    }
}

function Show-Usage {
    Write-Host "Usage:"
    Write-Host "  .\run_rts.ps1 phase2"
    Write-Host "  .\run_rts.ps1 phase3-parta [-HorizonMs 0] [-ScenarioDir '.\rts phase 3\Question5_Hyperperiod']"
    Write-Host "  .\run_rts.ps1 phase3-partb [-HorizonMs 0] [-ScenarioDir '.\rts phase 3\Question5_Hyperperiod']"
    Write-Host "  .\run_rts.ps1 all [-HorizonMs 0]"
    Write-Host ""
    Write-Host "Use HorizonMs 0 to simulate through the task-set hyperperiod."
    Write-Host "If ScenarioDir is omitted, the built-in Part A or Part B sample folder is used."
    Write-Host ""
    Write-Host "Aliases:"
    Write-Host "  parta, phase3-a, phase3-parta"
    Write-Host "  partb, phase3-b, phase3-partb"
}

switch ($Target.ToLowerInvariant()) {
    "phase2" {
        Run-Phase2
    }
    "parta" {
        Run-Phase3PartA
    }
    "phase3-a" {
        Run-Phase3PartA
    }
    "phase3-parta" {
        Run-Phase3PartA
    }
    "partb" {
        Run-Phase3PartB
    }
    "phase3-b" {
        Run-Phase3PartB
    }
    "phase3-partb" {
        Run-Phase3PartB
    }
    "all" {
        Run-Phase2
        Run-Phase3PartA
        Run-Phase3PartB
    }
    default {
        Show-Usage
    }
}
