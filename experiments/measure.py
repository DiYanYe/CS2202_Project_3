"""Measure validated benchmark runs after checking B's predictions."""
import argparse
import csv
from pathlib import Path
import re
import shutil
import sys

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE.parent / "tests"))
from run import run_case
from support import Failure, MODES, ROOT, run_directory, tool

FIELDS = ("program", "seed", "mode", "status", "predicted_saved_cycles",
          "cycles", "instructions", "cpi", "saved_cycles", "speedup")


def read_predictions(path, programs):
    if not path.is_file():
        raise Failure("prediction", f"尚未收到 B 的预测表 {path}，未开始测量")
    result = {}
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = csv.DictReader(stream)
        required = {"program", "mode", "predicted_saved_cycles", "reason"}
        if not required.issubset(rows.fieldnames or []):
            raise Failure("prediction", "预测表缺少列 " + str(sorted(required)))
        for i, row in enumerate(rows, 2):
            key = (row["program"], row["mode"])
            if key[0] not in programs or key[1] not in MODES[1:] or key in result:
                raise Failure("prediction", f"第 {i} 行程序或模式无效或重复 {key}")
            if not (row["reason"] or "").strip() or not re.fullmatch(
                    r"[+-]?\d+", row["predicted_saved_cycles"] or ""):
                raise Failure("prediction", f"第 {i} 行需要整数预测和依据")
            result[key] = int(row["predicted_saved_cycles"])
    missing = [(p, m) for p in programs for m in MODES if m.startswith("--opt=")
               and (p, m) not in result]
    if missing:
        raise Failure("prediction", f"缺少单项预测 {missing}")
    return result


def parse_cpi(output):
    lines = output.strip().splitlines()
    match = re.fullmatch(r"CPI:\s*(\d+) cycles/(\d+) instructions = (\d+\.\d+)",
                         lines[-1] if lines else "")
    if not match or not int(match[1]) or not int(match[2]):
        raise Failure("cpi", "缺少有效的末行 CPI 数据")
    return {"cycles": int(match[1]), "instructions": int(match[2]), "cpi": match[3]}


def compare(rows):
    base = next((r["cycles"] for r in rows if r["mode"] == "-O0" and r["status"] == "pass"), None)
    if base:
        for row in rows:
            if row["status"] == "pass":
                row["saved_cycles"] = base - row["cycles"]
                row["speedup"] = f'{base / row["cycles"]:.6f}'


def measure(program, predictions, directory):
    rows = []
    for result in run_case(ROOT / program, MODES, directory):
        mode = result["mode"]
        row = {"program": program, "mode": mode, "status": result["status"],
               "predicted_saved_cycles": predictions.get((program, mode), "")}
        if row["status"] == "pass":
            try:
                raw = directory / mode.lstrip("-") / "psim.out"
                row.update(parse_cpi(raw.read_text()))
            except (Failure, OSError, ValueError) as exc:
                row["status"] = "cpi"
                result["error"] = str(exc)
        if row["status"] != "pass":
            print(program, mode, result["error"], file=sys.stderr)
        rows.append(row)
    compare(rows)
    return rows


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--check", action="store_true", help="only validate predictions")
    args = cli.parse_args()
    programs = [str(p.relative_to(ROOT)) for p in sorted((HERE / "benchmarks").glob("*.c"))]
    if not programs:
        raise Failure("input", "找不到基准程序")
    source = HERE / "predictions.csv"
    predictions = read_predictions(source, programs)
    if args.check:
        return 0
    for name in ("minicc", "gcc", "yas", "yis", "psim"):
        tool(name)
    directory = run_directory("bench")
    shutil.copyfile(source, directory / "predictions.csv")
    failed = False
    saved = directory / "results.csv"
    with saved.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=FIELDS)
        writer.writeheader()
        for program in programs:
            rows = measure(program, predictions, directory / Path(program).stem)
            writer.writerows(rows)
            stream.flush()
            failed |= any(row["status"] != "pass" for row in rows)
    target = HERE / "results.csv"
    if target.exists():
        shutil.copyfile(target, directory / "previous.csv")
    shutil.copyfile(saved, target)
    print("测量结果", target)
    return int(failed)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failure, OSError, ValueError, csv.Error) as exc:
        sys.exit(str(exc))
