"""Shared process handling and run records. Compatible with Python 3.8."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MODES = ("-O0", "--opt=mul", "--opt=loop", "--opt=cmov", "-O1")
LIMIT = 1_000_000


class Failure(Exception):
    def __init__(self, status, message):
        super().__init__(message)
        self.status = status


def run_directory(prefix):
    base = Path(os.environ.get("MINIC_ARTIFACTS", ROOT / "artifacts")).resolve()
    base.mkdir(parents=True, exist_ok=True)
    path = Path(tempfile.mkdtemp(prefix=prefix + "-", dir=base))
    print("运行记录", path, flush=True)
    return path


def tool(name):
    if name == "minicc":
        path = ROOT / name
    else:
        found = shutil.which(name)
        if found:
            return str(Path(found).absolute())
        folder = "pipe" if name == "psim" else "misc"
        path = ROOT / "archlab-handout" / "sim" / folder / name
    if not path.is_file() or not os.access(path, os.X_OK):
        raise Failure("tool_error", "缺少可执行文件 " + str(path))
    return str(path)


def invoke(cwd, name, *args, expect_error=False, timeout=10):
    executable = name if os.path.isabs(name) else tool(name)
    command = [executable, *map(str, args)]
    name = Path(name).name
    with (cwd / "commands.jsonl").open("a") as log:
        print(json.dumps(command), file=log)
    try:
        proc = subprocess.run(command, cwd=cwd, capture_output=True, timeout=timeout,
                              env=dict(os.environ, LC_ALL="C"))
    except subprocess.TimeoutExpired as exc:
        for suffix, data in ((".out", exc.stdout), (".err", exc.stderr)):
            with (cwd / (name + suffix)).open("ab") as log:
                log.write(data or b"")
        raise Failure("timeout", f"{name} 超过 {timeout} 秒") from exc
    for suffix, data in ((".out", proc.stdout), (".err", proc.stderr)):
        with (cwd / (name + suffix)).open("ab") as log:
            log.write(data)
    stderr = proc.stderr.decode(errors="replace")
    if proc.returncode < 0 or (proc.returncode != 0 and not expect_error):
        raise Failure(name + "_error", f"{name} 退出码 {proc.returncode} {stderr.strip()}")
    if expect_error:
        if not proc.returncode or not stderr.strip():
            raise Failure("diagnostic", "预期非零退出码及 stderr 诊断")
        return stderr
    return proc.stdout.decode(errors="replace")
