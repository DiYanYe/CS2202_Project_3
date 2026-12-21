"""Run the MiniC differential suite, or independently check the tools."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import sys
import unittest

sys.dont_write_bytecode = True
import generate
import reference
from simulator import simulate
from support import Failure, MODES, ROOT, invoke, run_directory, tool

TESTS = ROOT / "tests"


def invalid_case(path, mode, directory):
    for existing in (False, True):
        case = directory / ("existing" if existing else "new")
        case.mkdir()
        output = case / "output.ys"
        sentinel = b"keep original output\n"
        if existing:
            output.write_bytes(sentinel)
        error = invoke(case, "minicc", mode, path, "-o", output.name, expect_error=True)
        if existing and (not output.is_file() or output.read_bytes() != sentinel):
            raise Failure("output", "原输出被覆盖")
        if not existing and output.exists():
            raise Failure("output", "失败后仍生成了输出")
        # Capacity errors are backend failures, without a particular source token.
        if path.name != "space_limit.c":
            location = re.escape(path.name) + r"\s*:\s*[1-9]\d*\s*:\s*[1-9]\d*\b[ \t:：-]*[^\s:：-]"
            if not re.search(location, error):
                raise Failure("diagnostic", "缺少文件名、行列或原因 " + error.strip())


def run_case(path, modes, directory, seed=None):
    """Yield one record per requested mode, including failed references."""
    directory.mkdir(parents=True, exist_ok=True)
    invalid = path.parent == TESTS / "invalid"
    manual = path.parent == TESTS / "order"
    failure = None
    try:
        source = path.read_text()
        saved = directory / path.name
        saved.write_text(source)
        if not invalid:
            objects = reference.declarations(source)
            if manual:
                expected = reference.manual(path.with_suffix(".json"), objects)
            else:
                expected = reference.expected(source, objects, directory / "gcc")
            (directory / "expected.json").write_text(json.dumps(expected, indent=2) + "\n")
    except (Failure, OSError, ValueError) as exc:
        failure = exc

    for mode in modes:
        case = directory / mode.lstrip("-")
        record = {"program": str(path), "seed": seed, "mode": mode, "status": "pass"}
        try:
            case.mkdir()
            if failure is not None:
                raise failure
            if invalid:
                invalid_case(saved, mode, case)
            else:
                invoke(case, "minicc", mode, saved, "-o", "output.ys")
                if not (case / "output.ys").is_file():
                    raise Failure("output", "未生成 output.ys")
                simulate(case, objects, expected)
        except (Failure, OSError, ValueError) as exc:
            record.update(status=getattr(exc, "status", "tool_error"), error=str(exc))
        yield record


def cases(args, directory):
    if args.case:
        yield args.case.resolve(), None
        return
    for group in ("valid", "invalid", "order"):
        for path in sorted((TESTS / group).glob("*.c")):
            yield path, None
    for seed in range(args.seed, args.seed + args.random):
        yield generate.save(directory / "random", seed), seed


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--random", type=int, default=100, help="number of generated programs")
    cli.add_argument("--seed", type=int, default=2202)
    cli.add_argument("--case", type=Path, help="single input instead of the suite")
    cli.add_argument("--mode", choices=MODES, help="e.g. --mode=--opt=mul")
    cli.add_argument("--self-test", action="store_true", help="does not require minicc")
    args = cli.parse_args()
    if args.self_test:
        suite = unittest.defaultTestLoader.discover(str(TESTS), pattern="test_tools.py")
        return int(not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful())
    if args.random < 0 or (args.case and not args.case.is_file()):
        cli.error("请指定非负随机用例数量和存在的输入文件")
    for name in ("minicc", "gcc", "yas", "yis", "psim"):
        tool(name)
    modes = [args.mode] if args.mode else MODES
    root = run_directory("tests")
    counts = Counter()
    with (root / "results.jsonl").open("w") as log:
        for path, seed in cases(args, root):
            folder = root / path.parent.name / path.stem
            for row in run_case(path, modes, folder, seed):
                print(json.dumps(row, ensure_ascii=False), file=log, flush=True)
                counts[row["status"]] += 1
                if row["status"] != "pass":
                    print(path.name, row["mode"], row["status"], row["error"], file=sys.stderr)
    print("用例 × 模式", sum(counts.values()), dict(counts))
    return int(not counts or set(counts) != {"pass"})


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (Failure, OSError) as error:
        sys.exit(str(error))
