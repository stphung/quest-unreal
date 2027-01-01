"""Watch the parallel runner report every way that a suite can fail, on small suites of its own."""
import contextlib
import io
from pathlib import Path
from tempfile import TemporaryDirectory
import textwrap
import unittest

import run_tests


class RunnerTests(unittest.TestCase):
    def suite(self, code, jobs=2):
        """Run a module with these tests. Each gets a new name, because Python remembers the last one."""
        with TemporaryDirectory() as folder:
            name = "suite_" + Path(folder).name.replace("-", "_")
            (Path(folder) / f"{name}.py").write_text("import os, unittest\n" + textwrap.dedent(code))
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                passed = run_tests.run_all(folder, name + ".py", jobs)
        return passed, out.getvalue()

    def test_every_outcome_reaches_the_report(self):
        passed, out = self.suite("""
            class Tests(unittest.TestCase):
                def test_good(self): pass
                def test_bad(self): self.assertEqual(1, 2, "the reason")
                def test_broken(self): raise ValueError("the error")
                def test_parts(self):
                    for part in (1, 2):
                        with self.subTest(part=part): self.assertEqual(part, 1)
                @unittest.expectedFailure
                def test_expected(self): self.fail()
                @unittest.expectedFailure
                def test_surprise(self): pass
                @unittest.skip("not here")
                def test_away(self): pass
        """)
        self.assertFalse(passed)
        for text in ("FAIL: test_bad", "the reason", "ERROR: test_broken", "ValueError: the error", "(part=2)",
                     "UNEXPECTED SUCCESS: test_surprise", "skipped test_away", "not here", "Ran 7 tests",
                     "FAILED (failures=4, skipped=1)"):
            self.assertIn(text, out)
        self.assertNotIn("(part=1)", out)
        self.assertNotIn("NEVER RAN", out)

    def test_a_worker_that_dies_cannot_pass(self):
        passed, out = self.suite("""
            class Tests(unittest.TestCase):
                def test_dies(self): os._exit(0)
        """)
        self.assertFalse(passed)
        self.assertRegex(out, r"NEVER RAN: \S*Tests\.test_dies")

    def test_an_import_or_class_that_fails_to_start_cannot_pass(self):
        for code, text in (("raise ImportError('no module')", "no module"), ("", "Ran 0 tests"), ("""
                class Tests(unittest.TestCase):
                    @classmethod
                    def setUpClass(cls): raise ValueError("no fixture")
                    def test_it(self): pass
                """, "no fixture")):
            passed, out = self.suite(code)
            self.assertFalse(passed, code)
            self.assertIn(text, out)

    def test_a_shared_fixture_serves_a_few_tests_in_order(self):
        passed, out = self.suite(f"""
            class Tests(unittest.TestCase):
                @classmethod
                def setUpClass(cls): cls.ready = []
                def check(self):
                    self.ready.append(self.id())
                    self.assertEqual(self.ready, sorted(self.ready))
                    self.assertLessEqual(len(self.ready), {run_tests.SHARED})
                test_a = test_b = test_c = test_d = test_e = test_f = check
        """)
        self.assertTrue(passed, out)
        self.assertIn("Ran 6 tests", out)

    def test_long_modules_start_early_without_splitting_or_losing_groups(self):
        class Short(unittest.TestCase):
            pass

        class Long(unittest.TestCase):
            __module__ = "another_module"

            @classmethod
            def setUpClass(cls):
                pass

        suite = [Short(), *[Long() for _ in range(run_tests.SHARED + 1)]]
        spans = list(run_tests.groups(suite))
        self.assertEqual(list(run_tests.work_order(suite, 1)), spans)
        self.assertEqual(list(run_tests.work_order(suite, 3)), [*spans[1:], spans[0]])

    def test_groups_cover_the_whole_suite_once(self):
        tests = run_tests.discover(run_tests.TOOLS, "test_*.py")
        spans = list(run_tests.groups(tests))
        self.assertEqual([i for start, end in spans for i in range(start, end)], list(range(len(tests))))
        for start, end in spans:
            self.assertEqual(len({type(t) for t in tests[start:end]}), 1)


if __name__ == "__main__":
    unittest.main()
