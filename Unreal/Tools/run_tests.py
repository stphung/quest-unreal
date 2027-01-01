#!/usr/bin/env python3
"""Run every test_*.py here on several processors and report them as one suite.

  run_tests.py             half of the logical processors
  run_tests.py --jobs 1    one test at a time, to compare or to find tests that disturb each other

Each worker loads the whole suite in unittest's order, so a test finds the same modules
imported as in python3 -B -m unittest discover. Run that, or one test by name, as before.
A test that never reports back fails the run.
"""
from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import as_completed, ProcessPoolExecutor
from concurrent.futures.process import BrokenProcessPool
import multiprocessing
from pathlib import Path
import sys
import time
import unittest

import host

TOOLS = Path(__file__).resolve().parent
# A class that prepares something for all of its tests does so again in each group.
SHARED = 4


def flatten(suite):
    for item in suite:
        if isinstance(item, unittest.TestSuite):
            yield from flatten(item)
        else:
            yield item


def discover(folder, pattern):
    # The default loader keeps the first folder that it is given.
    return list(flatten(unittest.TestLoader().discover(str(folder), pattern)))


def prepares(case):
    return any(getattr(case, name).__func__ is not getattr(unittest.TestCase, name).__func__
               for name in ("setUpClass", "tearDownClass"))


def groups(tests):
    """Split the suite into spans of neighbors that one worker runs together."""
    start = 0
    while start < len(tests):
        case, end = type(tests[start]), start + 1
        while end < len(tests) and type(tests[end]) is case and prepares(case) and end - start < SHARED:
            end += 1
        yield start, end
        start = end


def work_order(tests, jobs):
    """Start the largest modules early. Retain discovery order within each module and in serial runs."""
    spans = groups(tests)
    if jobs == 1:
        return spans
    # The last modules include slow subprocess and git tests. Distribute
    # those while there are enough smaller groups to fill any gaps.
    counts = Counter(type(test).__module__ for test in tests)
    return sorted(spans, key=lambda pair: -counts[type(tests[pair[0]]).__module__])


class Recorder(unittest.TestResult):
    """Keep what crosses to the parent process. Tests and exceptions may not."""

    def __init__(self):
        super().__init__()
        self.started, self.seconds = [], []

    def startTest(self, test):
        super().startTest(test)
        self.started.append(test.id())
        self.clock = time.perf_counter()

    def stopTest(self, test):
        self.seconds.append((time.perf_counter() - self.clock, test.id()))
        super().stopTest(test)

    def report(self):
        problems = [(kind, str(test), text) for kind, found in (("ERROR", self.errors), ("FAIL", self.failures))
                    for test, text in found]
        problems += [("UNEXPECTED SUCCESS", str(test), "") for test in self.unexpectedSuccesses]
        return self.started, self.seconds, problems, [(str(test), reason) for test, reason in self.skipped]


loaded = []


def load(folder, pattern):
    loaded[:] = discover(folder, pattern)


def run(start, names):
    tests = loaded[start:start + len(names)]
    if [test.id() for test in tests] != names:
        raise RuntimeError(f"A worker found other tests than its parent at {names[0]}")
    result = Recorder()
    unittest.TestSuite(tests).run(result)
    return result.report()


def run_all(folder=TOOLS, pattern="test_*.py", jobs=1, slowest=10):
    """Run the suite, print one report and return whether everything passed."""
    begin = time.perf_counter()
    tests = discover(folder, pattern)
    names = [test.id() for test in tests]
    started, seconds, problems, skipped = [], [], [], []
    # Forking a process that has threads can hang it, and Windows has no fork.
    with ProcessPoolExecutor(jobs, multiprocessing.get_context("spawn"), load, (folder, pattern)) as pool:
        futures = {pool.submit(run, start, names[start:end]): names[start:end] for start, end in work_order(tests, jobs)}
        for future in as_completed(futures):
            try:
                result = future.result()
            except BrokenProcessPool:
                # Every test still waiting gets this. The missing ones are named below.
                continue
            except Exception as error:
                problems.append(("ERROR", futures[future][0], f"{type(error).__name__}: {error}\n"))
                continue
            for total, part in zip((started, seconds, problems, skipped), result):
                total += part
    missing = Counter(names) - Counter(started)
    extra = Counter(started) - Counter(names)
    for kind, test, text in problems:
        print(f"{'=' * 70}\n{kind}: {test}\n{'-' * 70}\n{text}")
    for test, reason in sorted(skipped):
        print(f"skipped {test} · {reason}")
    for took, test in sorted(seconds, reverse=True)[:slowest]:
        print(f"{took:6.2f} s  {test}")
    if missing:
        print(f"NEVER RAN: {', '.join(sorted(missing))}")
    if extra:
        print(f"RAN TWICE: {', '.join(sorted(extra))}")
    passed = bool(names) and not (problems or missing or extra)
    print(f"\nRan {len(started)} tests in {time.perf_counter() - begin:.1f} s with {jobs} workers")
    print(f"{'OK' if passed else 'FAILED'} (failures={len(problems)}, skipped={len(skipped)})")
    return passed


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    # The longest single tests leave nothing for more workers to do, and Windows allows no more than 61.
    usual = min(16, max(1, host.logical_cpus() // 2))
    parser.add_argument("--jobs", type=int, default=usual, help="worker processes")
    options = parser.parse_args()
    if options.jobs < 1:
        parser.error("--jobs needs at least one worker")
    return 0 if run_all(jobs=options.jobs) else 1


if __name__ == "__main__":
    sys.exit(main())
