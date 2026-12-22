"""Regression tests for the test harness. No minicc or B predictions needed."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import generate
import reference
import run
import simulator
from support import Failure, MODES, ROOT, invoke

sys.path.insert(0, str(ROOT / "experiments"))
import measure


class Tools(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.work = Path(work.name)

    def test_random_replay(self):
        for seed in range(2202, 2212):
            path = generate.save(self.work, seed)
            self.assertEqual(path.read_text(), generate.generate(seed))
            self.assertIn("buf", reference.declarations(path.read_text()))
        self.assertNotEqual(generate.generate(1), generate.generate(2))

    def test_gcc(self):
        for name, result in (("sum_to", (45, {"g": 45, "buf": [15, 30, 0, 0]})),
                             ("alias_collision", (7, {"minic_main": 7, "result": [7, 0], "i": 0})),
                             ("overflow_long", (-(2**63), {"high": 2**63-1, "low": -(2**63)}))):
            src = (run.TESTS / "valid" / (name + ".c")).read_text()
            expected = reference.expected(src, reference.declarations(src), self.work / name)
            self.assertEqual(expected, {"return": result[0], "globals": result[1]})

    def test_declarations(self):
        source = """/* long x; */ long z[1]; // long y;
        long f(long param) { if (param) { long t = 9; } return 0; }
        long a = (2 + 5);
        long main() { return a; }"""
        self.assertEqual(reference.declarations(source), {"z": 1, "a": None})

    def test_manual(self):
        for path in (run.TESTS / "order").glob("*.c"):
            reference.manual(path.with_suffix(".json"), reference.declarations(path.read_text()))
        bad = self.work / "bad.json"
        bad.write_text('{"return": 1, "globals": {"buf": [1]}}')
        with self.assertRaises(Failure):
            reference.manual(bad, {"buf": 2})

    def test_spec_examples(self):
        spec = (ROOT / "spec.md").read_text()
        for chapter, objects, expected in (
            ("2.6", {"g": None, "buf": 4}, {"return": 0, "globals": {"g": 0, "buf": [0]*4}}),
            ("2.9", {}, {"return": 17, "globals": {}}),
        ):
            folder = self.work / chapter
            folder.mkdir()
            section = spec.split("### " + chapter + "　", 1)[1]
            source = section.split("```asm\n", 1)[1].split("```", 1)[0]
            (folder / "output.ys").write_text(source)
            simulator.simulate(folder, objects, expected)

    def test_mode_isolation(self):
        # Substitute only the compiler boundary. A broken mode must not reuse
        # a previous output or prevent the remaining modes from being checked.
        path = self.work / "zero.c"
        path.write_text("long main() { return 0; }\n")

        def compile_fixture(cwd, name, mode, source, option, output):
            if mode != "--opt=loop":
                (cwd / output).write_text(".pos 0\nirmovq $8192, %rsp\nhalt\n")

        with patch.object(run, "invoke", side_effect=compile_fixture):
            rows = list(run.run_case(path, MODES, self.work / "modes"))
        self.assertEqual([row["mode"] for row in rows], list(MODES))
        self.assertEqual([row["status"] for row in rows],
                         ["pass", "pass", "output", "pass", "pass"])

    def test_reference_failure(self):
        path = self.work / "missing.c"
        rows = list(run.run_case(path, MODES, self.work / "failed"))
        self.assertEqual(len(rows), len(MODES))
        self.assertTrue(all(row["status"] == "tool_error" for row in rows))

    def test_signed_data_and_changes(self):
        # Global labels can be on the same line as the first .quad.
        yo = """0x040: 0700000000000000 | Gg: .quad 7
0x048:                  | Gbuf:
0x048: ffffffffffffffff | .quad -1
0x050: 0000000000000000 | .quad 0"""
        out = """Stopped in 6 steps at PC = 0x13.  Status 'HLT', CC Z=0 S=0 O=0
Changes to registers:
%rax: 0x0 0x8000000000000000
%rsp: 0x0 0x2000
Changes to memory:
0x0050: 0x0 0xfffffffffffffffe
0x1ff8: 0x0 0x13"""
        objects = {"g": None, "buf": 2}
        self.assertEqual(simulator.restore(yo, out, objects),
                         {"return": -(2**63), "globals": {"g": 7, "buf": [-1, -2]}})
        for broken in (yo.replace("Gg:", "Gx:"), yo.splitlines()[0]):
            with self.assertRaises(Failure):
                simulator.restore(broken, out, objects)
        for broken in (out.replace("0x2000", "0x200"), out.replace("%rax", "%r12"),
                       out.replace("HLT", "ADR"), out.replace("0x0050:", "bad")):
            with self.assertRaises(Failure):
                simulator.restore(yo, broken, objects)

    def test_live_global_write(self):
        (self.work / "output.ys").write_text("""\
.pos 0
    irmovq stack, %rsp
    irmovq Gbuf, %rdx
    irmovq $-1, %rax
    rmmovq %rax, 8(%rdx)
    halt
.align 8
Gg: .quad 7
Gbuf: .quad 0
      .quad 0
.pos 0x2000
stack:
""")
        simulator.simulate(self.work, {"g": None, "buf": 2},
                           {"return": -1, "globals": {"g": 7, "buf": [0, -1]}})

    def test_process_outcomes(self):
        for program, status in (("import time; time.sleep(2)", "timeout"),
                                ("raise SystemExit(1)", "diagnostic"),
                                ("print('unexpected success')", "diagnostic")):
            with self.assertRaises(Failure) as error:
                invoke(self.work, sys.executable, "-c", program, expect_error=True, timeout=0.5)
            self.assertEqual(error.exception.status, status)

    def test_real_instruction_limit(self):
        (self.work / "loop.ys").write_text(".pos 0\nspin: jmp spin\n")
        invoke(self.work, "yas", "loop.ys")
        out = invoke(self.work, "yis", "loop.yo", 10)
        with self.assertRaises(Failure) as error:
            simulator.restore("", out, {}, limit=10)
        self.assertEqual(error.exception.status, "limit")

    def test_pipeline(self):
        simulator.check_pipe("Status = HLT\nISA Check Succeeds\n")
        for bad in ("Status = HLT\nISA Check Fails", "Status = AOK\nISA Check Succeeds",
                    "Status = INS\nISA Check Succeeds", "Status = HLT"):
            with self.assertRaises(Failure):
                simulator.check_pipe(bad)

    def test_invalid_diagnostic_and_output(self):
        path = run.TESTS / "invalid" / "syntax.c"
        for i, reason in enumerate(("syntax.c:1:12: expected )", "syntax.c:1:12:", "bad")):
            folder = self.work / str(i)
            folder.mkdir()
            with patch.object(run, "invoke", return_value=reason) as compiler:
                if i:
                    with self.assertRaises(Failure):
                        run.invalid_case(path, "-O0", folder)
                else:
                    run.invalid_case(path, "-O0", folder)
                    self.assertEqual(compiler.call_count, 2)

        def overwrite(cwd, *args, **kwargs):
            if (cwd / "output.ys").exists():
                (cwd / "output.ys").write_text("broken")
            return "syntax.c:1:12: expected )"
        with patch.object(run, "invoke", side_effect=overwrite), self.assertRaises(Failure):
            run.invalid_case(path, "-O0", self.work)

    def test_measurement(self):
        raw = "125 instructions executed\nCPI: 121 cycles/99 instructions = 1.22\n"
        stats = measure.parse_cpi(raw)
        self.assertEqual(stats, {"cycles": 121, "instructions": 99, "cpi": "1.22"})
        with self.assertRaises(Failure):
            measure.parse_cpi(raw + "truncated")
        rows = [{"mode": "-O0", "status": "pass", "cycles": 120},
                {"mode": "-O1", "status": "pass", "cycles": 150},
                {"mode": "--opt=mul", "status": "limit"}]
        measure.compare(rows)
        self.assertEqual(rows[1]["saved_cycles"], -30)
        self.assertEqual(rows[1]["speedup"], "0.800000")
        self.assertNotIn("speedup", rows[2])
        failed = [{"mode": "-O0", "status": "mismatch"},
                  {"mode": "-O1", "status": "pass", "cycles": 10}]
        measure.compare(failed)
        self.assertNotIn("speedup", failed[1])

    def test_predictions(self):
        path = self.work / "predictions.csv"
        header = "program,mode,predicted_saved_cycles,reason\n"
        data = [f"a.c,{mode},-1,test fixture\n" for mode in MODES if mode.startswith("--")]
        for rows in (data[:2], data + data[:1], [data[0].replace("test fixture", ""), *data[1:]]):
            path.write_text(header + "".join(rows))
            with self.assertRaises(Failure):
                measure.read_predictions(path, ["a.c"])
        path.write_text(header + "".join(data))
        self.assertEqual(measure.read_predictions(path, ["a.c"])["a.c", "--opt=mul"], -1)
