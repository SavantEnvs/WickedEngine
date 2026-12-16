#!/usr/bin/env bash
# mayhem/test.sh — runs the known-answer selftest that mayhem/build.sh built (normal flags):
# config.ini parse/getters/Commit round trip, localization XML import/export round trip, Lua
# script evaluation, DDS/H.264 header parsing and the engine's texture/video loaders on a known file,
# each asserted against expected values; then upstream's ctest (CustomShaderLifecycleTest). Emits CTRF; exit != 0 iff a check fails.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
SRC="${SRC:-/mayhem}"
cd "$SRC"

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

BIN="$SRC/mayhem/build/wicked_selftest"
EXPECTED=48   # number of check() calls in mayhem/harnesses/selftest.cpp
CTEST_DIR="$SRC/mayhem/build/ctest"
CTEST_BIN="$CTEST_DIR/Samples/Tests/CustomShaderLifecycleTest"
for f in "$BIN" "$CTEST_BIN"; do
  if [ ! -x "$f" ]; then
    echo "missing $f — run mayhem/build.sh first" >&2
    emit_ctrf "wicked-selftest+cmake-ctest" 0 $(( EXPECTED + 1 ))
    exit 1
  fi
done
out=$("$BIN" 2>&1); rc=$?
echo "$out"
passed=$(grep -c '^PASS ' <<<"$out" || true)
failed=$(grep -c '^FAIL ' <<<"$out" || true)
# Checks that never printed (the binary died or was neutered) count as failures.
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
[ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1

# Upstream's ctest: CustomShaderLifecycleTest (Samples/Tests/CustomShaderLifecycleTest.cpp) registers,
# updates and unregisters custom shaders and checks IDs/payloads; it passes only if ctest reports it
# passed AND it printed its own success line (a neutered exit(0) prints nothing).
cout=$(cd "$CTEST_DIR" && ctest -R '^CustomShaderLifecycleTest$' --output-on-failure -V 2>&1); crc=$?
echo "$cout"
if [ "$crc" -eq 0 ] && grep -q '100% tests passed, 0 tests failed out of 1' <<<"$cout" \
   && grep -q 'CustomShader lifecycle test passed' <<<"$cout"; then
  passed=$(( passed + 1 ))
else
  failed=$(( failed + 1 ))
fi
emit_ctrf "wicked-selftest+cmake-ctest" "$passed" "$failed"
