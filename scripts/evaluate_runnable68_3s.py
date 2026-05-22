#!/usr/bin/env python3
from __future__ import annotations

import argparse
import json
import math
import subprocess
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any


REPO_ROOT = Path(__file__).resolve().parents[1]
CATALOG_PATH = REPO_ROOT / "scripts" / "runnable68_benchmark_catalog.json"
TARGET_INPUT_PATH = REPO_ROOT / "target_input.txt"
BUILD_DIR = REPO_ROOT / "build"
SUMMARY_PATH = REPO_ROOT / "output" / "coverage_run_summary.txt"
INSTRUMENTATION_PATH = REPO_ROOT / "output" / "instrumentation_result.txt"
OVERRIDES_PATH = Path(
    "/home/wuyunxiang/project_memory/cover-allocate-select/theoretical_coverability_overrides.json"
)
DEFAULT_RESULT_DIR = "baseline"
RESULT_MD_NAME = "runnable68_3s_evaluation.md"
RESULT_JSON_NAME = "runnable68_3s_evaluation.json"
RESULT_STATE_NAME = "runnable68_3s_evaluation.state.json"


@dataclass
class BenchmarkEntry:
    benchmark: str
    category: str
    params: int
    function: str
    source: str


@dataclass
class BenchmarkResult:
    benchmark: str
    category: str
    params: int
    function: str
    source: str
    status: str
    covered: int | None
    theoretical: int | None
    total: int | None
    coverage_percent: float | None
    actual_business_execution_seconds: float | None
    max_core_execution_seconds: float | None
    ceiling_target_ratio: float | None
    ceiling_measurement_attempts: int | None
    ceiling_measurement_covered: int | None
    ceiling_replay_attempts: int | None
    error: str | None = None


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Evaluate the current runnable68 benchmark set with a 3s ceiling measurement."
    )
    parser.add_argument(
        "--catalog",
        type=Path,
        default=CATALOG_PATH,
        help="Path to the runnable68 benchmark catalog JSON.",
    )
    parser.add_argument(
        "--theoretical-overrides",
        type=Path,
        default=OVERRIDES_PATH,
        help="Path to theoretical coverability overrides JSON.",
    )
    parser.add_argument(
        "--result-dir",
        type=str,
        default=DEFAULT_RESULT_DIR,
        help="Relative directory under output/ used to store the evaluation results.",
    )
    parser.add_argument(
        "--time-limit-seconds",
        type=float,
        default=3.0,
        help="Per-benchmark ceiling measurement budget in seconds.",
    )
    parser.add_argument(
        "--base-seed",
        type=int,
        default=42,
        help="Base seed passed to the binary.",
    )
    parser.add_argument(
        "--process-count",
        type=int,
        default=None,
        help="Optional process-count override. Default keeps the binary default.",
    )
    parser.add_argument(
        "--jobs",
        type=int,
        default=4,
        help="Parallel build jobs for cmake --build.",
    )
    parser.add_argument(
        "--benchmarks",
        type=str,
        default="",
        help="Optional comma-separated benchmark subset for smoke runs.",
    )
    parser.add_argument(
        "--ceiling-replay-attempts",
        type=int,
        default=3,
        help="Maximum attempts for the second-phase ceiling replay run.",
    )
    parser.add_argument(
        "--ceiling-measurement-attempts",
        type=int,
        default=3,
        help="Maximum attempts for the full [3s ceiling measurement + replay] pair.",
    )
    parser.add_argument(
        "--fresh",
        action="store_true",
        help="Ignore any existing state file and start from scratch.",
    )
    return parser.parse_args()


def atomic_write_text(path: Path, content: str) -> None:
    temp_path = path.with_name(path.name + ".tmp")
    temp_path.write_text(content, encoding="utf-8")
    temp_path.replace(path)


def atomic_write_json(path: Path, payload: Any) -> None:
    atomic_write_text(path, json.dumps(payload, indent=2, ensure_ascii=False))


def load_catalog(catalog_path: Path) -> list[BenchmarkEntry]:
    raw_entries = json.loads(catalog_path.read_text(encoding="utf-8"))
    return [
        BenchmarkEntry(
            benchmark=str(entry["benchmark"]),
            category=str(entry["category"]),
            params=int(entry["params"]),
            function=str(entry["function"]),
            source=str(entry["source"]),
        )
        for entry in raw_entries
    ]


def load_overrides(path: Path) -> dict[str, dict[str, object]]:
    return json.loads(path.read_text(encoding="utf-8"))


def parse_summary(summary_path: Path) -> dict[str, str]:
    data: dict[str, str] = {}
    for raw_line in summary_path.read_text(encoding="utf-8").splitlines():
        if "=" not in raw_line:
            continue
        key, value = raw_line.split("=", 1)
        data[key.strip()] = value.strip()
    return data


def parse_instrumentation_total(instrumentation_path: Path) -> int:
    first_line = instrumentation_path.read_text(encoding="utf-8").splitlines()[0].strip()
    parts = first_line.split()
    if len(parts) < 2:
        raise ValueError(f"unexpected instrumentation header: {first_line!r}")
    return int(parts[1])


def compute_theoretical_total(
    benchmark: str,
    total_count: int,
    overrides: dict[str, dict[str, object]],
) -> int:
    override = overrides.get(benchmark)
    if not override:
        return total_count
    excluded_target_ids = override.get("exclude_target_ids", [])
    if not isinstance(excluded_target_ids, list):
        return total_count
    return total_count - len(excluded_target_ids)


def run_command(command: list[str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=cwd,
        text=True,
        capture_output=True,
        check=False,
    )


def write_target_input(source: str, function: str) -> None:
    TARGET_INPUT_PATH.write_text(f"{source}\n{function}\n", encoding="utf-8")


def should_include_benchmark(entry: BenchmarkEntry, requested_subset: set[str]) -> bool:
    return not requested_subset or entry.benchmark in requested_subset


def resolve_result_paths(result_dir_argument: str) -> dict[str, Path]:
    result_dir = Path(result_dir_argument)
    if result_dir.is_absolute():
        raise RuntimeError("--result-dir must be a relative path under output/")
    if any(part == ".." for part in result_dir.parts):
        raise RuntimeError("--result-dir must not contain '..'")

    output_directory = REPO_ROOT / "output" / result_dir
    output_directory.mkdir(parents=True, exist_ok=True)
    return {
        "directory": output_directory,
        "markdown": output_directory / RESULT_MD_NAME,
        "json": output_directory / RESULT_JSON_NAME,
        "state": output_directory / RESULT_STATE_NAME,
    }


def build_command(args: argparse.Namespace, target_ratio: float) -> list[str]:
    command = [
        str(BUILD_DIR / "bin" / "cover_allocate_select"),
        "--base-seed",
        str(args.base_seed),
        "--target-coverage-ratio",
        format(target_ratio, ".17g"),
        "--time-limit-seconds",
        format(args.time_limit_seconds, ".17g"),
    ]
    if args.process_count is not None:
        command.extend(["--process-count", str(args.process_count)])
    return command


def parse_run_outputs() -> tuple[dict[str, str], int]:
    summary = parse_summary(SUMMARY_PATH)
    total_count = parse_instrumentation_total(INSTRUMENTATION_PATH)
    return summary, total_count


def compute_target_ratio_for_ceiling(covered_count: int, total_count: int) -> float:
    if total_count <= 0 or covered_count <= 0:
        return 0.0
    if covered_count >= total_count:
        return 1.0
    exact_ratio = covered_count / total_count
    below_ratio = math.nextafter(exact_ratio, 0.0)
    if below_ratio <= 0.0:
        return exact_ratio
    return below_ratio


def configure_and_build(args: argparse.Namespace) -> tuple[bool, str]:
    configure = run_command(
        ["cmake", "-S", str(REPO_ROOT), "-B", str(BUILD_DIR)],
        cwd=REPO_ROOT,
    )
    if configure.returncode != 0:
        return False, configure.stderr.strip() or configure.stdout.strip()

    build = run_command(
        ["cmake", "--build", str(BUILD_DIR), "-j", str(args.jobs)],
        cwd=REPO_ROOT,
    )
    if build.returncode != 0:
        return False, build.stderr.strip() or build.stdout.strip()
    return True, ""


def make_failure_result(
    entry: BenchmarkEntry,
    status: str,
    error: str,
    covered: int | None = None,
    theoretical: int | None = None,
    total: int | None = None,
    coverage_percent: float | None = None,
    ceiling_target_ratio: float | None = None,
    ceiling_measurement_attempts: int | None = None,
    ceiling_measurement_covered: int | None = None,
    ceiling_replay_attempts: int | None = None,
) -> BenchmarkResult:
    return BenchmarkResult(
        benchmark=entry.benchmark,
        category=entry.category,
        params=entry.params,
        function=entry.function,
        source=entry.source,
        status=status,
        covered=covered,
        theoretical=theoretical,
        total=total,
        coverage_percent=coverage_percent,
        actual_business_execution_seconds=None,
        max_core_execution_seconds=None,
        ceiling_target_ratio=ceiling_target_ratio,
        ceiling_measurement_attempts=ceiling_measurement_attempts,
        ceiling_measurement_covered=ceiling_measurement_covered,
        ceiling_replay_attempts=ceiling_replay_attempts,
        error=error,
    )


def run_benchmark(
    entry: BenchmarkEntry,
    args: argparse.Namespace,
    overrides: dict[str, dict[str, object]],
) -> BenchmarkResult:
    source_path = Path(entry.source)
    if not source_path.exists():
        return make_failure_result(
            entry,
            "missing_source",
            f"source path not found: {entry.source}",
        )

    write_target_input(entry.source, entry.function)
    build_ok, build_error = configure_and_build(args)
    if not build_ok:
        return make_failure_result(entry, "build_failed", build_error)

    last_failure: BenchmarkResult | None = None
    for measurement_attempt in range(1, args.ceiling_measurement_attempts + 1):
        ceiling_run = run_command(build_command(args, 1.0), cwd=REPO_ROOT)
        if ceiling_run.returncode != 0:
            last_failure = make_failure_result(
                entry,
                "ceiling_run_failed",
                ceiling_run.stderr.strip() or ceiling_run.stdout.strip(),
                ceiling_measurement_attempts=measurement_attempt,
            )
            continue

        ceiling_summary, total_count = parse_run_outputs()
        theoretical_count = compute_theoretical_total(entry.benchmark, total_count, overrides)
        covered_count = int(ceiling_summary["covered_all_count"])
        coverage_percent = (
            0.0
            if theoretical_count <= 0
            else covered_count / theoretical_count * 100.0
        )
        target_ratio = compute_target_ratio_for_ceiling(covered_count, total_count)

        replay_summary: dict[str, str] | None = None
        replay_attempt = 0
        for replay_attempt in range(1, args.ceiling_replay_attempts + 1):
            replay_run = run_command(build_command(args, target_ratio), cwd=REPO_ROOT)
            if replay_run.returncode != 0:
                continue
            replay_summary, _ = parse_run_outputs()
            replay_covered = int(replay_summary["covered_all_count"])
            if replay_covered >= covered_count:
                break
            replay_summary = None

        if replay_summary is not None:
            return BenchmarkResult(
                benchmark=entry.benchmark,
                category=entry.category,
                params=entry.params,
                function=entry.function,
                source=entry.source,
                status="ok",
                covered=covered_count,
                theoretical=theoretical_count,
                total=total_count,
                coverage_percent=coverage_percent,
                actual_business_execution_seconds=float(
                    replay_summary["actual_business_execution_seconds"]
                ),
                max_core_execution_seconds=float(
                    replay_summary["max_core_execution_seconds"]
                ),
                ceiling_target_ratio=target_ratio,
                ceiling_measurement_attempts=measurement_attempt,
                ceiling_measurement_covered=covered_count,
                ceiling_replay_attempts=replay_attempt,
            )

        last_failure = make_failure_result(
            entry,
            "ceiling_replay_failed",
            "failed to replay the measured 3s coverage ceiling within the retry budget",
            covered=covered_count,
            theoretical=theoretical_count,
            total=total_count,
            coverage_percent=coverage_percent,
            ceiling_target_ratio=target_ratio,
            ceiling_measurement_attempts=measurement_attempt,
            ceiling_measurement_covered=covered_count,
            ceiling_replay_attempts=replay_attempt,
        )

    assert last_failure is not None
    return last_failure


def format_optional_float(value: float | None, digits: int = 6) -> str:
    if value is None:
        return "N/A"
    return f"{value:.{digits}f}"


def format_optional_percent(value: float | None) -> str:
    if value is None:
        return "N/A"
    return f"{value:.2f}%"


def format_optional_ratio(result: BenchmarkResult) -> str:
    if result.covered is None or result.theoretical is None or result.total is None:
        return "N/A"
    return f"{result.covered}/{result.theoretical}/{result.total}"


def render_markdown(
    results: list[BenchmarkResult],
    benchmark_catalog_size: int,
    requested_subset: set[str],
    result_dir: str,
) -> str:
    evaluated_count = len(results)
    ok_count = sum(1 for result in results if result.status == "ok")
    failed_count = evaluated_count - ok_count
    title_scope = "subset evaluation" if requested_subset else "runnable68 evaluation"
    lines = [
        "# Runnable68 3s Evaluation",
        "",
        f"- Scope: current-environment {title_scope}",
        f"- Result directory: output/{result_dir}",
        f"- Benchmark catalog size: {benchmark_catalog_size}",
        f"- Evaluated benchmark count: {evaluated_count}",
        f"- Successful benchmark count: {ok_count}",
        f"- Failed benchmark count: {failed_count}",
        "- Coverage format: covered/theoretical/total",
        "- Coverage percent is computed against theoretical coverability count.",
        "- `covered/theoretical/total` comes from the first 3s ceiling-measurement run.",
        "- `actual_business_execution_seconds` and `max_core_execution_seconds` come from the second replay run that targets the measured ceiling.",
    ]

    lines.extend(
        [
            "",
            "## Results",
            "",
            "| Benchmark | Category | Params | Coverage | Covered/Theoretical/Total | actual_business_execution_seconds | max_core_execution_seconds | Measurement Attempts | Replay Attempts | Function | Source | Status |",
            "|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---|",
        ]
    )

    for result in results:
        lines.append(
            "| "
            f"{result.benchmark} | "
            f"{result.category} | "
            f"{result.params} | "
            f"{format_optional_percent(result.coverage_percent)} | "
            f"{format_optional_ratio(result)} | "
            f"{format_optional_float(result.actual_business_execution_seconds)} | "
            f"{format_optional_float(result.max_core_execution_seconds)} | "
            f"{result.ceiling_measurement_attempts if result.ceiling_measurement_attempts is not None else 'N/A'} | "
            f"{result.ceiling_replay_attempts if result.ceiling_replay_attempts is not None else 'N/A'} | "
            f"{result.function} | "
            f"`{result.source}` | "
            f"{result.status} |"
        )

    failures = [result for result in results if result.status != "ok"]
    if failures:
        lines.extend(["", "## Failures", ""])
        for failure in failures:
            lines.append(
                f"- `{failure.benchmark}`: `{failure.status}`"
                + (f" - {failure.error}" if failure.error else "")
            )
    lines.append("")
    return "\n".join(lines)


def load_state(state_path: Path, args: argparse.Namespace) -> dict[str, Any]:
    if args.fresh or not state_path.exists():
        return {
            "schema_version": 3,
            "time_limit_seconds": args.time_limit_seconds,
            "base_seed": args.base_seed,
            "process_count": args.process_count,
            "result_dir": args.result_dir,
            "requested_subset": sorted(
                benchmark.strip()
                for benchmark in args.benchmarks.split(",")
                if benchmark.strip()
            ),
            "results": [],
        }
    payload = json.loads(state_path.read_text(encoding="utf-8"))
    expected_subset = sorted(
        benchmark.strip()
        for benchmark in args.benchmarks.split(",")
        if benchmark.strip()
    )
    expected_signature = {
        "time_limit_seconds": args.time_limit_seconds,
        "base_seed": args.base_seed,
        "process_count": args.process_count,
        "result_dir": args.result_dir,
        "requested_subset": expected_subset,
    }
    actual_signature = {
        "time_limit_seconds": payload.get("time_limit_seconds"),
        "base_seed": payload.get("base_seed"),
        "process_count": payload.get("process_count"),
        "result_dir": payload.get("result_dir"),
        "requested_subset": payload.get("requested_subset", []),
    }
    if actual_signature != expected_signature:
        raise RuntimeError(
            "existing state file signature does not match current arguments; "
            "rerun with --fresh or use a different --result-dir"
        )
    return payload


def persist_outputs(
    result_paths: dict[str, Path],
    state_payload: dict[str, Any],
    results: list[BenchmarkResult],
    requested_subset: set[str],
    benchmark_catalog_size: int,
    result_dir: str,
) -> None:
    state_payload["results"] = [asdict(result) for result in results]
    state_payload["evaluated_count"] = len(results)
    state_payload["successful_count"] = sum(1 for result in results if result.status == "ok")
    state_payload["failed_count"] = len(results) - state_payload["successful_count"]
    state_payload["benchmark_catalog_size"] = benchmark_catalog_size
    atomic_write_json(result_paths["state"], state_payload)
    atomic_write_json(result_paths["json"], state_payload)
    atomic_write_text(
        result_paths["markdown"],
        render_markdown(
            results=results,
            benchmark_catalog_size=benchmark_catalog_size,
            requested_subset=requested_subset,
            result_dir=result_dir,
        ),
    )


def main() -> int:
    args = parse_args()
    result_paths = resolve_result_paths(args.result_dir)
    catalog_entries = load_catalog(args.catalog)
    benchmark_catalog_size = len(catalog_entries)
    overrides = load_overrides(args.theoretical_overrides)
    requested_subset = {
        benchmark.strip()
        for benchmark in args.benchmarks.split(",")
        if benchmark.strip()
    }

    state_path = result_paths["state"]
    state_payload = load_state(state_path, args)
    if args.fresh:
        persist_outputs(
            result_paths,
            state_payload,
            [],
            requested_subset,
            benchmark_catalog_size,
            args.result_dir,
        )

    existing_results = {
        result["benchmark"]: BenchmarkResult(**result)
        for result in state_payload.get("results", [])
        if result.get("status") == "ok"
    }
    ordered_results: list[BenchmarkResult] = []
    original_target_input = TARGET_INPUT_PATH.read_text(encoding="utf-8")
    try:
        for entry in catalog_entries:
            if not should_include_benchmark(entry, requested_subset):
                continue
            if entry.benchmark in existing_results:
                print(f"[evaluate] skip {entry.benchmark} (resume)", flush=True)
                ordered_results.append(existing_results[entry.benchmark])
                continue
            print(f"[evaluate] {entry.benchmark}", flush=True)
            result = run_benchmark(entry, args, overrides)
            ordered_results.append(result)
            persist_outputs(
                result_paths,
                state_payload,
                ordered_results,
                requested_subset,
                benchmark_catalog_size,
                args.result_dir,
            )
    finally:
        TARGET_INPUT_PATH.write_text(original_target_input, encoding="utf-8")

    persist_outputs(
        result_paths,
        state_payload,
        ordered_results,
        requested_subset,
        benchmark_catalog_size,
        args.result_dir,
    )
    print(f"[evaluate] wrote {result_paths['markdown']}")
    print(f"[evaluate] wrote {result_paths['json']}")
    print(f"[evaluate] wrote {result_paths['state']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
