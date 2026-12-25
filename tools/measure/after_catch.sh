#!/bin/bash
# after_catch.sh out network ...: what becomes of a figure after its animation has caught its body, F103 E2 in
# docs/Roadmap.md, counted by after_catch.c in a measuring copy, a second worktree with after_catch.patch applied and
# nebenan built in its build-sim. Half a minute for every network.
#
# WAYS     what the copy does after a catch, default "0 1": 0 as the library, 1 the animation goes on at once, as where
#          a network takes a figure over, 2 the capsule of the animation goes under the body, 3 both
# SEEDS    default 901; SECS seconds a bank, default 100; PUSH 1 pushes the figure, 0 does not, default 1
# BANKS    default ~/v8d/banks without the one to get up after
# COPY     the measuring copy, default ~/nb-catch; JOBS default 12
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$1
shift
mkdir -p "$OUT" || exit 1
COPY=${COPY:-$HOME/nb-catch}
gcc -O2 -std=gnu17 -I"$COPY/include" -I"$COPY/src" -I"$COPY/extern/box3d/include" "$HERE/after_catch.c" \
	"$COPY/build-sim/src/libnebenan.a" "$(find "$COPY/build-sim" -name libbox3d.a)" -lm -lpthread \
	-o "$OUT/after_catch" || exit 1
one() {
	NB_CATCH=$2 nice -n 12 "$1/after_catch" "$4" "$SECS" "$3" "$PUSH" "$5" \
		> "$1/way$2.seed$3.$(basename "$4" .bin).$(basename "$5" .nbbank).txt"
}
export -f one
export SECS=${SECS:-100} PUSH=${PUSH:-1}
rm -f "$OUT"/way*.txt
for bank in "${BANKS:-$HOME/v8d/banks}"/*.nbbank; do
	case $bank in *getup*) continue ;; esac
	for network in "$@"; do
		for seed in ${SEEDS:-901}; do
			for way in ${WAYS:-0 1}; do
				echo "$OUT $way $seed $network $bank"
			done
		done
	done
done | xargs -P "${JOBS:-12}" -L1 bash -c 'one "$@"' _
for network in "$@"; do
	name=$(basename "$network" .bin)
	for way in ${WAYS:-0 1}; do
		cat "$OUT/way$way".seed*."$name".*.txt | awk -v way="$way" -v name="$name" '
			$1 == "after" { n[$2] += $3; v[$2] += $3 * $4; next }
			{ seconds += $3; falls += $4; catches += $5; soon += $6 }
			END {
				printf "%s, way %s: %d falls and %d catches in %.0f min, %.3f falls a minute, ", name, way, falls,
					catches, seconds / 60, 60 * falls / seconds
				printf "%d of them within 0.5 s of a catch; shown after a catch, m/s:", soon
				for ( k = 1; k < 10; k += 2 ) printf " %.2f", ( n[k] > 0 ? v[k] / n[k] : 0 )
				print ""
			}'
	done
done
