#!/bin/bash
# Runs the automatic tests without a display:  GODOT=/path/to/godot tools/test.sh [name ...]
cd "$(dirname "$0")/../game" || exit 1
G=${GODOT:-godot}
[ -d .godot ] || "$G" --headless --path . --import > /dev/null 2>&1
run() {
	echo "== $*"
	"$G" --headless --path . --fixed-fps 120 res://tests/run.tscn -- "$@" 2>&1 | grep -v "Jolt\|jolt\|^$\|Godot Engine"
	return "${PIPESTATUS[0]}"
}
bad=0
if [ $# -gt 0 ]; then run "$@"; exit $?; fi
for t in "check" "career_test" "drive_test jpntaxi" "drive_test comfort" "drive_test crown" "drive_test alphard" \
	"route_test tokyo 40" "route_test chiba 40" "shift_test tokyo" "shift_test chiba" "input_test"; do
	# shellcheck disable=SC2086
	run $t || { bad=$((bad + 1)); echo "FAILED: $t"; }
done
echo "failed: $bad"
exit $bad
