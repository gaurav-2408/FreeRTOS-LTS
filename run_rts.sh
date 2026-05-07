#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TARGET="${1:-help}"
TARGET_LOWER="${TARGET,,}"
HORIZON_MS="${2:-0}"
SCENARIO_DIR="${3:-}"
CC="${CC:-gcc}"

resolve_dir() {
    local candidate="$1"

    if [[ "$candidate" = /* ]]; then
        printf '%s\n' "$candidate"
    else
        printf '%s\n' "$ROOT/$candidate"
    fi
}

run_phase2() {
    local phase2="$ROOT/rts phase 2"

    echo "== RTS Phase 2 =="
    pushd "$phase2" >/dev/null

    "$CC" -Wall -Wextra -std=c99 -o scheduler.exe \
        main.c task.c edf.c rm.c queue.c actual.c parameters.c

    set +e
    ./scheduler.exe input.txt
    local scheduler_exit_code="$?"
    set -e

    if [[ "$scheduler_exit_code" -ne 0 ]]; then
        if [[ -f metrics.txt ]]; then
            echo "Warning: Phase 2 scheduler returned exit code $scheduler_exit_code after producing metrics.txt."
        else
            return "$scheduler_exit_code"
        fi
    fi

    echo "Phase 2 metrics written to: $phase2/metrics.txt"

    popd >/dev/null
}

run_phase3_parta() {
    local part_a="$ROOT/rts phase 3/PartA_Normal_ADT_ccEDF"
    local scenario_dir="$part_a"

    if [[ -n "$SCENARIO_DIR" ]]; then
        scenario_dir="$(resolve_dir "$SCENARIO_DIR")"
    fi

    echo "== RTS Phase 3 Part A: Normal ADT ccEDF =="
    pushd "$part_a" >/dev/null

    "$CC" -Wall -Wextra -std=c99 -o ccedf_adt.exe main.c ccedf_adt.c
    pushd "$scenario_dir" >/dev/null
    rm -f ccedf_report.txt
    sleep 0.2
    "$part_a/ccedf_adt.exe" input.txt actual.txt ccedf_report.txt "$HORIZON_MS"
    echo "Part A report written to: $scenario_dir/ccedf_report.txt"
    popd >/dev/null

    popd >/dev/null
}

run_phase3_partb() {
    local part_b="$ROOT/rts phase 3/PartB_FreeRTOS_ccEDF"
    local part_a="$ROOT/rts phase 3/PartA_Normal_ADT_ccEDF"
    local kernel="$ROOT/FreeRTOS/FreeRTOS-Kernel"
    local output="ccedf_demo"
    local scenario_dir="$part_b"

    if [[ -n "$SCENARIO_DIR" ]]; then
        scenario_dir="$(resolve_dir "$SCENARIO_DIR")"
    fi

    echo "== RTS Phase 3 Part B: FreeRTOS ccEDF =="
    pushd "$part_b" >/dev/null

    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            output="ccedf_demo.exe"
            "$CC" -std=gnu99 -Wall -Wextra \
                -I. \
                -I"$part_a" \
                -I"$kernel/include" \
                -I"$kernel/portable/MSVC-MingW" \
                -o "$output" \
                main.c \
                ccedf_freertos.c \
                "$part_a/ccedf_adt.c" \
                "$kernel/croutine.c" \
                "$kernel/event_groups.c" \
                "$kernel/list.c" \
                "$kernel/queue.c" \
                "$kernel/stream_buffer.c" \
                "$kernel/tasks.c" \
                "$kernel/timers.c" \
                "$kernel/portable/MemMang/heap_4.c" \
                "$kernel/portable/MSVC-MingW/port.c" \
                -lwinmm -lkernel32 -luser32 -lgdi32 -lwinspool -lshell32 \
                -lole32 -loleaut32 -luuid -lcomdlg32 -ladvapi32
            ;;
        *)
            "$CC" -std=gnu99 -Wall -Wextra \
                -I. \
                -I"$part_a" \
                -I"$kernel/include" \
                -I"$kernel/portable/ThirdParty/GCC/Posix" \
                -I"$kernel/portable/ThirdParty/GCC/Posix/utils" \
                -o "$output" \
                main.c \
                ccedf_freertos.c \
                "$part_a/ccedf_adt.c" \
                "$kernel/croutine.c" \
                "$kernel/event_groups.c" \
                "$kernel/list.c" \
                "$kernel/queue.c" \
                "$kernel/stream_buffer.c" \
                "$kernel/tasks.c" \
                "$kernel/timers.c" \
                "$kernel/portable/MemMang/heap_4.c" \
                "$kernel/portable/ThirdParty/GCC/Posix/port.c" \
                "$kernel/portable/ThirdParty/GCC/Posix/utils/wait_for_event.c" \
                -pthread
            ;;
    esac

    pushd "$scenario_dir" >/dev/null
    rm -f ccedf_report.txt
    sleep 0.2
    "$part_b/$output" "$HORIZON_MS"
    echo "Part B report written to: $scenario_dir/ccedf_report.txt"
    popd >/dev/null

    popd >/dev/null
}

show_usage() {
    cat <<USAGE
Usage:
  ./run_rts.sh phase2
  ./run_rts.sh phase3-parta [horizon_ms, 0=hyperperiod] [scenario_dir]
  ./run_rts.sh phase3-partb [horizon_ms, 0=hyperperiod] [scenario_dir]
  ./run_rts.sh all [horizon_ms, 0=hyperperiod]

Aliases:
  parta, phase3-a, phase3-parta
  partb, phase3-b, phase3-partb
USAGE
}

case "$TARGET_LOWER" in
    phase2)
        run_phase2
        ;;
    parta|phase3-a|phase3-parta)
        run_phase3_parta
        ;;
    partb|phase3-b|phase3-partb)
        run_phase3_partb
        ;;
    all)
        run_phase2
        run_phase3_parta
        run_phase3_partb
        ;;
    *)
        show_usage
        ;;
esac
