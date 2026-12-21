"""Small deterministic MiniC programs with only pure expressions."""
import argparse
from pathlib import Path
import random


def generate(seed):
    rng = random.Random(seed)
    size = rng.randint(1, 8)
    count = rng.randint(0, size)
    constants = ["0", "1", "2147483647", "2147483648", "9223372036854775807L",
                 "(-7L)", str(rng.randint(2, 1000))]

    def expr(depth, names):
        if not depth or rng.randrange(5) == 0:
            return rng.choice(names + constants)
        if rng.randrange(4) == 0:
            return "({} {})".format(rng.choice(["+", "-", "~", "!"]), expr(depth-1, names))
        op = rng.choice("+ - * ^ | & == != < <= > >= && ||".split())
        return f"({expr(depth-1, names)} {op} {expr(depth-1, names)})"

    # At most two expressions of depth 2 in the loop and one pure callee.
    # No updates to i other than its increment. buf[i] is always in bounds.
    names = ["x", "i", "g"]
    value = expr(2, names)
    if rng.choice([True, False]):
        value = f"mix({value}, i)"
    condition = expr(1, names)
    return f"""// seed {seed}
long g = {rng.choice(constants)};
long buf[{size}];

long mix(long a, long b) {{
    return {expr(2, ['a', 'b'])};
}}

long main() {{
    long i = 0;
    long x = {rng.choice(constants)};
    while (i < {count}) {{
        buf[i] = {value};
        if ({condition}) {{
            x = x + buf[i];
        }} else {{
            x = x ^ buf[i];
        }}
        i = i + 1;
    }}
    g = mix(x, g);
    return {expr(2, ['g', 'x', 'buf[0]'])};
}}
"""


def save(directory, seed):
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / f"seed_{seed}.c"
    path.write_text(generate(seed))
    return path


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--seed", type=int, default=2202)
    cli.add_argument("--count", type=int, default=1)
    cli.add_argument("--out", type=Path, required=True)
    args = cli.parse_args()
    if args.count < 1:
        cli.error("--count must be positive")
    for number in range(args.seed, args.seed + args.count):
        print(save(args.out, number))
