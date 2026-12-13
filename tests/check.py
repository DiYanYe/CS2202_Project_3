"""C 同学的对照脚本。编译器本身完全用 C 实现。"""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"
COMPILER = ROOT / "minicc"


def run(work, *argv):
    proc = subprocess.run(argv, cwd=work, capture_output=True, text=True, timeout=10)
    if proc.returncode:
        raise RuntimeError(f"{argv[0]} failed: {proc.stderr or proc.stdout}")
    return proc.stdout


def gcc_result(work, src):
    # 只把待测程序的 main 改名。包装器保留自己的 main，打印完整的 long。
    run(work, "gcc", "-fwrapv", "-Dmain=minic_main", "-c", src, "-o", "test.o")
    run(work, "gcc", TESTS / "harness.c", "test.o", "-o", "ref")
    return int(run(work, "./ref"))


def read_rax(output):
    if "Status 'HLT'" not in output or "Changes to registers:" not in output:
        raise RuntimeError("yis did not halt normally:\n" + output)
    # yis 只列出发生变化的寄存器。正常停机且没列出 %rax 时结果为零。
    line = next((s for s in output.splitlines() if s.startswith("%rax:")), None)
    if line is None:
        return 0
    value = int(line.split()[-1], 16)
    return value - (1 << 64) if value >= (1 << 63) else value


def check(src):
    with tempfile.TemporaryDirectory() as work:
        run(work, COMPILER, "-O0", src, "-o", "test.ys")
        run(work, "yas", "test.ys")
        actual = read_rax(run(work, "yis", "test.yo"))
        expected = gcc_result(work, src)
        if actual != expected:
            raise RuntimeError(f"yis={actual}, GCC={expected}")
        pipeline = run(work, "psim", "-v", "1", "-t", "test.yo")
        if "ISA Check Succeeds" not in pipeline or "Status = HLT" not in pipeline:
            raise RuntimeError("psim check failed:\n" + pipeline)
        summary = re.search(r"CPI:.*", pipeline)
        if not summary:
            raise RuntimeError("missing psim cycle count")
        print(f"PASS {src.name}: yis={actual}, GCC={expected}, {summary[0]}")


def invalid_cases():
    bad = [
        ("return 3 + ;", "expected a number"),
        ("return 3", "expected ';'"),
        ("return missing;", "unknown or uninitialized"),
        ("long a = 1; long a = 2; return a;", "duplicate declaration"),
        ("long a = a; return a;", "unknown or uninitialized"),
        ("return 9223372036854775808L;", "integer too large"),
    ]
    with tempfile.TemporaryDirectory() as work:
        src = Path(work) / "bad.c"
        for statement, message in bad:
            src.write_text("long main() { " + statement + " }\n")
            p = subprocess.run([COMPILER, "-O0", src, "-o", "bad.ys"], cwd=work,
                               capture_output=True, text=True, timeout=10)
            if p.returncode != 1 or message not in p.stderr or (Path(work) / "bad.ys").exists():
                raise SystemExit(f"FAIL {statement}: {p.stderr}")
    print(f"PASS {len(bad)} invalid programs rejected")


if __name__ == "__main__":
    invalid_cases()
    missing = [t for t in ("gcc", "yas", "yis", "psim") if not shutil.which(t)]
    if missing:
        raise SystemExit("Missing tools on PATH: " + ", ".join(missing))
    for src in sorted(TESTS.glob("*.c")):
        if src.name == "harness.c":
            continue
        try:
            check(src)
        except (RuntimeError, ValueError, OSError, subprocess.TimeoutExpired) as error:
            raise SystemExit(f"FAIL {src.name}: {error}") from error
