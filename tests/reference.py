"""GCC oracle for the common subset of C and MiniC."""
import json
import re

from support import Failure, invoke


def strip_comments(text):
    return re.sub(r"//[^\n]*|/\*.*?\*/", " ", text, flags=re.S)


def declarations(source):
    """Skip entire function bodies. None denotes a scalar, including beside [1]."""
    text = strip_comments(source)
    objects = {}
    depth = start = 0
    for token in re.finditer(r"[{};]", text):
        if token[0] == "{":
            depth += 1
        elif token[0] == "}":
            depth -= 1
            if not depth:
                start = token.end()
        elif depth == 0:
            decl = text[start:token.start()].strip()
            match = re.fullmatch(r"long\s+([A-Za-z_]\w*)\s*(?:\[\s*(\d+)[lL]?\s*\]|=.*)?",
                                 decl, re.S)
            if not match:
                raise Failure("reference", "无法识别全局声明 " + decl)
            name, length = match.groups()
            objects[name] = int(length) if length else None
            if length and not 0 < objects[name] <= 8192 // 8:
                raise Failure("reference", f"数组 {name} 的长度超出模拟器容量")
            start = token.end()
    return objects


def entry_alias(source):
    identifiers = set(re.findall(r"\b[A-Za-z_]\w*", strip_comments(source)))
    alias = "minic_main"
    while alias in identifiers:
        alias += "_"
    return alias


def harness(alias, objects):
    lines = ['#include <stdio.h>', '#include <limits.h>',
             '_Static_assert(CHAR_BIT == 8 && sizeof(int) == 4 && sizeof(long) == 8, "need LP64");',
             f"long {alias}(void);"]
    prints = []
    for name, size in objects.items():
        suffix = "" if size is None else f"[{size}]"
        lines.append(f"extern long {name}{suffix};")
        if size is None:
            prints.append(f'    printf("%ld\\n", {name});')
        else:
            prints.extend(f'    printf("%ld\\n", {name}[{i}]);' for i in range(size))
    lines.extend(["int main(void) {", f'    printf("%ld\\n", {alias}());',
                  *prints, "    return 0;", "}"])
    return "\n".join(lines) + "\n"


def expected(source, objects, directory):
    directory.mkdir(parents=True, exist_ok=True)
    alias = entry_alias(source)
    (directory / "input.c").write_text(source)
    (directory / "harness.c").write_text(harness(alias, objects))
    invoke(directory, "gcc", "-std=c11", "-fwrapv", "-Dmain=" + alias,
           "-c", "input.c", "-o", "input.o")
    invoke(directory, "gcc", "-std=c11", "harness.c", "input.o", "-o", "reference")
    raw = invoke(directory, str((directory / "reference").resolve()))
    values = list(map(int, raw.splitlines()))
    if len(values) != 1 + sum(n or 1 for n in objects.values()):
        raise Failure("reference", "GCC 输出值数量异常")
    data = {}
    index = 1
    for name, size in objects.items():
        data[name] = values[index] if size is None else values[index:index + size]
        index += size or 1
    return {"return": values[0], "globals": data}


def manual(path, objects):
    state = json.loads(path.read_text())

    def integer(x):
        return type(x) is int and -(1 << 63) <= x < (1 << 63)

    if (not isinstance(state, dict) or not integer(state.get("return"))
            or not isinstance(state.get("globals"), dict) or state["globals"].keys() != objects.keys()):
        raise Failure("reference", f"手算结果字段异常 {path}")
    for name, size in objects.items():
        value = state["globals"][name]
        if size is None and integer(value):
            continue
        if size and isinstance(value, list) and len(value) == size and all(map(integer, value)):
            continue
        raise Failure("reference", f"手算结果异常 {path} {name}")
    return state
