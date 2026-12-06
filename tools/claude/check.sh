#!/usr/bin/env bash
# Quiet build + test wrapper for AI agents (and humans who want short output).
# Prints only compiler errors and failing tests, so a build/test cycle costs a few
# hundred tokens instead of tens of thousands.
#
#   tools/claude/check.sh                      # build everything in build/
#   tools/claude/check.sh card_effects_test    # build one target, run its tests
#   tools/claude/check.sh -R 'PromptTest.*' card_effects_test   # gtest filter
#   tools/claude/check.sh -R 'PromptTest'                      # ctest regex over all built tests
#   BUILD_DIR=build-debug tools/claude/check.sh ...
set -uo pipefail
cd "$(dirname "$0")/../.."
BUILD_DIR=${BUILD_DIR:-build}
REGEX=""
if [[ ${1:-} == -R ]]; then REGEX=$2; shift 2; fi
TARGETS=("$@")
LOG=$(mktemp)
trap 'rm -f "$LOG"' EXIT

if [[ ! -f $BUILD_DIR/build.ninja ]]; then
  echo "no $BUILD_DIR/build.ninja; configure first:"
  echo "  cmake -S . -B $BUILD_DIR -G Ninja -DWITH_SERVER=1 -DWITH_CLIENT=0 -DWITH_ORACLE=0 -DTEST=1"
  exit 2
fi

if ! ninja -C "$BUILD_DIR" "${TARGETS[@]}" >"$LOG" 2>&1; then
  echo "BUILD FAILED ($(grep -c 'error:' "$LOG") errors). First errors:"
  grep -E -A3 'error:|FAILED:|undefined reference' "$LOG" | grep -v '^--$' | head -60
  exit 1
fi
echo "build ok"

# With no targets, don't run the whole suite unless asked: it is slow and noisy.
[[ ${#TARGETS[@]} -eq 0 && -z $REGEX ]] && exit 0
status=0
for t in "${TARGETS[@]}"; do
  bin=$(find "$BUILD_DIR" -type f \( -name "$t" -o -name "$t.exe" \) -perm -u+x 2>/dev/null | head -1)
  if [[ -n $bin ]]; then
    # gtest_brief prints only failures plus the summary line.
    "$bin" --gtest_brief=1 ${REGEX:+--gtest_filter="$REGEX"} >"$LOG" 2>&1 || status=1
    grep -E -A12 '^\[  FAILED|Failure$' "$LOG" | head -100
    grep -E '^\[  (PASSED|FAILED) +\]|tests? ran' "$LOG" | sed "s/^/$t: /"
  fi
done
if [[ ${#TARGETS[@]} -eq 0 ]]; then
  ctest --test-dir "$BUILD_DIR" -R "$REGEX" -j"$(nproc)" --output-on-failure >"$LOG" 2>&1 || status=1
  grep -E 'tests passed|\(Failed\)|No tests were found' "$LOG" | head -40
fi
exit $status
