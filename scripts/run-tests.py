#!/usr/bin/env python3
"""Build and run the TinyKernel self tests under QEMU.

usage: scripts/run-tests.py [-j N] [--timeout SEC] [--list] [project ...]

For every project (default: all in project/*.mk) the "<project>-test"
variant is built and booted in QEMU.  The kernel prints "TK-TESTS: PASS" or
"TK-TESTS: FAIL" when its unit tests finish; anything else within the
timeout is a failure.  Serial logs are kept in out/test-logs/.
"""
import argparse
import concurrent.futures
import glob
import os
import shlex
import subprocess
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def run_project(project, timeout):
    name = project + "-test"
    logdir = os.path.join(ROOT, "out", "test-logs")
    os.makedirs(logdir, exist_ok=True)
    logfile = os.path.join(logdir, project + ".log")
    t0 = time.time()

    build = subprocess.run(["make", "--no-print-directory", "PROJECT=" + name], cwd=ROOT,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if build.returncode != 0:
        with open(logfile, "w") as f:
            f.write(build.stdout)
        return project, "BUILD-FAIL", time.time() - t0, logfile

    with open(os.path.join(ROOT, "out", name, "qemu.cmd")) as f:
        cmd = f.read().strip()
    if not cmd:
        return project, "SKIP", time.time() - t0, "(no QEMU machine)"

    proc = subprocess.Popen(shlex.split(cmd), cwd=ROOT, stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    output = bytearray()

    def reader():
        while True:
            chunk = proc.stdout.read1(4096)
            if not chunk:
                break
            output.extend(chunk)

    th = threading.Thread(target=reader, daemon=True)
    th.start()

    verdict = "TIMEOUT"
    deadline = time.time() + timeout
    while time.time() < deadline:
        text = bytes(output)
        if b"TK-TESTS: PASS" in text:
            verdict = "PASS"
            break
        if b"TK-TESTS: FAIL" in text:
            verdict = "FAIL"
            break
        if b"*** PANIC ***" in text:
            time.sleep(0.5)  # let the rest of the panic message arrive
            verdict = "PANIC"
            break
        if proc.poll() is not None:
            th.join(2)
            text = bytes(output)
            verdict = "PASS" if b"TK-TESTS: PASS" in text else "EXITED"
            break
        time.sleep(0.05)

    # the kernel powers the machine off itself where the platform can
    if proc.poll() is None:
        try:
            proc.wait(1.5)
        except subprocess.TimeoutExpired:
            proc.kill()
    proc.wait()
    th.join(2)
    with open(logfile, "wb") as f:
        f.write(bytes(output))
    return project, verdict, time.time() - t0, logfile


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("projects", nargs="*")
    ap.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    ap.add_argument("--timeout", type=float, default=120.0)
    ap.add_argument("--list", action="store_true")
    args = ap.parse_args()

    projects = args.projects or sorted(os.path.basename(p)[:-3] for p in glob.glob(os.path.join(ROOT, "project", "*.mk")))
    if args.list:
        print("\n".join(projects))
        return 0

    results = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.j) as pool:
        futures = [pool.submit(run_project, p, args.timeout) for p in projects]
        for fut in concurrent.futures.as_completed(futures):
            project, verdict, secs, log = fut.result()
            results.append((project, verdict))
            print("%-28s %-10s %5.1fs  %s" % (project, verdict, secs, os.path.relpath(log, ROOT) if os.path.isabs(log) else log), flush=True)

    bad = [p for p, v in results if v not in ("PASS", "SKIP")]
    passed = sum(1 for _, v in results if v == "PASS")
    skipped = sum(1 for _, v in results if v == "SKIP")
    print("\n%d passed, %d failed, %d skipped" % (passed, len(bad), skipped))
    if bad:
        print("failed: " + " ".join(sorted(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
