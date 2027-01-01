#!/usr/bin/env python3
"""The job summaries of the workflows (.github/workflows/), as Markdown on
stdout: each job appends one section to $GITHUB_STEP_SUMMARY.

  header     the run: version, commit, branch or pull request, trigger
  host-tests the suites of `make test` from build/host-tests/<suite>.log and .ok
  fuzz       the libFuzzer runs of `make fuzz` from build/fuzz/<target>.log
  smoke      a desktop-smoke part: each scenario and the time it took
  visual     the visual check of the stable screens against main's
  build      the Switch build: size vs main, downloads, toolchain, checksums
  tidy-files the files clang-tidy checks (.github/workflows/clang-tidy.yml):
             the changed sources the desktop build compiles, on stdout
  tidy       the findings of that run, by check, from run-clang-tidy's output

Read on a phone first, as boreale-site's tools/layout_summary.py: the verdict
in the title, then what failed as short lists, no table wider than three
columns, the run's figures last.

A "baseline" is a small JSON file kept in the Actions cache by the builds of
main (the .nro size): --baseline reads the last one for the "vs main" delta,
--write-baseline writes this build's. A size that moved too far prints a
::warning command on stderr (an annotation, not a failure). Standard library
only; `--help` on a command lists its options.
"""
import argparse
import collections
import hashlib
import json
import os
import re
import sys
import zipfile

OK, FAIL, SKIP, WARN = "✅", "❌", "⏭️", "⚠️"


# ---------------------------------------------------------------- formatting

def fmt_size(n):
    """Bytes as the file managers show them: 5.48 MB, 812 KB, 214 B."""
    n = float(n)
    if n < 1024:
        return f"{int(n)} B"
    if n < 1024 * 1024:
        return f"{n / 1024:.0f} KB" if n >= 100 * 1024 else f"{n / 1024:.1f} KB"
    return f"{n / 1024 / 1024:.2f} MB"


def fmt_delta_bytes(d):
    if d == 0:
        return "= same size"
    sign, arrow = ("+", "▲") if d > 0 else ("−", "▼")
    return f"{arrow} {sign}{fmt_size(abs(d))}"


def fmt_seconds(s):
    s = int(round(s))
    return f"{s // 60} min {s % 60:02d} s" if s >= 60 else f"{s} s"


def cell(s):
    return str(s).replace("|", "\\|").replace("\n", " ")


def table(headers, rows, align=None):
    """A GitHub table. align: one letter per column, l / r / c (default l)."""
    align = align or "l" * len(headers)
    sep = {"l": "---", "r": "---:", "c": ":---:"}
    lines = ["| " + " | ".join(cell(h) for h in headers) + " |",
             "| " + " | ".join(sep[a] for a in align) + " |"]
    for r in rows:
        lines.append("| " + " | ".join(cell(c) for c in r) + " |")
    return "\n".join(lines)


def details(summary, body, open_=False):
    return (f"<details{' open' if open_ else ''}><summary>{summary}</summary>\n\n{body}\n\n</details>")


def bullets(items):
    return "\n".join(f"- {i}" for i in items)


def figures(*facts):
    """The run's figures, small, at the end of a section."""
    return "<sub>" + " · ".join(f for f in facts if f) + "</sub>"


def link(text, url):
    return f"[{text}]({url})" if url else text


def code(s):
    return "`" + str(s).replace("`", "'") + "`"


def warn(title, message):
    """An annotation on the run (and the pull request), without failing anything."""
    print(f"::warning title={title}::{message}", file=sys.stderr)


def read_text(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return None


def read_json(path):
    text = read_text(path) if path else None
    if text is None:
        return None
    try:
        return json.loads(text)
    except ValueError:
        return None


def write_json(path, data):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1)
        f.write("\n")


def file_size(path):
    try:
        return os.path.getsize(path)
    except OSError:
        return None


def sha256_of(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def commit_link(repo_url, sha):
    return link(code(sha[:7]), f"{repo_url}/commit/{sha}") if repo_url and sha else code(sha[:7])


# -------------------------------------------------------------------- header

def cmd_header(a):
    sha7 = a.sha[:7]
    if a.pr:
        where = f"PR #{a.pr}"
        branch = f"{link(code(a.branch), f'{a.repo_url}/tree/{a.branch}')} → {code(a.base or 'main')}"
        about = link(where, f"{a.repo_url}/pull/{a.pr}")
    elif a.tag:
        where = f"release {a.tag}"
        branch = code(a.tag)
        about = link(a.tag, f"{a.repo_url}/releases/tag/{a.tag}")
    else:
        where = a.branch
        branch = link(code(a.branch), f"{a.repo_url}/tree/{a.branch}")
        about = ""
    out = [f"## 📚 Pulka {a.version} · {where} · {code(sha7)}", ""]
    if a.title:
        out += [f"**{a.title.strip()}**" + (f" ({about})" if about else ""), ""]
    runner = code(a.runner)
    if a.image:
        runner += " · " + code(a.image[:a.image.index("@sha256:") + len("@sha256:") + 12] + "…" if "@sha256:" in a.image else a.image)
    out.append(bullets([f"{branch} · {commit_link(a.repo_url, a.sha)} · {code(a.event)}",
                        f"Artifacts: `pulka-{a.label}-<component>` (`-nro`, and `-sdcard` for the SD-card zip)"]))
    out += ["", figures(runner)]
    return "\n".join(out)


# ---------------------------------------------------------------- host-tests

def suites_of(makefile):
    """The suites of the Makefile, in its order: (name, test source)."""
    out = []
    text = read_text(makefile) or ""
    for m in re.finditer(r"^(\w+)_SRC\s*:=\s*(.+)$", text, re.M):
        out.append((m.group(1), m.group(2).split()[-1]))
    return out


def cmd_host_tests(a):
    suites = suites_of(a.makefile)
    passed, failed = [], []
    for name, test in suites:
        log = read_text(os.path.join(a.dir, name + ".log"))
        ok = os.path.exists(os.path.join(a.dir, name + ".ok"))
        if ok:
            last = (log or "").strip().splitlines()
            passed.append(f"{code(name)}: {code(last[-1]) if last else 'passed'}")
            continue
        if log is None:
            # No log: the suite did not compile, or was not reached.
            why = ["no output" if os.path.exists(os.path.join(a.dir, name)) else "did not build (see the log)"]
        else:
            lines = [l for l in log.splitlines() if "check failed" in l or "check(s) failed" in l or "Sanitizer" in l]
            why = [code(l) for l in lines[:6]] or ["exited with an error"]
        failed.append(f"**{code(name)}** ({code(os.path.dirname(test) + '/')})\n" + "\n".join(f"  - {w}" for w in why))
    total = len(suites)
    verdict = f"{FAIL} {len(failed)} of {total} suites failed" if failed else f"{OK} {total} suites passed"
    out = [f"## 🧪 Host tests{f' ({a.compiler})' if a.compiler else ''}: {verdict}", ""]
    if failed:
        out += [bullets(failed), ""]
    if passed:
        out += [details(f"{len(passed)} passed", bullets(passed)), ""]
    out.append(figures(a.flags, "logs in build/host-tests/&lt;suite&gt;.log"))
    return "\n".join(out)


# ---------------------------------------------------------------------- fuzz

def fuzzers_of(makefile):
    """The fuzz targets of the Makefile, in its order: (name, target source)."""
    text = read_text(makefile) or ""
    return [(m.group(1), m.group(2).split()[-1]) for m in re.finditer(r"^(\w+)_FUZZ\s*:=\s*(.+)$", text, re.M)]


def cmd_fuzz(a):
    targets = fuzzers_of(a.makefile)
    passed, failed = [], []
    for name, target in targets:
        log = read_text(os.path.join(a.dir, name + ".log"))
        found = sorted(f for f in os.listdir(a.dir) if f.startswith(name + "-")) if os.path.isdir(a.dir) else []
        stats = dict(re.findall(r"^stat::(\w+):\s*(\d+)", log or "", re.M))
        runs = f"{int(stats['number_of_executed_units']):,} runs" if "number_of_executed_units" in stats else ""
        if log is None:
            why = ["did not build or run (see the job log)"]
        elif found or not re.search(r"^Done \d+ runs", log, re.M):
            lines = [l for l in log.splitlines() if "ERROR:" in l or "runtime error" in l or "SUMMARY:" in l
                     or "fuzz property failed" in l]
            why = [code(l[:200]) for l in lines[:4] + [f"input: {f}" for f in found[:1]]] or ["stopped with an error"]
        else:
            passed.append(f"{code(name)}: {runs or 'ran'}, {stats.get('new_units_added', '0')} new inputs")
            continue
        failed.append(f"**{code(name)}** ({code(target)})\n" + "\n".join(f"  - {w}" for w in why))
    total = len(targets)
    verdict = f"{FAIL} {len(failed)} of {total} targets failed" if failed else f"{OK} {total} targets ran clean"
    out = [f"## 🎲 Fuzzing: {verdict}", ""]
    if failed:
        out += [bullets(failed), ""]
    if passed:
        out += [details(f"{len(passed)} clean", bullets(passed)), ""]
    out.append(figures(f"{a.seconds} s each" if a.seconds else "", "logs in build/fuzz/&lt;target&gt;.log"))
    return "\n".join(out)


# --------------------------------------------------------------------- smoke

def read_tsv(path):
    text = read_text(path)
    return [line.split("\t") for line in text.splitlines() if line.strip()] if text else []


def cmd_smoke(a):
    # results: scenario, ok|fail, seconds
    done = {r[0]: r for r in read_tsv(a.results) if len(r) >= 3}
    rows, failed, seconds = [], [], 0.0
    for sc in a.scenarios:
        r = done.get(sc)
        if r is None:
            rows.append([code(sc), f"{SKIP} not run", "—"])
            continue
        seconds += float(r[2])
        if r[1] != "ok":
            failed.append(f"**{code(sc)}**: failed (its screens and `app.log` are in the `smoke` artifact of this part)")
        rows.append([code(sc), OK if r[1] == "ok" else FAIL, fmt_seconds(float(r[2]))])
    total = len(a.scenarios)
    ran = len([s for s in a.scenarios if s in done])
    if failed:
        verdict = f"{FAIL} {len(failed)} of {total} scenarios failed"
    elif ran < total:
        verdict = f"{FAIL} {total - ran} of {total} scenarios did not run"
    else:
        verdict = f"{OK} {total} scenarios passed"
    out = [f"## 📸 desktop-smoke ({a.part}): {verdict}", ""]
    if failed:
        out += [bullets(failed), ""]
    slowest = sorted(rows, key=lambda r: r[1] == OK)
    out += [details("Each scenario", table(["Scenario", "Result", "Time"], slowest, "llr")), ""]
    out.append(figures(fmt_seconds(seconds)))
    return "\n".join(out)


# -------------------------------------------------------------------- visual

def cmd_visual(a):
    """The visual check's verdict, from each scenario's output file
    (`<out>-visual.txt`, written by the screens job)."""
    failed, fine, changed = [], [], []
    for spec in a.check:
        sc, path = spec.split("=", 1)
        text = read_text(path)
        if text is None:
            continue
        line = next((l for l in text.splitlines() if l.startswith("visual check:")), "")
        said = line[len("visual check:"):].strip()
        if sc in a.failed:
            failed.append(f"**{code(sc)}**: {said or 'the check failed'}")
            changed.append((sc, text.strip()))
        else:
            fine.append(f"{code(sc)}: {said or 'done'}")
    for sc in a.failed:
        if not any(f"**{code(sc)}**" in f for f in failed):
            failed.append(f"**{code(sc)}**: the check failed (see the job log)")
    if failed:
        verdict = f"{FAIL} screens changed against main"
    elif a.keep:
        verdict = f"{OK} this run's screens are the new references"
    elif fine:
        verdict = f"{OK} no unannounced change"
    else:
        verdict = f"{SKIP} nothing compared (no references of main)"
    out = [f"## 🖼️ Visual check: {verdict}", ""]
    if failed:
        out += [bullets(failed), "",
                f"{WARN} The side-by-side image (main | now | changes in red) is in `visual_diff/` of the "
                "screenshots artifact. A change that is meant is announced on the pull request's `Screens:` "
                "line (`tests/visual/README.md`).", ""]
        for sc, text in changed:
            out += [details(f"Visual check ({sc})", "```\n" + text + "\n```", open_=True), ""]
    if fine:
        out += [bullets(fine), ""]
    return "\n".join(out)


# --------------------------------------------------------------------- build

def ccache_rate(path):
    """The hit rate of `ccache --print-stats` (key<tab>value lines), or of
    `ccache --show-stats` ("Hits: 12 / 15 (80.00 %)")."""
    text = read_text(path)
    if not text:
        return None
    stats = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) == 2 and parts[1].isdigit():
            stats[parts[0]] = int(parts[1])
    hits = stats.get("direct_cache_hit", 0) + stats.get("preprocessed_cache_hit", 0)
    misses = stats.get("cache_miss", 0)
    if hits + misses:
        return 100.0 * hits / (hits + misses)
    m = re.search(r"Hits:\s+(\d+)\s*/\s*(\d+)", text)
    if m and int(m.group(2)):
        return 100.0 * int(m.group(1)) / int(m.group(2))
    return None


def zip_listing(path):
    try:
        with zipfile.ZipFile(path) as z:
            return [(i.filename, i.file_size) for i in z.infolist() if not i.filename.endswith("/")]
    except (OSError, zipfile.BadZipFile):
        return []


def cmd_build(a):
    nro = file_size(a.nro)
    archive = file_size(a.zip)
    base = read_json(a.baseline) if a.baseline else None
    rate = ccache_rate(a.ccache) if a.ccache else None
    delta, beside = None, ""
    if base and base.get("size") and nro:
        delta = nro - base["size"]
        beside = f" ({fmt_delta_bytes(delta)} vs main {code(base.get('sha', '')[:7])})"
    size = f" · {fmt_size(nro)}" if nro else ""
    out = [f"## 🎮 Switch build: {OK} Pulka {a.version}{size}", ""]
    if delta is not None and delta > a.max_growth:
        message = (f"pulka.nro grew by {fmt_size(delta)} vs main ({base.get('sha', '')[:7]}): "
                   f"{fmt_size(nro)} now, {fmt_size(base['size'])} before")
        warn(".nro size", message)
        out += [f"{WARN} {message}", ""]
    if a.artifact:
        items = []
        for spec in a.artifact:
            name, url, contents = (spec.split("|", 2) + ["", ""])[:3]
            items.append(f"{link(code(name), url)}: {contents}")
        out += ["### 📦 Downloads", "", bullets(items), ""]
    built = [f"{code('pulka.nro')} {fmt_size(nro) + beside if nro else '—'}"]
    if archive:
        built.append(f"{code('pulka.zip')} {fmt_size(archive)}")
    out += [details("📏 Sizes", bullets(built)), ""]
    tools = [f"{code(l.split()[0])} {code(l.split()[1])}" for l in (read_text(a.toolchain) or "").splitlines()
             if len(l.split()) == 2]
    if tools:
        out += [details("🧰 Toolchain", bullets(tools)), ""]
    sums = read_text(a.sums)
    if sums:
        rows = [[code(l.split()[1]), code(l.split()[0])] for l in sums.splitlines() if len(l.split()) == 2]
        out += [details("SHA-256 (SHA256SUMS.txt)", table(["File", "SHA-256"], rows)), ""]
    listing = [[code(entry), fmt_size(s)] for entry, s in zip_listing(a.zip)]
    if listing:
        out += [details("Zip contents (SD-card layout)", table(["Entry", "Size"], listing, "lr")), ""]
    out.append(figures(f"{code(a.ref)} {code(a.sha[:7])}", "`-Werror` clean",
                       f"ccache {rate:.0f} % hits" if rate is not None else ""))
    if a.write_baseline and nro:
        write_json(a.write_baseline, {"sha": a.sha, "size": nro})
    return "\n".join(out)


# ---------------------------------------------------------------- clang-tidy

SOURCE_EXT = (".c", ".cpp")
HEADER_EXT = {".h": ".c", ".hpp": ".cpp"}


def cmd_tidy_files(a):
    """The files run-clang-tidy is given: of the changed files (one a line),
    the sources under source/ and the source file of a changed header (the
    same stem, .c for .h, .cpp for .hpp), those the compile commands hold,
    as they name them (an absolute path, which run-clang-tidy matches)."""
    db = read_json(a.compile_commands) or []
    compiled = {os.path.normpath(e["file"]) for e in db if "file" in e}
    wanted = set()
    for line in (read_text(a.changed) or "").splitlines():
        path = line.strip()
        if not path.startswith("source/"):
            continue
        stem, ext = os.path.splitext(path)
        if ext in SOURCE_EXT:
            wanted.add(path)
        elif ext in HEADER_EXT:
            for src_ext in (HEADER_EXT[ext],) + SOURCE_EXT:
                if os.path.exists(stem + src_ext):
                    wanted.add(stem + src_ext)
                    break
    return "\n".join(sorted(f for f in compiled if os.path.relpath(f) in wanted))


FINDING = re.compile(r"^(?P<file>[^\s:][^:]*?):(?P<line>\d+):(?P<col>\d+): (?P<kind>warning|error): (?P<text>.*?)"
                     r"(?: \[(?P<checks>[\w.,-]+)\])?$")


def cmd_tidy(a):
    """run-clang-tidy's output as a report: the findings by check, each
    once (a header's is printed once per file that includes it), and the
    list of them, folded."""
    log = read_text(a.log) or ""
    root = os.getcwd() + os.sep
    findings, errors = {}, []
    for line in log.splitlines():
        m = FINDING.match(line)
        if not m:
            continue
        path = m["file"]
        if path.startswith(root):
            path = path[len(root):]
        if "extern/" in path or "library/" in path:   # Aurore's own: the matcher leaves them out too
            continue
        checks = m["checks"] or ""
        key = (path, int(m["line"]), int(m["col"]), checks, m["text"])
        if m["kind"] == "error" and not checks:
            errors.append(key)   # clang-tidy could not read the file (a compile error)
        else:
            findings[key] = checks.split(",")[0] if checks else "clang-diagnostic"
    checked = [l for l in (read_text(a.files) or "").splitlines() if l.strip()]
    changed = [l.strip() for l in (read_text(a.changed) or "").splitlines() if l.strip().startswith("source/")]
    left_out = sorted(f for f in changed if os.path.splitext(f)[1] in SOURCE_EXT
                      and not any(c.endswith(os.sep + f) or c == f for c in checked))
    by_check = collections.Counter(findings.values())
    files_hit = len({k[0] for k in findings})
    n = len(findings)
    if errors:
        verdict = f"{FAIL} clang-tidy could not read {len({e[0] for e in errors})} file(s)"
    elif not checked:
        verdict = f"{SKIP} nothing to check"
    elif n:
        verdict = (f"{WARN} {n} finding{'s' if n != 1 else ''} in {files_hit} file{'s' if files_hit != 1 else ''}, "
                   f"{len(checked)} checked")
    else:
        verdict = f"{OK} no finding in {len(checked)} file{'s' if len(checked) != 1 else ''}"
    what = "bugprone, cert, performance" + (" and the static analyzer" if a.analyzer == "1" else "")
    heading = f"## 🧹 clang-tidy — {verdict} · {what}" + (f" · clang-tidy {a.version}" if a.version else "")
    out = [heading, ""]
    if left_out:
        out.append(f"{SKIP} Changed but not compiled by the desktop build (the Switch's alone), not checked: "
                   + ", ".join(code(f) for f in left_out))
        out.append("")
    if errors:
        out.append(table(["File", "Error"], [[code(f"{e[0]}:{e[1]}"), e[4][:200]] for e in errors[:20]]))
        out.append("")
    if n:
        rows = [[c, code(name), len({k[0] for k, v in findings.items() if v == name})]
                for name, c in by_check.most_common()]
        out.append(table(["Findings", "Check", "Files"], rows, "rlr"))
        out.append("")
        lines = [f"{k[0]}:{k[1]}:{k[2]}: {k[4]} [{k[3]}]" for k in sorted(findings)]
        shown = lines[: a.max_lines]
        body = "```\n" + "\n".join(shown) + "\n```"
        if len(lines) > len(shown):
            body += f"\n\n… and {len(lines) - len(shown)} more: the `clang-tidy-<run>` artifact has them all."
        out.append(details(f"Every finding ({n})", body))
        out.append("")
    out.append("A finding is a claim to check, not a failure: this job never fails on one. "
               "The checks and why each left-out one is: `.clang-tidy`.")
    return "\n".join(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="command", required=True)

    p = sub.add_parser("header", help="the run: version, commit, branch or pull request")
    p.add_argument("--label", required=True)
    p.add_argument("--version", required=True)
    p.add_argument("--sha", required=True)
    p.add_argument("--branch", default="")
    p.add_argument("--base", default="")
    p.add_argument("--pr", default="")
    p.add_argument("--tag", default="")
    p.add_argument("--title", default="")
    p.add_argument("--event", default="")
    p.add_argument("--repo-url", default="")
    p.add_argument("--runner", default="")
    p.add_argument("--image", default="")
    p.set_defaults(func=cmd_header)

    p = sub.add_parser("host-tests", help="the suites of make test")
    p.add_argument("dir", help="build/host-tests")
    p.add_argument("--makefile", default="Makefile")
    p.add_argument("--compiler", default="")
    p.add_argument("--flags", default="")
    p.set_defaults(func=cmd_host_tests)

    p = sub.add_parser("fuzz", help="the libFuzzer runs of make fuzz")
    p.add_argument("dir", help="build/fuzz")
    p.add_argument("--makefile", default="Makefile")
    p.add_argument("--seconds", default="")
    p.set_defaults(func=cmd_fuzz)

    p = sub.add_parser("smoke", help="a desktop-smoke part")
    p.add_argument("--part", required=True)
    p.add_argument("--scenarios", nargs="+", required=True)
    p.add_argument("--results", required=True, help="scenario, ok|fail, seconds (tabs)")
    p.set_defaults(func=cmd_smoke)

    p = sub.add_parser("visual", help="the visual check of the stable screens")
    p.add_argument("check", nargs="+", help="scenario=<output file of its check>")
    p.add_argument("--failed", nargs="*", default=[])
    p.add_argument("--keep", action="store_true", help="the screens were kept as references")
    p.set_defaults(func=cmd_visual)

    p = sub.add_parser("build", help="the Switch build")
    p.add_argument("--version", required=True)
    p.add_argument("--ref", required=True)
    p.add_argument("--sha", required=True)
    p.add_argument("--nro", default="pulka.nro")
    p.add_argument("--zip", default="pulka.zip")
    p.add_argument("--toolchain", default="toolchain.txt")
    p.add_argument("--sums", default="SHA256SUMS.txt")
    p.add_argument("--ccache", help="ccache --print-stats output")
    p.add_argument("--artifact", action="append", help="name|url|contents, once per artifact")
    p.add_argument("--baseline")
    p.add_argument("--write-baseline")
    p.add_argument("--max-growth", type=int, default=100 * 1024, help="bytes of .nro growth vs main that warn")
    p.set_defaults(func=cmd_build)

    p = sub.add_parser("tidy-files", help="the files clang-tidy checks: the changed sources the desktop build compiles")
    p.add_argument("changed", help="the changed files, one a line (a pull request's, or every file of source/)")
    p.add_argument("compile_commands", help="build-tidy/compile_commands.json")
    p.set_defaults(func=cmd_tidy_files)

    p = sub.add_parser("tidy", help="the findings of run-clang-tidy, by check")
    p.add_argument("log", help="run-clang-tidy's output")
    p.add_argument("--files", default="files.txt", help="the files it was given")
    p.add_argument("--changed", default="changed.txt", help="the changed files it was chosen from")
    p.add_argument("--analyzer", default="0", help="1 when the static analyzer's checks ran")
    p.add_argument("--version", default="")
    p.add_argument("--max-lines", type=int, default=400, help="findings listed in the folded block")
    p.set_defaults(func=cmd_tidy)

    a = ap.parse_args()
    print(a.func(a))
    return 0


if __name__ == "__main__":
    sys.exit(main())
