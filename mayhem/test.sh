#!/usr/bin/env bash
#
# mayhem/test.sh — runs upstream opentelemetry-cpp's whole ctest suite (every GoogleTest case it
# registers), built by mayhem/build.sh with normal flags into mayhem/build-tests. exit 0 = pass.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

B=mayhem/build-tests
if [ ! -f "$B/CTestTestfile.cmake" ]; then
  echo "MISSING $B/CTestTestfile.cmake (mayhem/build.sh should have built the test tree)" >&2
  emit_ctrf "cmake-ctest" 0 1; exit 1
fi
# Every test upstream registers in the tree build.sh configures is run; none is excluded (none needs the
# network). Every exporter and the opentracing shim are ON in that tree, as in build.sh. The curl HTTP client
# tests each start a server on the same fixed loopback port, so they run serially after the rest.
J=$(mktemp); X1=$(mktemp); X2=$(mktemp); L=$(mktemp)
CURL='^ext[.]http[.]curl[.]'
OUT=(--timeout 600 --output-on-failure --test-output-size-passed 4194304 --test-output-size-failed 4194304
     --test-output-truncation head)
ctest --test-dir "$B" --show-only=json-v1 > "$J"
ctest --test-dir "$B" -E "$CURL" -j"$MAYHEM_JOBS" "${OUT[@]}" --output-junit "$X1" > "$L" 2>&1
ctest --test-dir "$B" -R "$CURL" -j1 "${OUT[@]}" --output-junit "$X2" >> "$L" 2>&1
grep -E 'Failed|Not Run|Timeout|\*\*\*|tests passed|tests failed' "$L" | head -200
# Map ctest's JUnit to CTRF. A gtest case (a gtest_add_tests entry, run with --gtest_filter) counts as
# passed only if ctest passed it AND its output shows gtest ran and passed a test — a binary that exits 0
# without running anything is a failure. Other registered commands count on their ctest result.
read -r passed failed skipped < <(python3 -I - "$J" "$X1" "$X2" <<'PY'
import json, re, sys, xml.etree.ElementTree as ET
gtest = {t['name'] for t in json.load(open(sys.argv[1])).get('tests', [])
         if any(a.startswith('--gtest_filter') for a in t.get('command', []))}
p = f = s = 0
for tc in (c for x in sys.argv[2:] for c in ET.parse(x).getroot().iter('testcase')):
    name, status = tc.get('name'), tc.get('status')
    out = ''.join(e.text or '' for e in tc.iter('system-out'))
    if status == 'disabled':
        s += 1; continue
    # A ctest skip (upstream's SKIP_REGULAR_EXPRESSION on a GTEST_SKIP()ped case) is skipped only if gtest's
    # own output shows the skip; anything else not run is a failure.
    sk = tc.find('skipped')
    if (status == 'notrun' and sk is not None and sk.get('message') == 'SKIP_REGULAR_EXPRESSION_MATCHED'
            and re.search(r'^\[  SKIPPED \] [1-9]', out, re.M)):
        s += 1; continue
    ok = status == 'run' and tc.find('failure') is None
    if ok and name in gtest:
        # gtest_add_tests can register a case its --gtest_filter then matches nothing in: skipped, as is
        # a GTEST_SKIP()ped case. A run with no gtest summary at all is a failure.
        if re.search(r'^\[  SKIPPED \] [1-9]|^\[  PASSED  \] 0 tests', out, re.M):
            s += 1; continue
        ok = re.search(r'^\[  PASSED  \] [1-9][0-9]* tests?', out, re.M) is not None
    if ok:
        p += 1
    else:
        f += 1; print('FAILED:', name, file=sys.stderr)
print(p, f, s)
PY
)
rm -f "$J" "$X1" "$X2" "$L"
emit_ctrf "cmake-ctest" "${passed:-0}" "${failed:-1}" "${skipped:-0}"
