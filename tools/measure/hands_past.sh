#!/bin/bash
# hands_past.sh joint_dump bank...: per motion of the banks and per hand, in how many frames the hand lies more than 5
# degrees past the 90 its wrist turns by, for a hand a capture has half round about its forearm, which lies past in
# most frames, see export_motion.hands_round. joint_dump is the binary of joint_dump.c here. Prints the count of hands
# past in more than half of their frames, in 10 to 50 % and in fewer, and the six with the largest share: bank/motion,
# hand, frames, frames past, share in percent.
#
# 20 December 2026, the 36 banks of 8d, a bank of the 1182 motions of CrowdDNA and one of the 15 of CMU: styles 0 of
# 580 hands in more than half, 3 in 10 to 50 % (Akimbo_SW 22.6 %, Akimbo_SWb 19.9 %, LimpLeft_BR 10.3 %); CrowdDNA 0 of
# 2364, no frame past; CMU the left hand of 90_17_0 in 103 of 103 frames, after hands_round in none. See "Linke Hand
# von 90_17" in docs/Roadmap.md.
set -uo pipefail
[ $# -ge 2 ] || { echo "hands_past.sh joint_dump bank..."; exit 1; }
dump=$1; shift
for b in "$@"; do
	"$dump" "$b" 2>/dev/null | awk -F'\t' -v bank="$(basename "$b" .nbbank)" '
		($5 == 9 || $5 == 12) { k = bank "/" $1 "\t" ($5 == 9 ? "left" : "right"); n[k]++; if ($8 > 95 || $8 < -95) p[k]++ }
		END { for (k in n) printf "%s\t%d\t%d\t%.1f\n", k, n[k], p[k], 100.0 * p[k] / n[k] }'
done | sort -t$'\t' -k5,5 -g -r | awk -F'\t' '
	{ m++; f += $3; q += $4; if ($5 > 50) h++; else if ($5 > 10) t++; else if ($4 > 0) s++; if (NR <= 6) top = top $0 "\n" }
	END { if (!m) { print "no hands read"; exit 1 }
		printf "%d hands of motions, %d frames, %d past (%.2f %%); ", m, f, q, 100.0 * q / f
		printf "past in more than half of the frames: %d, in 10 to 50 %%: %d, in fewer: %d\n%s", h, t, s, top }'
