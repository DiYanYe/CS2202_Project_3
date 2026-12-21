"""Decode the object file and apply YIS changes before checking PIPE."""
import json
import re

from support import Failure, LIMIT, invoke

STACK = 0x2000
SAVED = ("%rbp", "%rbx", "%r12", "%r13", "%r14")


def layout(yo, objects):
    labels = {}
    initial = {}
    for line in yo.splitlines():
        left, _, source = line.partition("|")
        if not left.strip():
            continue
        row = re.fullmatch(r"\s*(0x[\da-fA-F]+):\s*([\da-fA-F]*)\s*", left)
        if not row or len(row[2]) % 2:
            raise Failure("object", "无效 .yo 行 " + line)
        address = int(row[1], 16)
        label = re.match(r"\s*G(\w+)\s*:", source)
        if label:
            if label[1] in labels:
                raise Failure("object", "重复全局标签 G" + label[1])
            labels[label[1]] = address
        for offset, byte in enumerate(bytes.fromhex(row[2])):
            initial[address + offset] = byte
    for name, size in objects.items():
        if name not in labels:
            raise Failure("object", "缺少全局标签 G" + name)
        start = labels[name]
        end = start + 8 * (size or 1)
        if start % 8 or end > STACK or any(i not in initial for i in range(start, end)):
            raise Failure("object", "全局数据地址或初值异常 " + name)
    return labels, initial


def changes(section, key):
    result = {}
    for line in section.strip().splitlines():
        row = re.fullmatch(rf"({key}):\s+0x[0-9a-fA-F]+\s+(0x[0-9a-fA-F]+)\s*", line)
        if not row:
            raise Failure("yis_output", "无法解析变化记录 " + line)
        value = int(row[2], 16)
        result[row[1]] = value - (1 << 64) if value >= 1 << 63 else value
    return result


def restore(yo, output, objects, limit=LIMIT):
    status = re.search(r"Stopped in (\d+) steps .*?Status '(\w+)'", output)
    if not status or status[2] != "HLT":
        if status and status[2] == "AOK" and int(status[1]) >= limit:
            raise Failure("limit", "yis 达到指令上限")
        raise Failure("yis_status", "yis 未正常停机")
    _, head, body = output.partition("Changes to registers:")
    registers, sep, memory = body.partition("Changes to memory:")
    if not head or not sep:
        raise Failure("yis_output", "缺少变化记录")
    regs = changes(registers, r"%r\w+")
    for reg in ("%rsp", *SAVED):
        target = STACK if reg == "%rsp" else 0
        if regs.get(reg, 0) != target:
            raise Failure("abi", f"{reg} 实际 {regs.get(reg, 0)} 预期 {target}")

    diff = {int(k, 16): v for k, v in changes(memory, "0x[0-9a-fA-F]+").items()}
    labels, initial = layout(yo, objects)

    def read_word(address):
        if address in diff:
            return diff[address]
        data = bytes(initial[address + i] for i in range(8))
        return int.from_bytes(data, "little", signed=True)

    data = {}
    for name, size in objects.items():
        start = labels[name]
        data[name] = (read_word(start) if size is None else
                      [read_word(start + i * 8) for i in range(size)])
    return {"return": regs.get("%rax", 0), "globals": data}


def check_pipe(output):
    status = re.search(r"^Status = (\w+)\s*$", output, re.M)
    if status and status[1] in ("AOK", "BUB"):
        raise Failure("limit", "psim 达到运行上限")
    if not status or status[1] != "HLT" or "ISA Check Succeeds" not in output.splitlines():
        raise Failure("psim_status", "流水线未停机或 ISA 检查失败")


def simulate(directory, objects, expected):
    invoke(directory, "yas", "output.ys")
    yo = (directory / "output.yo").read_text()
    result = restore(yo, invoke(directory, "yis", "output.yo", LIMIT), objects)
    (directory / "actual.json").write_text(json.dumps(result, indent=2) + "\n")
    pipe = invoke(directory, "psim", "-v", 1, "-t", "-l", LIMIT, "output.yo")
    check_pipe(pipe)
    if result != expected:
        raise Failure("mismatch", f"实际 {result} 预期 {expected}")
    return pipe
