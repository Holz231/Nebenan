#!/bin/bash
# check202.sh variant [set]: stance202.c against the library of a variant, see build.sh, for every stance and every walk
# of a set, one line of JSON each into out/res/<variant>/stance202.<set>.jsonl. A stance is
# back:ahead:wide:out:drop:rootBack:yaw:side and a walk speed:angle:face, see stance202.c.
# The groups dev206 and fresh206 of round 206 run with UPPER=1, the upper body of the fighting stance of the demo.
. "$(dirname "$0")/common.sh"
V=$1; G=${2:-dev}
case $G in
  fresh254h | fresh254hs | fresh254rs | fresh254f | fresh254k)
    # Round 254: hands and arms past the body, at speeds, sides, times and stances that have not run. fresh254h: with
    # the heading held to twelve sides walking and eight running, and six that change speed on the way, from a walk to
    # a run and from a run to a walk, the figure standing as the library stands beside the figure of the library;
    # fresh254hs: the same out of four made stances; fresh254rs: walking in the stance (STANCE=1.1) on six ways and
    # running off at 4.6719 m/s at four times, back 1.34 s later, out of the four made stances; fresh254f: ten facing
    # where they go; fresh254k: ten of fresh254h after clips the library makes of its own gait (GAIT=lib) out of the
    # fighting stance of the demo (CLIP=fight).
    HELD="0.5573:65:0 0.6917:-65:0 0.8291:95:0 0.9467:-95:0 1.0813:25:0 1.2139:-25:0 1.3471:170:0 1.4987:-170:0"
    HELD="$HELD 1.6343:55:0 1.7957:-55:0 1.9561:145:0 2.2177:-145:0 3.1213:80:0 3.4567:-80:0 3.8191:115:0"
    HELD="$HELD 4.0759:-115:0 4.3171:40:0 4.5893:-40:0 4.7719:150:0 5.1593:-150:0 0.6917:85:0:4.5893:1.21:2.53"
    HELD="$HELD 1.0813:-95:0:3.4567:1.27:2.61 0.5573:125:0:4.9877:1.39:2.71 2.2177:-30:0:3.8191:1.11:2.43"
    HELD="$HELD 4.7719:140:0:0.6917:1.29:2.63 3.1213:-125:0:0.9467:1.37:2.69"
    FACING="0.5973:0:1 1.2139:0:1 1.7957:0:1 3.1213:0:1 4.3171:0:1 5.1593:0:1 1.3471:0:1:4.0759:1.21:2.55"
    FACING="$FACING 4.9877:0:1:0.9467:1.33:2.67 1.9561:20:1 0.8291:-15:1"
    STANCES="0:0:0:0:0:0:0:0"
    MADE="0.31:0.09:0.06:44:0.04:0.07:16:1 0.27:0.11:0.05:58:0.03:0.06:12:0 0.35:0.08:0.07:36:0.05:0.08:20:1"
    MADE="$MADE 0.23:0.06:0.04:52:0.02:0.05:10:0"
    case $G in
      fresh254hs) STANCES="$MADE"; WALKS="$HELD" ;;
      fresh254rs)
        export STANCE=1.1
        STANCES="$MADE"
        BASE="0.6713:75:0 0.7591:-115:0 0.8437:40:0 0.6029:155:0 0.8893:-60:0 0.4737:-150:0"
        WALKS=""; for w in $BASE; do for i in 0 1 2 3; do
          WALKS="$WALKS $w:4.6719:$(echo "1.06 + 0.15 * $i" | bc):$(echo "2.40 + 0.15 * $i" | bc)"; done; done ;;
      fresh254f) WALKS="$FACING" ;;
      fresh254k) export ROOT=0 STANCE=0 CLIP=fight GAIT=lib
        WALKS="0.5573:65:0 0.9467:-95:0 1.2139:-25:0 1.6343:55:0 2.2177:-145:0 3.1213:80:0 4.0759:-115:0"
        WALKS="$WALKS 4.7719:150:0 0.6917:85:0:4.5893:1.21:2.53 4.7719:140:0:0.6917:1.29:2.63" ;;
      *) WALKS="$HELD" ;;
    esac ;;
  fresh253h | fresh253hs | fresh253rs | fresh253f | fresh253k)
    # Round 253: hands and arms past the body, at speeds, sides, times and stances that have not run. fresh253h: with
    # the heading held to twelve sides walking and eight running, and six that change speed on the way, from a walk to
    # a run and from a run to a walk, the figure standing as the library stands beside the figure of the library;
    # fresh253hs: the same out of four made stances; fresh253rs: walking in the stance (STANCE=1.1) on six ways and
    # running off at 4.7537 m/s at four times, back 1.34 s later, out of the four made stances; fresh253f: ten facing
    # where they go; fresh253k: ten of fresh253h after clips the library makes of its own gait (GAIT=lib) out of the
    # fighting stance of the demo (CLIP=fight).
    HELD="0.5431:75:0 0.6791:-75:0 0.8117:105:0 1.0391:-105:0 1.1257:20:0 1.1863:-20:0 1.4693:165:0 1.5809:-165:0"
    HELD="$HELD 1.7231:50:0 1.9241:-50:0 2.0317:140:0 2.4807:-140:0 3.0619:70:0 3.3893:-70:0 3.7813:110:0"
    HELD="$HELD 4.2143:-110:0 4.4387:35:0 4.8547:-35:0 4.9363:155:0 5.1029:-155:0 0.7459:80:0:4.6381:1.17:2.49"
    HELD="$HELD 1.2689:-100:0:3.1747:1.23:2.57 0.6283:130:0:4.8547:1.41:2.73 2.3291:-25:0:3.7813:1.07:2.39"
    HELD="$HELD 4.6381:145:0:0.5431:1.27:2.61 3.1747:-130:0:0.8117:1.33:2.66"
    FACING="0.6283:0:1 1.1863:0:1 1.9241:0:1 3.0619:0:1 4.4387:0:1 5.1029:0:1 1.4693:0:1:4.2143:1.19:2.53"
    FACING="$FACING 4.8547:0:1:1.0391:1.31:2.65 2.0317:15:1 0.7459:-25:1"
    STANCES="0:0:0:0:0:0:0:0"
    MADE="0.33:0.08:0.06:47:0.04:0.07:18:1 0.29:0.10:0.05:61:0.03:0.06:14:0 0.37:0.09:0.07:39:0.05:0.08:22:1"
    MADE="$MADE 0.25:0.07:0.04:56:0.02:0.05:11:0"
    case $G in
      fresh253hs) STANCES="$MADE"; WALKS="$HELD" ;;
      fresh253rs)
        export STANCE=1.1
        STANCES="$MADE"
        BASE="0.6491:70:0 0.7813:-110:0 0.8659:35:0 0.5947:150:0 0.9137:-55:0 0.4519:-160:0"
        WALKS=""; for w in $BASE; do for i in 0 1 2 3; do
          WALKS="$WALKS $w:4.7537:$(echo "1.04 + 0.15 * $i" | bc):$(echo "2.38 + 0.15 * $i" | bc)"; done; done ;;
      fresh253f) WALKS="$FACING" ;;
      fresh253k) export ROOT=0 STANCE=0 CLIP=fight GAIT=lib
        WALKS="0.5431:75:0 1.0391:-105:0 1.1863:-20:0 1.7231:50:0 2.4807:-140:0 3.0619:70:0 4.2143:-110:0"
        WALKS="$WALKS 4.9363:155:0 0.7459:80:0:4.6381:1.17:2.49 4.6381:145:0:0.5431:1.27:2.61" ;;
      *) WALKS="$HELD" ;;
    esac ;;
  fresh252h | fresh252hs | fresh252f | fresh252k)
    # Round 252: the trunk of a steered humanoid with its heading held, at speeds and times that have not run.
    # fresh252h: going aside, backward and at a slant with the heading held, to twelve sides walking and eight
    # running, and three that change speed on the way, the figure standing as the library stands beside the figure of
    # the library; fresh252hs: the same out of four made stances; fresh252f: ten facing where they go, whose trunk
    # turns the same way since this round; fresh252k: ten of fresh252h after clips the library makes of its own gait
    # (GAIT=lib) out of the fighting stance of the demo (CLIP=fight), whose trunk is fitted into its limits since round
    # 243.
    HELD="0.5713:90:0 0.7347:-90:0 0.9613:60:0 1.1287:-60:0 1.2241:120:0 1.2911:-120:0 1.3539:30:0 1.5537:-30:0"
    HELD="$HELD 1.6873:150:0 1.7743:-150:0 0.6421:45:0 1.8613:-45:0 3.0967:90:0 3.4813:-90:0 4.2711:60:0 3.1891:-60:0"
    HELD="$HELD 3.8857:120:0 4.6111:-120:0 3.3373:45:0 5.0453:-45:0 1.9643:90:0:4.0193:1.33:2.71"
    HELD="$HELD 2.1477:-60:0:0.4437:1.29:2.62 2.6229:135:0:3.5927:1.36:2.68"
    FACING="1.0187:0:1 1.4893:0:1 2.3311:0:1 2.8137:0:1 4.8869:0:1 5.2271:0:1 1.7189:0:1:3.2643:1.31:2.66"
    FACING="$FACING 4.3961:0:1:0.8063:1.38:2.74 2.9573:25:1 0.6857:-20:1"
    STANCES="0:0:0:0:0:0:0:0"
    case $G in
      fresh252hs) STANCES="0.27:0.07:0.05:33:0.04:0.06:13:0 0.35:0.09:0.06:44:0.03:0.07:21:1"
        STANCES="$STANCES 0.21:0.06:0.04:28:0.02:0.05:9:1 0.31:0.11:0.07:49:0.05:0.08:17:0"
        WALKS="$HELD" ;;
      fresh252f) WALKS="$FACING" ;;
      fresh252k) export ROOT=0 STANCE=0 CLIP=fight GAIT=lib
        WALKS="0.5713:90:0 1.1287:-60:0 1.2241:120:0 1.5537:-30:0 1.8613:-45:0 3.0967:90:0 4.2711:60:0 3.8857:120:0"
        WALKS="$WALKS 5.0453:-45:0 1.9643:90:0:4.0193:1.33:2.71" ;;
      *) WALKS="$HELD" ;;
    esac ;;
  dev)
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.20:0:0:0:0:0:0:0 0:0:0.12:20:0.03:0:0:1"
    STANCES="$STANCES 0.40:0.15:0.05:60:0.06:0.05:25:0 0.10:0.05:0.02:15:0:0.03:5:1"
    WALKS="1.4:0:1 1.4:0:0 1.0:180:0 1.2:90:0 1.2:-90:0 0.8:45:0 2.0:0:1 3.5:0:1" ;;
  dev206)
    # Round 206: the stances and walks of dev with the upper body of the fighting stance of the demo, see UPPER
    export UPPER=1
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.20:0:0:0:0:0:0:0 0:0:0.12:20:0.03:0:0:1"
    STANCES="$STANCES 0.40:0.15:0.05:60:0.06:0.05:25:0 0.10:0.05:0.02:15:0:0.03:5:1"
    WALKS="1.4:0:1 1.4:0:0 1.0:180:0 1.2:90:0 1.2:-90:0 0.8:45:0 2.0:0:1 3.5:0:1" ;;
  fresh206)
    export UPPER=1
    STANCES="0.28:0.06:0.05:35:0.03:0.07:15:0 0.16:0.04:0.02:20:0.01:0.03:8:1 0.36:0.10:0.08:50:0.05:0.09:22:1"
    STANCES="$STANCES 0.08:0.14:0.04:10:0.02:0.02:4:0 0.24:0:0.06:30:0.04:0.06:16:1"
    WALKS="1.3:0:1 0.9:0:0 1.1:170:0 1.0:75:0 1.2:-70:0 0.7:-30:0 2.2:0:1 3.3:10:1" ;;
  dev207)
    # Round 207: backward and diagonally backward out of stances with a foot 20 to 40 cm back, where the halting step
    # ran away with turned legs
    STANCES=""
    for back in 0.20 0.30 0.40; do for side in 0 1; do STANCES="$STANCES $back:0.05:0.05:30:0.04:0.06:12:$side"; done; done
    WALKS=""
    for angle in 150 180 -150 165 -165; do for speed in 0.8 1.1 1.4; do WALKS="$WALKS $speed:$angle:0"; done; done ;;
  fresh207)
    STANCES="0.26:0.06:0.04:25:0.03:0.05:10:0 0.34:0.03:0.07:35:0.05:0.07:16:1 0.42:0.08:0.05:45:0.04:0.08:20:0"
    STANCES="$STANCES 0.20:0.10:0.03:15:0.02:0.04:6:1 0.38:0:0.09:55:0.06:0.10:24:1 0.30:0.12:0.02:30:0.03:0.03:14:0"
    WALKS="0.9:160:0 1.3:-160:0 1.0:140:0 1.5:-140:0 0.7:175:0 1.2:-175:0 1.4:35:0 1.1:-110:0" ;;
  fresh208)
    STANCES="0.22:0.05:0.03:20:0.02:0.04:8:0 0.33:0.09:0.06:40:0.04:0.07:17:1 0.14:0.07:0.01:10:0.01:0.02:3:1"
    STANCES="$STANCES 0.27:0:0.08:50:0.05:0.06:21:0 0.06:0.16:0.04:25:0.03:0.01:9:1 0.37:0.11:0.02:30:0.02:0.09:13:0"
    WALKS="1.25:0:1 1.05:0:0 0.85:180:0 1.15:100:0 0.95:-80:0 1.35:-155:0 0.75:50:0 2.6:0:1" ;;
  fresh213)
    # Round 213: stopping into stances of its own from every direction, where a foot stood up to 45 mm from its place
    STANCES="0.23:0.06:0.05:32:0.03:0.06:13:1 0.37:0.09:0.03:46:0.04:0.08:19:0 0.14:0.12:0.04:18:0.02:0.03:7:0"
    STANCES="$STANCES 0.31:0.02:0.08:52:0.05:0.07:22:1 0.08:0.17:0.02:12:0.01:0.02:5:1 0.26:0.10:0.06:28:0.03:0.05:16:0"
    STANCES="$STANCES 0.19:0:0:0:0:0:0:1"
    WALKS="1.12:0:1 0.92:0:0 1.32:0:0 0.88:175:0 1.08:-160:0 1.18:85:0 0.98:-105:0 0.72:40:0 1.28:-35:0 2.3:0:1" ;;
  aggro215)
    # Round 215: the aggressive stance of the demo as it is, see CLIP in stance202.c, walking with the gait of the library
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6:0:0 1.0:0:1 1.4:0:1 1.4:0:0 1.0:90:0 1.0:-90:0 0.9:180:0 1.0:45:0 1.0:-135:0 2.0:0:1 3.5:0:1" ;;
  shuffle217s)
    # Round 217: slow walks ahead out of the known stances of dev and fresh202, for development
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.10:0.05:0.02:15:0:0.03:5:1"
    STANCES="$STANCES 0.25:0.05:0.04:30:0.02:0.06:10:0 0.15:0.10:0:0:0.05:0:0:1 0.35:0:0.10:50:0.03:0.10:20:1"
    WALKS="0.3:0:0 0.45:0:0 0.4:30:0 0.5:-30:1" ;;
  fresh219c)
    # Round 219c: the aggressive stance, slow walks ahead and diagonally ahead and stopping, at speeds that have not run
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.285:0:0 0.395:30:0 0.475:-20:0 0.545:0:1 0.435:45:1 0.645:-10:0 0.745:0:1" ;;
  fresh219cs)
    # Round 219c: the same walks out of staggered stances of their own, made as stance202.c makes them
    STANCES="0.30:0.08:0.05:48:0.04:0.07:18:0 0.26:0.11:0.04:32:0.03:0.05:13:1 0.35:0.07:0.06:40:0.05:0.08:21:1"
    STANCES="$STANCES 0.23:0.13:0.03:24:0.02:0.04:8:0 0.33:0.09:0.02:55:0.03:0.06:23:0"
    WALKS="0.285:0:0 0.395:30:0 0.475:-20:0 0.545:0:1 0.435:45:1 0.645:-10:0 0.745:0:1" ;;
  fresh219b)
    # Round 219b: the aggressive stance, slow walks ahead and diagonally ahead and stopping, at speeds that have not run
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.315:0:0 0.38:-25:0 0.465:35:0 0.535:0:1 0.425:-40:1 0.63:15:0 0.725:0:1" ;;
  fresh219bs)
    # Round 219b: the same walks out of staggered stances of their own, made as stance202.c makes them
    STANCES="0.28:0.09:0.04:42:0.03:0.06:17:1 0.36:0.06:0.05:52:0.05:0.08:22:0 0.24:0.12:0.03:26:0.02:0.04:10:0"
    STANCES="$STANCES 0.32:0.08:0.06:36:0.04:0.07:19:1 0.27:0.10:0.02:30:0.01:0.05:12:1"
    WALKS="0.315:0:0 0.38:-25:0 0.465:35:0 0.535:0:1 0.425:-40:1 0.63:15:0 0.725:0:1" ;;
  fresh219)
    # Round 219: the aggressive stance, slow walks ahead and diagonally ahead and stopping, at speeds that have not run
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.29:0:0 0.34:20:0 0.48:-30:0 0.51:0:1 0.36:-45:1 0.61:10:0 0.69:0:1" ;;
  fresh219s)
    # Round 219: the same walks out of staggered stances of their own, made as stance202.c makes them
    STANCES="0.29:0.07:0.05:55:0.04:0.06:20:0 0.34:0.10:0.04:38:0.03:0.07:16:1 0.22:0.11:0.06:28:0.02:0.05:11:1"
    STANCES="$STANCES 0.31:0.06:0.03:45:0.05:0.08:24:0 0.26:0.12:0.05:22:0.02:0.04:9:0"
    WALKS="0.29:0:0 0.34:20:0 0.48:-30:0 0.51:0:1 0.36:-45:1 0.61:10:0 0.69:0:1" ;;
  fresh218)
    # Round 218: the aggressive stance, slow walks ahead and diagonally ahead at speeds and angles that have not run,
    # and stopping out of them
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.28:0:0 0.37:-15:0 0.49:25:0 0.52:0:1 0.39:40:1 0.26:-35:0 0.59:5:0 0.66:0:1" ;;
  fresh218s)
    # Round 218: the same walks out of staggered stances of their own, made as stance202.c makes them
    STANCES="0.27:0.08:0.04:35:0.03:0.05:14:1 0.33:0.11:0.06:50:0.05:0.08:19:0 0.20:0.13:0.03:25:0.02:0.04:8:0"
    STANCES="$STANCES 0.38:0.05:0.05:40:0.04:0.07:23:1 0.23:0.09:0.02:18:0.01:0.03:7:1"
    WALKS="0.28:0:0 0.37:-15:0 0.49:25:0 0.52:0:1 0.39:40:1 0.26:-35:0 0.59:5:0 0.66:0:1" ;;
  fresh217)
    # Round 217: the aggressive stance, slow walks ahead and diagonally ahead at speeds and angles that have not run
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.27:0:0 0.35:10:0 0.46:-20:0 0.55:35:0 0.62:0:1 0.41:-50:1 0.57:-10:0 0.31:45:1" ;;
  fresh217s)
    # Round 217: the same walks out of staggered stances of their own, made as stance202.c makes them
    STANCES="0.24:0.09:0.05:30:0.03:0.06:12:0 0.36:0.07:0.04:42:0.04:0.08:18:1 0.18:0.12:0.03:20:0.02:0.04:9:1"
    STANCES="$STANCES 0.30:0.04:0.06:48:0.05:0.07:21:0 0.21:0.10:0.02:15:0.01:0.03:6:0"
    WALKS="0.27:0:0 0.35:10:0 0.46:-20:0 0.55:35:0 0.62:0:1 0.41:-50:1 0.57:-10:0 0.31:45:1" ;;
  fresh220)
    # Round 220: the aggressive stance, slow walks backward and diagonally backward and stopping, at speeds that have
    # not run, and other ways beside them
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.275:180:0 0.385:155:0 0.485:-145:0 0.335:-125:0 0.525:170:0 0.405:20:0 0.8735:180:0 0.615:-90:0" ;;
  fresh220s)
    # Round 220: the same walks out of staggered stances of their own, made as stance202.c makes them
    STANCES="0.31:0.09:0.05:46:0.04:0.06:19:1 0.25:0.12:0.04:28:0.03:0.05:12:0 0.37:0.06:0.03:52:0.05:0.08:22:0"
    STANCES="$STANCES 0.22:0.10:0.06:20:0.02:0.04:9:1 0.34:0.11:0.02:38:0.03:0.07:16:1"
    WALKS="0.275:180:0 0.385:155:0 0.485:-145:0 0.335:-125:0 0.525:170:0 0.405:20:0 0.8735:180:0 0.615:-90:0" ;;
  fresh220b)
    # Round 220b: as fresh220, at other speeds that have not run
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.295:180:0 0.365:160:0 0.445:-140:0 0.3165:-130:0 0.5085:175:0 0.4235:25:0 0.9315:180:0 0.6485:95:0" ;;
  fresh220bs)
    # Round 220b: the same walks out of other staggered stances of their own
    STANCES="0.28:0.08:0.04:40:0.03:0.07:17:0 0.33:0.10:0.05:44:0.04:0.06:20:1 0.24:0.07:0.03:26:0.02:0.05:11:1"
    STANCES="$STANCES 0.36:0.12:0.06:50:0.05:0.08:23:0 0.20:0.09:0.02:18:0.01:0.04:8:0"
    WALKS="0.295:180:0 0.365:160:0 0.445:-140:0 0.3165:-130:0 0.5085:175:0 0.4235:25:0 0.9315:180:0 0.6485:95:0" ;;
  fresh220c)
    # Round 220c: as fresh220, at other speeds that have not run
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.2855:180:0 0.3745:-165:0 0.4535:140:0 0.3325:-135:0 0.4965:150:0 0.3935:-35:0 0.9535:180:0 0.6715:-95:0" ;;
  fresh220cs)
    # Round 220c: the same walks out of other staggered stances of their own
    STANCES="0.30:0.07:0.05:42:0.04:0.06:18:1 0.26:0.11:0.03:30:0.02:0.05:13:0 0.38:0.08:0.04:54:0.05:0.07:24:1"
    STANCES="$STANCES 0.23:0.06:0.05:22:0.03:0.04:10:0 0.32:0.13:0.02:36:0.03:0.08:15:1"
    WALKS="0.2855:180:0 0.3745:-165:0 0.4535:140:0 0.3325:-135:0 0.4965:150:0 0.3935:-35:0 0.9535:180:0 0.6715:-95:0" ;;
  fresh221)
    # Round 221: the aggressive stance, slow walks sideways, at speeds that have not run, and other ways beside them
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.2785:90:0 0.3615:-90:0 0.4745:110:0 0.3255:-70:0 0.5145:-115:0 0.4385:80:0 0.8915:90:0 0.4155:160:0" ;;
  fresh221s)
    # Round 221: the same walks out of staggered stances of their own, made as stance202.c makes them
    STANCES="0.29:0.09:0.04:38:0.03:0.06:16:1 0.34:0.07:0.06:48:0.05:0.07:21:0 0.26:0.12:0.03:27:0.02:0.05:12:0"
    STANCES="$STANCES 0.39:0.10:0.05:56:0.04:0.08:24:1 0.21:0.08:0.04:21:0.02:0.04:9:1"
    WALKS="0.2785:90:0 0.3615:-90:0 0.4745:110:0 0.3255:-70:0 0.5145:-115:0 0.4385:80:0 0.8915:90:0 0.4155:160:0" ;;
  shuffle221)
    # Round 221: slow walks sideways in the aggressive stance, for development
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.3:90:0 0.45:-90:0 0.4:100:0 0.5:-75:0 0.35:115:0 0.42:-105:0 0.8:90:0" ;;
  shuffle221s)
    # Round 221: the same out of the known stances of dev and fresh202, for development
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.10:0.05:0.02:15:0:0.03:5:1"
    STANCES="$STANCES 0.25:0.05:0.04:30:0.02:0.06:10:0 0.15:0.10:0:0:0.05:0:0:1 0.35:0:0.10:50:0.03:0.10:20:1"
    WALKS="0.3:90:0 0.45:-90:0 0.4:100:0 0.5:-75:0 0.35:115:0 0.42:-105:0" ;;
  fast223)
    # Round 223: faster walks in the aggressive stance, run with STANCE=1.1 for walking in the stance, for development
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6:0:0 0.75:0:0 0.9:20:0 1.05:-15:0 0.7:180:0 0.85:150:0 0.7:90:0 0.9:-100:0 1.2:0:0" ;;
  fast223s)
    # Round 223: the same out of the known stances of dev and fresh202, for development
    export STANCE=1.1
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.25:0.05:0.04:30:0.02:0.06:10:0"
    STANCES="$STANCES 0.35:0:0.10:50:0.03:0.10:20:1"
    WALKS="0.6:0:0 0.75:0:0 0.9:20:0 1.05:-15:0 0.7:180:0 0.85:150:0 0.7:90:0 0.9:-100:0 1.2:0:0" ;;
  fresh223)
    # Round 223: faster walks in the aggressive stance at speeds that have not run, with STANCE=1.1, and a slower and a
    # faster one beside them
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6535:0:0 0.7815:15:0 0.9265:-25:0 1.0215:0:0 0.7135:170:0 0.8615:-150:0 0.6915:95:0 0.9835:-80:0 0.3865:0:0 1.2615:0:0" ;;
  fresh223s)
    # Round 223: the same walks out of staggered stances of their own, made as stance202.c makes them
    export STANCE=1.1
    STANCES="0.33:0.09:0.05:44:0.04:0.06:19:1 0.41:0.12:0.04:58:0.05:0.08:24:0 0.37:0.06:0.06:50:0.03:0.07:21:1"
    STANCES="$STANCES 0.44:0.10:0.03:62:0.06:0.05:26:0 0.31:0.08:0.05:40:0.03:0.06:17:1"
    WALKS="0.6535:0:0 0.7815:15:0 0.9265:-25:0 1.0215:0:0 0.7135:170:0 0.8615:-150:0 0.6915:95:0 0.9835:-80:0 0.3865:0:0 1.2615:0:0" ;;
  shift224)
    # Round 224: walking in the aggressive stance with STANCE=1.1, it walks at 1.6 m/s from 1.5 to 3 s, out of the
    # stance, for development
    export CLIP=1 STANCE=1.1 CHANGE=1.6:1.5:3.0
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="1.0:0:0 0.8:20:0 0.9:-30:0 1.0:0:1 0.7:180:0 0.8:90:0" ;;
  shift224s)
    # Round 224: the same out of the known stances of dev and fresh202
    export STANCE=1.1 CHANGE=1.6:1.5:3.0
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.35:0:0.10:50:0.03:0.10:20:1"
    WALKS="1.0:0:0 0.8:20:0 0.9:-30:0 1.0:0:1 0.7:180:0 0.8:90:0" ;;
  run224)
    # Round 224: walking in the aggressive stance with STANCE=1.1, it runs at 3.5 m/s from 1.5 to 3 s, for development
    export CLIP=1 STANCE=1.1 CHANGE=3.5:1.5:3.0
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="1.0:0:0 0.8:20:0 0.9:-30:0 1.0:0:1 0.7:180:0 0.8:90:0" ;;
  fresh224)
    # Round 224: changes of the speed out of the stance and back at speeds that have not run, the aggressive stance
    export CLIP=1 STANCE=1.1 CHANGE=1.7245:1.2:2.6
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6865:180:0 0.8235:-160:0 0.7565:100:0 0.9135:-75:0 0.6395:135:0 0.8765:10:0 0.9515:-20:0 1.0485:0:1" ;;
  fresh224s)
    # Round 224: the same out of staggered stances of their own, made as stance202.c makes them
    export STANCE=1.1 CHANGE=1.7245:1.2:2.6
    STANCES="0.32:0.11:0.06:47:0.04:0.07:20:1 0.38:0.09:0.04:55:0.05:0.06:23:0 0.36:0.13:0.05:51:0.03:0.08:22:1"
    WALKS="0.6865:180:0 0.8235:-160:0 0.7565:100:0 0.9135:-75:0 0.6395:135:0 0.8765:10:0 0.9515:-20:0 1.0485:0:1" ;;
  fresh224r)
    # Round 224: the same, running at a speed that has not run, the aggressive stance and the staggered stances
    export STANCE=1.1 CHANGE=3.2435:1.3:2.7
    STANCES="0.32:0.11:0.06:47:0.04:0.07:20:1 0.38:0.09:0.04:55:0.05:0.06:23:0 0.36:0.13:0.05:51:0.03:0.08:22:1"
    WALKS="0.6865:180:0 0.8235:-160:0 0.7565:100:0 0.9135:-75:0 0.6395:135:0 0.8765:10:0 0.9515:-20:0 1.0485:0:1" ;;
  fresh224ra)
    export CLIP=1 STANCE=1.1 CHANGE=3.2435:1.3:2.7
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6865:180:0 0.8235:-160:0 0.7565:100:0 0.9135:-75:0 0.6395:135:0 0.8765:10:0 0.9515:-20:0 1.0485:0:1" ;;
  phase224a)
    # Round 224b: walking in the aggressive stance with STANCE=1.1, it walks at 1.6 m/s for 1.3 s out of the stance,
    # for development
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=1.6
    BASE="0.7:180:0 0.8:150:0 0.8:90:0 0.9:-110:0 0.9:0:0 0.8:20:0"
    # The walks of the group in the stance at their speed, the change at eight times 0.1 s apart over a step
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  phase224s)
    # Round 224b: the same out of the known stances of dev and fresh202
    export STANCE=1.1
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.35:0:0.10:50:0.03:0.10:20:1"
    TO=1.6
    BASE="0.7:180:0 0.8:150:0 0.8:90:0 0.9:-110:0 0.9:0:0 0.8:20:0"
    # The walks of the group in the stance at their speed, the change at eight times 0.1 s apart over a step
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  phase224ra)
    # Round 224b: as phase224a, running at 3.5 m/s
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=3.5
    BASE="0.7:180:0 0.8:150:0 0.8:90:0 0.9:-110:0 0.9:0:0 0.8:20:0"
    # The walks of the group in the stance at their speed, the change at eight times 0.1 s apart over a step
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  phase224rs)
    # Round 224b: as phase224s, running at 3.5 m/s
    export STANCE=1.1
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.35:0:0.10:50:0.03:0.10:20:1"
    TO=3.5
    BASE="0.7:180:0 0.8:150:0 0.8:90:0 0.9:-110:0 0.9:0:0 0.8:20:0"
    # The walks of the group in the stance at their speed, the change at eight times 0.1 s apart over a step
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  phase224xa)
    # Round 224b: as phase224a, running at 4.8 m/s as the demo
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=4.8
    BASE="0.7:180:0 0.8:150:0 0.8:90:0 0.9:-110:0 0.9:0:0 0.8:20:0"
    # The walks of the group in the stance at their speed, the change at eight times 0.1 s apart over a step
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  turn225 | turn225r | turn225x)
    # Round 225: walking in stances whose foot behind turns out 64 to 82 degrees, out of the stance at 1.6, 3.5 and
    # 4.8 m/s, the change at eight times 0.1 s apart over a step, for development
    export STANCE=1.1
    STANCES="0.34:0.10:0.06:64:0.04:0.07:16:1 0.38:0.08:0.07:70:0.05:0.08:20:0 0.30:0.12:0.05:76:0.04:0.06:14:1"
    STANCES="$STANCES 0.42:0.09:0.08:82:0.05:0.09:23:0"
    case $G in turn225) TO=1.6 ;; turn225r) TO=3.5 ;; *) TO=4.8 ;; esac
    BASE="0.7:180:0 0.8:150:0 0.8:90:0 0.9:-110:0 0.9:0:0 0.8:20:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh225 | fresh225r | fresh225x)
    # Round 225: walking in the aggressive stance with STANCE=1.1, out of it at 1.5845 m/s (walking), 3.2415 and
    # 4.7365 m/s (running) at eight times 0.1 s apart from 1.04 s, back 1.33 s later, speeds and times never run
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    case $G in fresh225) TO=1.5845 ;; fresh225r) TO=3.2415 ;; *) TO=4.7365 ;; esac
    BASE="0.6885:5:0 0.8445:-25:0 0.7735:75:0 0.9145:-105:0 0.7055:140:0 0.8605:-160:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.04 + 0.1 * $i" | bc):$(echo "2.37 + 0.1 * $i" | bc)"; done; done ;;
  fresh225s | fresh225rs | fresh225xs)
    # Round 225: the same out of three made stances whose foot behind turns out 57, 68 and 79 degrees, and one to guard,
    # 36 degrees, all never run
    export STANCE=1.1
    STANCES="0.33:0.08:0.07:57:0.04:0.08:18:1 0.41:0.11:0.05:68:0.05:0.07:22:0 0.36:0.09:0.06:79:0.04:0.09:16:1"
    STANCES="$STANCES 0.28:0.10:0.06:36:0.03:0.06:13:0"
    case $G in fresh225s) TO=1.5845 ;; fresh225rs) TO=3.2415 ;; *) TO=4.7365 ;; esac
    BASE="0.6885:5:0 0.8445:-25:0 0.7735:75:0 0.9145:-105:0 0.7055:140:0 0.8605:-160:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.04 + 0.1 * $i" | bc):$(echo "2.37 + 0.1 * $i" | bc)"; done; done ;;
  fresh225b | fresh225br | fresh225bx)
    # Round 225b: walking in the aggressive stance with STANCE=1.1, out of it at 1.6215 m/s (walking), 3.3155 and
    # 4.6045 m/s (running) at eight times 0.1 s apart from 1.06 s, back 1.29 s later, speeds and times never run
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    case $G in fresh225b) TO=1.6215 ;; fresh225br) TO=3.3155 ;; *) TO=4.6045 ;; esac
    BASE="0.7125:12:0 0.8365:-32:0 0.7595:64:0 0.9015:-86:0 0.6945:128:0 0.8705:-172:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.06 + 0.1 * $i" | bc):$(echo "2.35 + 0.1 * $i" | bc)"; done; done ;;
  fresh225bs | fresh225brs | fresh225bxs)
    # Round 225b: the same out of three made stances whose foot behind turns out 52, 63 and 74 degrees, and one to
    # guard, 31 degrees, all never run
    export STANCE=1.1
    STANCES="0.35:0.09:0.06:52:0.04:0.07:17:0 0.39:0.12:0.05:63:0.05:0.08:20:1 0.32:0.10:0.07:74:0.04:0.06:15:0"
    STANCES="$STANCES 0.30:0.08:0.05:31:0.03:0.07:12:1"
    case $G in fresh225bs) TO=1.6215 ;; fresh225brs) TO=3.3155 ;; *) TO=4.6045 ;; esac
    BASE="0.7125:12:0 0.8365:-32:0 0.7595:64:0 0.9015:-86:0 0.6945:128:0 0.8705:-172:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.06 + 0.1 * $i" | bc):$(echo "2.35 + 0.1 * $i" | bc)"; done; done ;;
  fresh226 | fresh226r | fresh226x)
    # Round 226: walking in the aggressive stance with STANCE=1.1, out of it at 1.6075 m/s (walking), 3.3485 and
    # 4.6355 m/s (running) at eight times 0.1 s apart from 1.07 s, back 1.31 s later, speeds and times never run
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    case $G in fresh226) TO=1.6075 ;; fresh226r) TO=3.3485 ;; *) TO=4.6355 ;; esac
    BASE="0.7185:29:0 0.8435:-43:0 0.7665:71:0 0.9085:-99:0 0.7015:133:0 0.8815:-161:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.07 + 0.1 * $i" | bc):$(echo "2.38 + 0.1 * $i" | bc)"; done; done ;;
  dev228)
    # Round 228: standing and walking in the aggressive stance, whose clip loops with a seam, see RULE228.txt
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0:0:0 0.6:0:0 0.3:90:0 0.5:180:0" ;;
  fresh229)
    # Round 229: walking in the aggressive stance with STANCE=1.1 at speeds that have not run, to the side faster than
    # 0.3 m/s across, at slants ahead and back, and ahead slower than 0.3 m/s across, without a change of the speed
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.3815:65:0 0.4255:-72:0 0.4685:88:0 0.5135:-96:0 0.5545:104:0 0.5985:-112:0 0.6365:118:0 0.6835:-63:0"
    WALKS="$WALKS 0.7275:79:0 0.7745:-84:0 0.8165:92:0 0.8565:-101:0 0.8995:109:0 0.9435:-116:0 0.9855:70:0 1.0285:-77:0"
    WALKS="$WALKS 0.4475:-118:0 0.6185:95:0 0.7455:-92:0 0.9065:86:0"
    WALKS="$WALKS 0.6925:42:0 0.7865:-38:0 0.8705:50:0 0.9615:-46:0 0.5765:132:0 0.6575:-142:0"
    WALKS="$WALKS 0.7155:12:0 0.8385:-15:0 0.9965:0:0 0.6245:-24:0" ;;
  fresh229s)
    # Round 229: walking in four made stances that have not run, the first 12 side walks and the six slanted walks of
    # fresh229
    export STANCE=1.1
    STANCES="0.35:0.09:0.06:55:0.04:0.07:18:0 0.29:0.12:0.05:71:0.03:0.08:14:1 0.40:0.08:0.07:44:0.05:0.06:21:1"
    STANCES="$STANCES 0.24:0.10:0.04:63:0.02:0.06:12:0"
    WALKS="0.3815:65:0 0.4255:-72:0 0.4685:88:0 0.5135:-96:0 0.5545:104:0 0.5985:-112:0 0.6365:118:0 0.6835:-63:0"
    WALKS="$WALKS 0.7275:79:0 0.7745:-84:0 0.8165:92:0 0.8565:-101:0"
    WALKS="$WALKS 0.6925:42:0 0.7865:-38:0 0.8705:50:0 0.9615:-46:0 0.5765:132:0 0.6575:-142:0" ;;
  fresh229l | fresh229lw | fresh229ls)
    # Round 229: out of a fast side step in the stance at eight times 0.1 s apart from 1.15 s, back 1.31 s later: the
    # aggressive stance running off at 3.1185 m/s and walking off at 1.5965 m/s, two made stances running off at 4.2265
    case $G in fresh229ls) export STANCE=1.1; STANCES="0.35:0.09:0.06:55:0.04:0.07:18:0 0.29:0.12:0.05:71:0.03:0.08:14:1" ;;
      *) export CLIP=1 STANCE=1.1; STANCES="0:0:0:0:0:0:0:0" ;; esac
    case $G in fresh229l) TO=3.1185 ;; fresh229lw) TO=1.5965 ;; *) TO=4.2265 ;; esac
    BASE="0.7535:68:0 0.8285:-87:0 0.7665:97:0 0.8785:-104:0 0.6655:115:0 0.9195:-74:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.15 + 0.1 * $i" | bc):$(echo "2.46 + 0.1 * $i" | bc)"; done; done ;;
  fresh229b)
    # Round 229, rule 229b: walking in the aggressive stance with STANCE=1.1 at speeds that have not run, to the side
    # faster than 0.3 m/s across, at slants ahead and back, and ahead slower than 0.3 m/s across
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.3925:67:0 0.4365:-74:0 0.4795:91:0 0.5245:-98:0 0.5655:103:0 0.6105:-109:0 0.6475:112:0 0.6935:-66:0"
    WALKS="$WALKS 0.7385:81:0 0.7845:-86:0 0.8265:94:0 0.8685:-99:0 0.9115:106:0 0.9555:-108:0 1.0065:72:0 1.0415:-79:0"
    WALKS="$WALKS 0.4585:-113:0 0.6295:96:0 0.7575:-93:0 0.9175:84:0"
    WALKS="$WALKS 0.7035:43:0 0.7985:-37:0 0.8825:51:0 0.9735:-47:0 0.5875:133:0 0.6685:-141:0"
    WALKS="$WALKS 0.7255:11:0 0.8505:-16:0 1.0115:0:0 0.6355:-23:0" ;;
  fresh229bs)
    # Round 229, rule 229b: walking in four made stances that have not run, a foot turned out 49 to 74 degrees, the
    # first 12 side walks and the six slanted walks of fresh229b
    export STANCE=1.1
    STANCES="0.33:0.10:0.05:58:0.03:0.07:16:1 0.27:0.11:0.06:74:0.04:0.08:13:0 0.38:0.09:0.05:49:0.04:0.06:20:0"
    STANCES="$STANCES 0.26:0.12:0.04:67:0.03:0.07:15:1"
    WALKS="0.3925:67:0 0.4365:-74:0 0.4795:91:0 0.5245:-98:0 0.5655:103:0 0.6105:-109:0 0.6475:112:0 0.6935:-66:0"
    WALKS="$WALKS 0.7385:81:0 0.7845:-86:0 0.8265:94:0 0.8685:-99:0"
    WALKS="$WALKS 0.7035:43:0 0.7985:-37:0 0.8825:51:0 0.9735:-47:0 0.5875:133:0 0.6685:-141:0" ;;
  fresh229bl | fresh229blw | fresh229bls)
    # Round 229, rule 229b: out of a fast side step in the stance at eight times 0.1 s apart from 1.15 s, back 1.31 s
    # later, eight new side walks: the aggressive stance running off at 3.1305 m/s and walking off at 1.6085 m/s, three
    # made stances of fresh229bs running off at 4.2375 m/s
    case $G in
      fresh229bls) export STANCE=1.1
        STANCES="0.33:0.10:0.05:58:0.03:0.07:16:1 0.27:0.11:0.06:74:0.04:0.08:13:0 0.38:0.09:0.05:49:0.04:0.06:20:0" ;;
      *) export CLIP=1 STANCE=1.1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in fresh229bl) TO=3.1305 ;; fresh229blw) TO=1.6085 ;; *) TO=4.2375 ;; esac
    BASE="0.7645:69:0 0.8405:-88:0 0.7775:98:0 0.8895:-103:0 0.6765:114:0 0.9295:-73:0 0.7115:-95:0 0.8585:76:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.15 + 0.1 * $i" | bc):$(echo "2.46 + 0.1 * $i" | bc)"; done; done ;;
  fresh229c)
    # Round 229, rule 229c: walking in the aggressive stance with STANCE=1.1 at speeds that have not run, to the side up
    # to 0.6 m/s across, where it walks in its stance, and faster, where it walks from the stance of its gait, at slants
    # ahead and back, and ahead slower than 0.3 m/s across
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.3485:71:0 0.4035:-77:0 0.4425:89:0 0.4865:-94:0 0.5265:101:0 0.5645:-104:0 0.5975:83:0 0.6115:-78:0"
    WALKS="$WALKS 0.4725:116:0 0.5375:-119:0"
    WALKS="$WALKS 0.6725:69:0 0.7165:-82:0 0.7625:87:0 0.8085:-93:0 0.8535:98:0 0.8985:-102:0 0.9415:107:0 0.9865:-63:0"
    WALKS="$WALKS 1.0315:74:0 0.6875:-111:0"
    WALKS="$WALKS 0.7475:41:0 0.8415:-34:0 0.9285:53:0 1.0535:-49:0 0.6165:136:0 0.7085:-128:0"
    WALKS="$WALKS 0.7825:13:0 0.8935:-9:0 1.0685:0:0 0.6585:-19:0" ;;
  fresh229cs)
    # Round 229, rule 229c: walking in four made stances that have not run, a foot turned out 46 to 69 degrees, the
    # first eight side walks of fresh229c, which go no faster than 0.6 m/s across, the first four faster, and its six
    # slanted walks
    export STANCE=1.1
    STANCES="0.31:0.12:0.06:62:0.04:0.07:17:0 0.36:0.08:0.04:53:0.03:0.08:19:1 0.28:0.10:0.05:69:0.03:0.06:14:1"
    STANCES="$STANCES 0.41:0.07:0.06:46:0.05:0.07:21:0"
    WALKS="0.3485:71:0 0.4035:-77:0 0.4425:89:0 0.4865:-94:0 0.5265:101:0 0.5645:-104:0 0.5975:83:0 0.6115:-78:0"
    WALKS="$WALKS 0.6725:69:0 0.7165:-82:0 0.7625:87:0 0.8085:-93:0"
    WALKS="$WALKS 0.7475:41:0 0.8415:-34:0 0.9285:53:0 1.0535:-49:0 0.6165:136:0 0.7085:-128:0" ;;
  fresh229cl | fresh229cls | fresh229clw | fresh229clws | fresh229clr | fresh229clrs)
    # Round 229, rule 229c: out of a side step in the stance no faster than 0.6 m/s across at eight times 0.1 s apart
    # from 1.13 s, back 1.31 s later, eight new side walks, out of the aggressive stance and three made stances of
    # fresh229cs: steered at 0.9165 m/s, more than 0.6 m/s across and slower than the stance walk speed, walking off at
    # 1.6475 m/s and running off at 3.4235 m/s
    case $G in
      *s) export STANCE=1.1
        STANCES="0.31:0.12:0.06:62:0.04:0.07:17:0 0.36:0.08:0.04:53:0.03:0.08:19:1 0.28:0.10:0.05:69:0.03:0.06:14:1" ;;
      *) export CLIP=1 STANCE=1.1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in fresh229cl | fresh229cls) TO=0.9165 ;; fresh229clw | fresh229clws) TO=1.6475 ;; *) TO=3.4235 ;; esac
    BASE="0.3755:66:0 0.4185:-73:0 0.4625:93:0 0.5075:-97:0 0.5515:106:0 0.5835:-88:0 0.4285:118:0 0.5935:-71:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.13 + 0.1 * $i" | bc):$(echo "2.44 + 0.1 * $i" | bc)"; done; done ;;
  dev229cl | dev229cls | dev229clw | dev229clws)
    # Round 229, rule 229c, known: out of six side steps in the stance no faster than 0.6 m/s across at speeds that have
    # run, at the eight times of fresh229bl, out of the aggressive stance and two stances of dev: steered at 0.9 m/s and
    # walking off at 1.6 m/s
    case $G in
      *s) export STANCE=1.1; STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0" ;;
      *) export CLIP=1 STANCE=1.1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in dev229cl | dev229cls) TO=0.9 ;; *) TO=1.6 ;; esac
    BASE="0.5:90:0 0.45:-80:0 0.55:105:0 0.6:-70:0 0.4:115:0 0.5:-95:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.15 + 0.1 * $i" | bc):$(echo "2.46 + 0.1 * $i" | bc)"; done; done ;;
  fresh230l | fresh230ls | fresh230lw | fresh230lws | fresh230lr | fresh230lrs)
    # Round 230: out of eight side steps in the stance no faster than 0.6 m/s across, four of them 105 degrees or more
    # from ahead, and walking and running off also out of two slow walks, at eight times 0.1 s apart from 1.17 s, back
    # 1.31 s later, at speeds that have not run, out of the aggressive stance and three made stances that have not run,
    # a foot turned out 66 to 84 degrees: steered at 0.9335 m/s to the side, walking off at 1.7035 m/s and running off
    # at 3.6135 m/s
    case $G in
      *s) export STANCE=1.1
        STANCES="0.34:0.09:0.05:78:0.04:0.07:18:1 0.29:0.12:0.06:84:0.03:0.06:15:0 0.37:0.08:0.04:66:0.05:0.08:21:1" ;;
      *) export CLIP=1 STANCE=1.1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    BASE="0.3555:64:0 0.3985:-78:0 0.4435:92:0 0.4875:-101:0 0.5235:108:0 0.5615:-113:0 0.5125:117:0 0.4765:-122:0"
    case $G in
      fresh230l | fresh230ls) TO=0.9335 ;;
      fresh230lw | fresh230lws) TO=1.7035; BASE="$BASE 0.3885:22:0 0.4275:-158:0" ;;
      *) TO=3.6135; BASE="$BASE 0.3885:22:0 0.4275:-158:0" ;;
    esac
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.17 + 0.1 * $i" | bc):$(echo "2.48 + 0.1 * $i" | bc)"; done; done ;;
  fresh237 | fresh237s | fresh237h | fresh237hs | fresh237a)
    # Round 237: the gait of the library facing where it goes. fresh237: 15 walks and runs at a steady 0.5237 to 5.2137
    # m/s, seven that change between walking and running, and three a little off straight ahead; fresh237h: with a
    # fixed heading to eight sides walking and running and two that break into a run, to guard. Out of standing as the
    # library stands, with s out of four made stances, and fresh237a both sets out of the aggressive stance of the demo:
    # speeds, times and stances that have not run
    FACING="0.5237:0:1 0.7437:0:1 0.9737:0:1 1.2219:0:1 1.4519:0:1 1.7337:0:1 2.0637:0:1 2.3337:0:1 2.6737:0:1 3.1373:0:1"
    FACING="$FACING 3.5973:0:1 4.0837:0:1 4.4737:0:1 4.8937:0:1 5.2137:0:1 1.3737:0:1:4.6337:1.37:2.83"
    FACING="$FACING 1.6491:0:1:3.8437:1.23:2.71 0.8637:0:1:5.0537:1.41:2.64 4.7237:0:1:1.5337:1.33:2.77"
    FACING="$FACING 3.9273:0:1:1.1437:1.29:2.87 5.1437:0:1:0.9219:1.43:2.69 2.8437:0:1:4.9637:1.27:2.59 3.3537:15:1"
    FACING="$FACING 4.2637:-25:1 1.5819:35:1"
    HELD="1.4119:90:0 1.5391:-90:0 1.2919:45:0 1.6273:-45:0 1.2037:135:0 1.4791:-135:0 1.3537:180:0 1.7537:0:0"
    HELD="$HELD 3.0673:90:0 3.5219:-90:0 4.2319:45:0 4.6437:-45:0 3.3037:135:0 3.8273:-135:0 4.4119:180:0 4.9737:0:0"
    HELD="$HELD 1.5719:90:0:4.3519:1.39:2.81 1.5037:180:0:3.6537:1.21:2.63"
    case $G in
      *s) STANCES="0.24:0.08:0.05:27:0.03:0.05:11:0 0.33:0.06:0.06:38:0.04:0.07:15:1 0.38:0.09:0.04:52:0.05:0.08:19:0"
        STANCES="$STANCES 0.28:0.12:0.07:44:0.03:0.06:14:1" ;;
      fresh237a) export CLIP=1; STANCES="0:0:0:0:0:0:0:0" ;;
      *) STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in
      fresh237 | fresh237s) WALKS="$FACING" ;;
      fresh237h | fresh237hs) WALKS="$HELD" ;;
      *) WALKS="$FACING $HELD" ;;
    esac ;;
  fresh238 | fresh238s | fresh238h | fresh238hs | fresh238a)
    # Round 238: the gait of the library facing where it goes, from a slow walk to a run faster than the demo runs.
    # fresh238: 16 walks and runs at a steady 0.6141 to 5.4741 m/s, eight that change between walking and running,
    # two of them into a sprint out of a walk, and three a little off straight ahead; fresh238h: with a fixed heading
    # to eight sides walking and running and two that break into a run, to guard. Out of standing as the library
    # stands, with s out of four made stances, and fresh238a both sets out of the aggressive stance of the demo:
    # speeds, times and stances that have not run
    FACING="0.6141:0:1 0.9341:0:1 1.1741:0:1 1.4141:0:1 1.6741:0:1 1.8941:0:1 2.1141:0:1 2.3141:0:1 2.4741:0:1 2.9341:0:1"
    FACING="$FACING 3.4167:0:1 3.8967:0:1 4.3141:0:1 4.7141:0:1 5.0941:0:1 5.4741:0:1 1.2641:0:1:4.4189:1.36:2.79"
    FACING="$FACING 1.7941:0:1:5.3341:1.24:2.73 2.1741:0:1:5.5341:1.42:2.66 0.7441:0:1:3.0741:1.34:2.76"
    FACING="$FACING 4.9741:0:1:1.7141:1.28:2.86 5.3941:0:1:2.0341:1.44:2.68 3.6341:0:1:0.8341:1.26:2.58"
    FACING="$FACING 5.2341:0:1:4.1341:1.31:2.74 2.2341:25:1 5.2741:-15:1 1.5341:-35:1"
    HELD="1.3341:90:0 1.4941:-90:0 1.2341:45:0 1.6123:-45:0 1.1141:135:0 1.4341:-135:0 1.3741:180:0 1.7741:0:0"
    HELD="$HELD 3.1141:90:0 3.4741:-90:0 4.2767:45:0 4.6741:-45:0 3.2341:135:0 3.7967:-135:0 4.4741:180:0 5.0341:0:0"
    HELD="$HELD 1.5941:90:0:4.3741:1.38:2.82 1.4741:180:0:3.7141:1.22:2.62"
    case $G in
      *s) STANCES="0.26:0.07:0.06:31:0.03:0.06:12:1 0.35:0.09:0.05:43:0.04:0.07:17:0 0.21:0.10:0.04:22:0.02:0.05:8:0"
        STANCES="$STANCES 0.39:0.05:0.07:55:0.05:0.08:21:1" ;;
      fresh238a) export CLIP=1; STANCES="0:0:0:0:0:0:0:0" ;;
      *) STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in
      fresh238 | fresh238s) WALKS="$FACING" ;;
      fresh238h | fresh238hs) WALKS="$HELD" ;;
      *) WALKS="$FACING $HELD" ;;
    esac ;;
  fresh239 | fresh239s | fresh239h | fresh239hs | fresh239a)
    # Round 239: the gait of the library facing where it goes, from a slow walk to a run faster than the demo runs,
    # most of it running. fresh239: 19 walks and runs at a steady 0.6583 to 5.5183 m/s, nine of them from 4.3 m/s on,
    # eight that change between walking and running, two of them into a sprint out of a walk, and four a little off
    # straight ahead; fresh239h: with a fixed heading to eight sides walking and running and two that break into a
    # run, to guard. Out of standing as the library stands, with s out of four made stances, and fresh239a both sets
    # out of the aggressive stance of the demo: speeds, times and stances that have not run
    FACING="0.6583:0:1 0.9783:0:1 1.2143:0:1 1.4583:0:1 1.7183:0:1 1.9383:0:1 2.1583:0:1 2.3583:0:1 2.5183:0:1 2.9743:0:1"
    FACING="$FACING 3.4607:0:1 3.9383:0:1 4.3583:0:1 4.5583:0:1 4.7583:0:1 4.9383:0:1 5.1383:0:1 5.3183:0:1 5.5183:0:1"
    FACING="$FACING 1.3083:0:1:4.4683:1.32:2.76 1.8383:0:1:5.3783:1.27:2.71 2.2183:0:1:5.5783:1.39:2.63"
    FACING="$FACING 0.7883:0:1:3.1143:1.37:2.72 5.0183:0:1:1.7583:1.31:2.83 5.4383:0:1:2.0783:1.41:2.65"
    FACING="$FACING 3.6783:0:1:0.8783:1.29:2.55 5.2783:0:1:4.1783:1.34:2.71 2.2783:20:1 5.3383:-12:1 1.5783:-30:1"
    FACING="$FACING 4.8383:18:1"
    HELD="1.3783:90:0 1.5383:-90:0 1.2783:45:0 1.6583:-45:0 1.1583:135:0 1.4783:-135:0 1.4183:180:0 1.8183:0:0"
    HELD="$HELD 3.1583:90:0 3.5183:-90:0 4.3183:45:0 4.7183:-45:0 3.2783:135:0 3.8383:-135:0 4.5183:180:0 5.0783:0:0"
    HELD="$HELD 1.6383:90:0:4.4183:1.35:2.79 1.5143:180:0:3.7583:1.25:2.59"
    case $G in
      *s) STANCES="0.28:0.06:0.05:34:0.04:0.05:14:1 0.33:0.10:0.06:40:0.03:0.08:19:0 0.23:0.08:0.05:25:0.03:0.06:10:0"
        STANCES="$STANCES 0.37:0.06:0.06:52:0.05:0.07:23:1" ;;
      fresh239a) export CLIP=1; STANCES="0:0:0:0:0:0:0:0" ;;
      *) STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in
      fresh239 | fresh239s) WALKS="$FACING" ;;
      fresh239h | fresh239hs) WALKS="$HELD" ;;
      *) WALKS="$FACING $HELD" ;;
    esac ;;
  fresh240 | fresh240h | fresh240n)
    # Round 240: the figure of the demo as the user chose it, out of the fighting stance of the demo as its idle clip
    # (CLIP=fight), walking and running after the clips of demo/recorded_walk.h and demo/recorded_run.h (GAIT=rec),
    # which lead trunk, arms and head (ROOT=0), never walking in its stance (STANCE=0). fresh240: 15 walks and runs at
    # a steady 0.5217 to 5.2217 m/s facing where it goes, five that change between walking and running and three a
    # little off straight ahead; fresh240h: with a fixed heading to eight sides walking and running, to see;
    # fresh240n: the walks of fresh240 with the same clips out of standing as the library stands. Speeds and times
    # that have not run.
    export GAIT=rec STANCE=0 ROOT=0
    STANCES="0:0:0:0:0:0:0:0"
    FACING="0.5217:0:1 0.8417:0:1 1.1317:0:1 1.3717:0:1 1.5517:0:1 1.7617:0:1 1.9817:0:1 2.2417:0:1 2.6817:0:1 3.1217:0:1"
    FACING="$FACING 3.5617:0:1 4.0217:0:1 4.4417:0:1 4.8217:0:1 5.2217:0:1 1.2817:0:1:4.6217:1.34:2.74"
    FACING="$FACING 1.6747:0:1:4.9217:1.26:2.69 4.7217:0:1:1.4817:1.33:2.81 3.2617:0:1:0.9217:1.27:2.57"
    FACING="$FACING 0.7617:0:1:2.9217:1.36:2.73 1.4287:22:1 4.5617:-14:1 2.0617:-28:1"
    HELD="1.3417:90:0 1.4617:-90:0 1.2417:45:0 1.6117:-45:0 1.1217:135:0 1.4417:-135:0 1.3917:180:0 1.7917:0:0"
    HELD="$HELD 3.1847:90:0 3.4917:-90:0 4.2917:45:0 4.6917:-45:0 3.2287:135:0 3.8117:-135:0 4.4917:180:0 5.0417:0:0"
    case $G in
      fresh240h) export CLIP=fight; WALKS="$HELD" ;;
      fresh240n) WALKS="$FACING" ;;
      *) export CLIP=fight; WALKS="$FACING" ;;
    esac ;;
  dev241a)
    # Round 241: the walks of dev240 out of the aggressive stance of the demo as the idle clip (CLIP=1), after the
    # recorded clips (GAIT=rec, ROOT=0) and never walking in its stance (STANCE=0), as the demo has it with that stance
    # chosen, for development
    export CLIP=1 GAIT=rec STANCE=0 ROOT=0
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.45:0:1 0.9:0:1 1.2:0:1 1.6:0:1 2.0:0:1 2.6:0:1 3.0:0:1 3.5:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0"
    WALKS="$WALKS 1.6:30:1 4.8:-20:1 1.6:90:0 1.6:45:0 1.6:180:0 4.8:90:0 1.2:0:1:3.0:1.4:2.9" ;;
  dev241l)
    # Round 241: the walks of dev240 that face where they go, out of the fighting stance of the demo as the idle clip
    # (CLIP=fight), never walking in its stance (STANCE=0), with the gait of the library and no clips of it, for
    # development
    export CLIP=fight STANCE=0
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.45:0:1 0.9:0:1 1.2:0:1 1.6:0:1 2.0:0:1 2.6:0:1 3.0:0:1 3.5:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0"
    WALKS="$WALKS 1.6:30:1 4.8:-20:1 1.2:0:1:3.0:1.4:2.9" ;;
  fresh241 | fresh241h | fresh241n | fresh241a)
    # Round 241: a figure whose stance is its idle clip only (STANCE=0), walking and running after the recorded clips
    # (GAIT=rec, ROOT=0), as fresh240 at speeds and times that have not run. fresh241: out of the fighting stance of the
    # demo (CLIP=fight), 15 walks and runs at a steady 0.5661 to 5.1761 m/s facing where it goes, five that change
    # between walking and running and three a little off straight ahead; fresh241h: with a fixed heading to eight sides
    # walking and running, to see; fresh241n: the walks of fresh241 out of standing as the library stands; fresh241a:
    # out of the aggressive stance of the demo (CLIP=1).
    export GAIT=rec STANCE=0 ROOT=0
    STANCES="0:0:0:0:0:0:0:0"
    FACING="0.5661:0:1 0.7961:0:1 1.0889:0:1 1.3161:0:1 1.5061:0:1 1.7161:0:1 1.9361:0:1 2.1961:0:1 2.6361:0:1 3.0761:0:1"
    FACING="$FACING 3.5161:0:1 3.9761:0:1 4.3961:0:1 4.7761:0:1 5.1761:0:1 1.2389:0:1:4.5761:1.317:2.713"
    FACING="$FACING 1.6483:0:1:4.8761:1.243:2.663 4.6761:0:1:1.4383:1.373:2.783 3.2161:0:1:0.8761:1.293:2.613"
    FACING="$FACING 0.7161:0:1:2.8761:1.337:2.773 1.3861:19:1 4.5161:-17:1 2.0161:-26:1"
    HELD="1.3061:90:0 1.4283:-90:0 1.2061:45:0 1.5783:-45:0 1.0983:135:0 1.4083:-135:0 1.3561:180:0 1.7561:0:0"
    HELD="$HELD 3.1461:90:0 3.4561:-90:0 4.2561:45:0 4.6561:-45:0 3.1961:135:0 3.7761:-135:0 4.4561:180:0 5.0061:0:0"
    case $G in
      fresh241h) export CLIP=fight; WALKS="$HELD" ;;
      fresh241n) WALKS="$FACING" ;;
      fresh241a) export CLIP=1; WALKS="$FACING" ;;
      *) export CLIP=fight; WALKS="$FACING" ;;
    esac ;;
  fresh244k | fresh244l | fresh244h)
    # Round 244: the groups dev244k and dev244l at speeds and times that have not run, with the knees of the faster
    # clip bent 33 degrees farther for GAIT=kick. fresh244k and fresh244l: 15 walks and runs at a steady 0.5223 to
    # 5.1223 m/s facing where it goes, five that change between walking and running and three a little off straight
    # ahead; fresh244h: after the clips of fresh244k with a fixed heading to eight sides, walking and running.
    export ROOT=0
    STANCES="0:0:0:0:0:0:0:0"
    FACING="0.5223:0:1 0.7969:0:1 1.0391:0:1 1.2669:0:1 1.4969:0:1 1.7123:0:1 1.9323:0:1 2.2123:0:1 2.6323:0:1 3.0823:0:1"
    FACING="$FACING 3.5269:0:1 3.9723:0:1 4.3823:0:1 4.7923:0:1 5.1223:0:1 1.2169:0:1:4.5823:1.323:2.747"
    FACING="$FACING 1.6113:0:1:4.8723:1.253:2.651 4.6969:0:1:1.4381:1.369:2.771 3.2723:0:1:0.8969:1.289:2.633"
    FACING="$FACING 0.7323:0:1:2.9123:1.347:2.763 1.3769:21:1 4.5323:-16:1 2.0323:-24:1"
    HELD="1.2981:90:0 1.4613:-90:0 1.1769:45:0 1.5869:-45:0 1.0981:135:0 1.3669:-135:0 1.3181:180:0 1.7623:0:0"
    HELD="$HELD 3.1423:90:0 3.4723:-90:0 4.2423:45:0 4.6169:-45:0 3.2123:135:0 3.7623:-135:0 4.4669:180:0 5.0123:0:0"
    case $G in
      fresh244k) export GAIT=kick KICK=33; WALKS="$FACING" ;;
      fresh244h) export GAIT=kick KICK=33; WALKS="$HELD" ;;
      *) export GAIT=lib; WALKS="$FACING" ;;
    esac ;;
  dev245t | fresh245t)
    # Round 245: a figure with a stance of its own, staggered as stance202.c makes it, whose stance is its idle clip
    # only (STANCE=0), walking and running out of it after the changed clips of dev245s and fresh245s: dev245t for
    # development, fresh245t with a stance, speeds and times that have not run.
    export ROOT=0 STANCE=0 GAIT=style
    case $G in
      dev245t)
        export KICK=26 LIFT=10 TOE=12
        STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1"
        WALKS="1.0:0:1 1.6:0:1 3.2:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0 1.6:90:0 4.8:45:0" ;;
      *)
        export KICK=23 LIFT=11 TOE=14
        STANCES="0.27:0.09:0.06:38:0.03:0.08:16:1"
        WALKS="1.0637:0:1 1.5937:0:1 3.2237:0:1 4.7737:0:1 1.5537:0:1:4.7337:1.319:2.737 4.8337:0:1:1.5737:1.271:2.699"
        WALKS="$WALKS 1.5237:90:0 4.7437:45:0" ;;
    esac ;;
  dev246t)
    # Round 246: the figure of dev245t, with a stance of its own that is its idle clip only (STANCE=0), walking and
    # running out of it after the clips of dev246s, as the demo has its figure from the start, for development
    export ROOT=0 STANCE=0 GAIT=100
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1"
    WALKS="1.0:0:1 1.6:0:1 3.2:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0 1.6:90:0 4.8:45:0" ;;
  dev246s | dev246r)
    # Round 246: the walks and runs of dev245s after the walk of 100STYLE, demo/style_walk.h, and the run of the
    # library recorded (GAIT=100), as the demo has it, for development; dev246r: after the walk and the run of
    # 100STYLE, demo/style_run.h (GAIT=100r). Without the root of the clips (ROOT=0).
    export ROOT=0 GAIT=100
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6:0:1 1.0:0:1 1.6:0:1 2.4:0:1 3.2:0:1 4.0:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0 1.6:30:1"
    WALKS="$WALKS 4.8:-20:1 1.6:90:0 4.8:90:0 1.6:180:0 4.8:45:0"
    case $G in
      dev246r) export GAIT=100r ;;
    esac ;;
  dev245s | dev245m | dev245n)
    # Round 245: the walks and runs of dev244k after clips the library makes itself, changed as style245.h says, see
    # GAIT=style in stance202.c: the knees bent 26, the thighs turned ahead 10 and the toes pointed down 12 degrees
    # farther in the swing in the faster clip and a third of that in the slower one, for development. dev245m: with
    # the marks of the clips 17 ms late, a keyframe; dev245n: 17 ms early.
    export ROOT=0 GAIT=style KICK=26 LIFT=10 TOE=12
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6:0:1 1.0:0:1 1.6:0:1 2.4:0:1 3.2:0:1 4.0:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0 1.6:30:1"
    WALKS="$WALKS 4.8:-20:1 1.6:90:0 4.8:90:0 1.6:180:0 4.8:45:0"
    case $G in
      dev245m) export SHIFT=17 ;;
      dev245n) export SHIFT=-17 ;;
    esac ;;
  fresh245k | fresh245s | fresh245m | fresh245n | fresh245h | fresh245l)
    # Round 245: the groups of development at speeds, times and angles that have not run. fresh245k: after the clips
    # with the knees bent 27 degrees farther; fresh245s: the knees 23, the thighs ahead 11 and the toes down 14 degrees
    # farther; fresh245m and fresh245n: the clips of fresh245s with their marks 21 ms late and 13 ms early; each 15
    # walks and runs at a steady 0.5437 to 5.1537 m/s facing where it goes, five that change between walking and
    # running and three a little off straight ahead. fresh245h: after the clips of fresh245s with a fixed heading to
    # eight sides, walking and running. fresh245l: the walks and runs of fresh245k after the gait of the library as it
    # records it (GAIT=lib).
    export ROOT=0 GAIT=style KICK=23 LIFT=11 TOE=14
    STANCES="0:0:0:0:0:0:0:0"
    FACING="0.5437:0:1 0.8137:0:1 1.0537:0:1 1.2837:0:1 1.5137:0:1 1.7437:0:1 1.9537:0:1 2.2337:0:1 2.6537:0:1 3.1037:0:1"
    FACING="$FACING 3.5437:0:1 3.9937:0:1 4.4037:0:1 4.8137:0:1 5.1537:0:1 1.2337:0:1:4.6037:1.311:2.729"
    FACING="$FACING 1.6237:0:1:4.8837:1.277:2.683 4.7137:0:1:1.4537:1.359:2.791 3.2937:0:1:0.9137:1.301:2.647"
    FACING="$FACING 0.7537:0:1:2.9337:1.363:2.779 1.3937:19:1 4.5537:-14:1 2.0537:-26:1"
    HELD="1.3137:90:0 1.4737:-90:0 1.1937:45:0 1.6037:-45:0 1.1137:135:0 1.3837:-135:0 1.3337:180:0 1.7737:0:0"
    HELD="$HELD 3.1637:90:0 3.4937:-90:0 4.2737:45:0 4.6537:-45:0 3.2337:135:0 3.7837:-135:0 4.4837:180:0 5.0337:0:0"
    WALKS="$FACING"
    case $G in
      fresh245k) export KICK=27 LIFT=0 TOE=0 ;;
      fresh245m) export SHIFT=21 ;;
      fresh245n) export SHIFT=-13 ;;
      fresh245h) WALKS="$HELD" ;;
      fresh245l) export GAIT=lib ;;
    esac ;;
  dev244k | dev244l)
    # Round 244: a figure out of standing as the library stands, walking and running after clips the library makes
    # itself, see GAIT in stance202.c: dev244l after its own gait recorded (GAIT=lib), dev244k after the same with the
    # knees bent farther in the swing (GAIT=kick), facing where it goes from a slow walk to a run, with changes between
    # walking and running, and four with a fixed heading, for development. The gait of the library moves the pelvis
    # (ROOT=0), as the demo has it with clips.
    export ROOT=0
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6:0:1 1.0:0:1 1.6:0:1 2.4:0:1 3.2:0:1 4.0:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0 1.6:30:1"
    WALKS="$WALKS 4.8:-20:1 1.6:90:0 4.8:90:0 1.6:180:0 4.8:45:0"
    case $G in
      dev244k) export GAIT=kick ;;
      *) export GAIT=lib ;;
    esac ;;
  fresh243 | fresh243h | fresh243n | fresh243a)
    # Round 243: the groups of round 241 at speeds and times that have not run, a figure whose stance is its idle clip
    # only (STANCE=0), walking and running after the recorded clips (GAIT=rec, ROOT=0). fresh243: out of the fighting
    # stance of the demo (CLIP=fight), 15 walks and runs at a steady 0.5319 to 5.1419 m/s facing where it goes, five
    # that change between walking and running and three a little off straight ahead; fresh243h: with a fixed heading
    # to eight sides walking and running; fresh243n: the walks of fresh243 out of standing as the library stands;
    # fresh243a: out of the aggressive stance of the demo (CLIP=1).
    export GAIT=rec STANCE=0 ROOT=0
    STANCES="0:0:0:0:0:0:0:0"
    FACING="0.5319:0:1 0.8119:0:1 1.0533:0:1 1.2819:0:1 1.4757:0:1 1.6819:0:1 1.8919:0:1 2.2419:0:1 2.5819:0:1 3.1219:0:1"
    FACING="$FACING 3.4657:0:1 3.9219:0:1 4.4419:0:1 4.8219:0:1 5.1419:0:1 1.1819:0:1:4.6219:1.329:2.741"
    FACING="$FACING 1.5757:0:1:4.9119:1.251:2.649 4.7319:0:1:1.3919:1.367:2.769 3.3019:0:1:0.9257:1.287:2.631"
    FACING="$FACING 0.7619:0:1:2.9419:1.343:2.759 1.4293:21:1 4.5619:-16:1 2.0819:-24:1"
    HELD="1.2793:90:0 1.4419:-90:0 1.1919:45:0 1.5419:-45:0 1.1133:135:0 1.3819:-135:0 1.3319:180:0 1.7319:0:0"
    HELD="$HELD 3.1157:90:0 3.4319:-90:0 4.2219:45:0 4.6319:-45:0 3.2319:135:0 3.7419:-135:0 4.4219:180:0 5.0319:0:0"
    case $G in
      fresh243h) export CLIP=fight; WALKS="$HELD" ;;
      fresh243n) WALKS="$FACING" ;;
      fresh243a) export CLIP=1; WALKS="$FACING" ;;
      *) export CLIP=fight; WALKS="$FACING" ;;
    esac ;;
  dev240)
    # Round 240: the figure of the demo as the user chose it, out of the fighting stance of the demo as its idle clip
    # (CLIP=fight), walking and running after the clips of demo/recorded_walk.h and demo/recorded_run.h (GAIT=rec):
    # facing where it goes from a slow walk to the run of the demo, with changes between walking and running, and
    # four with a fixed heading, for development. It never walks in its stance (STANCE=0): the stance is its idle clip.
    # The clips lead trunk, arms and head, the gait of the library moves the pelvis (ROOT=0).
    export CLIP=fight GAIT=rec STANCE=0 ROOT=0
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.45:0:1 0.9:0:1 1.2:0:1 1.6:0:1 2.0:0:1 2.6:0:1 3.0:0:1 3.5:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0"
    WALKS="$WALKS 1.2:0:1:3.0:1.4:2.9 1.6:30:1 4.8:-20:1 1.6:90:0 4.8:90:0 1.6:180:0 1.6:45:0" ;;
  dev238)
    # Round 238: the figure of the library facing where it goes from a slow walk to a run faster than the demo runs,
    # with changes between walking and running and a little off straight ahead, and four with a fixed heading to
    # guard, for development
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="1.2:0:1 1.6:0:1 2.0:0:1 2.3:0:1 2.6:0:1 3.5:0:1 4.8:0:1 5.2:0:1 5.6:0:1 1.6:0:1:5.2:1.5:3.0 5.2:0:1:1.6:1.5:3.0"
    WALKS="$WALKS 2.0:0:1:5.6:1.4:2.9 2.0:30:1 5.0:-20:1 2.0:90:0 5.2:90:0 5.2:180:0 2.0:45:0" ;;
  norm237)
    # Round 237, a survey: the figure of the library, the reference of every run, at the speeds of the demo, 1.6 m/s
    # walking and 4.8 m/s running, and slowly and in between, facing where it goes and with a fixed heading to eight
    # sides, and changing from a walk to a run and back
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.45:0:1 1.0:0:1 1.6:0:1 3.0:0:1 4.8:0:1 1.6:0:1:4.8:1.5:3.0 4.8:0:1:1.6:1.5:3.0"
    for angle in 0 45 90 135 180 -135 -90 -45; do WALKS="$WALKS 1.6:$angle:0 4.8:$angle:0"; done
    WALKS="$WALKS 1.6:90:0:4.8:1.5:3.0 1.6:180:0:4.8:1.5:3.0" ;;
  dev236 | dev236s | dev236l | dev236ls)
    # Round 236, measured and parked: with a fixed heading in the stance up to fighting speed, STANCE=1.45. dev236: 24
    # walks without a change of the speed, 0.8, 1.1 and 1.4 m/s to eight sides; dev236l: walking in the stance at 1.1
    # m/s to six sides, running off at 3.5 m/s at eight times 0.1 s apart from 1.0 s, back 1.3 s later. Out of the
    # aggressive stance, and with s out of four known made stances that stand within the limits of their joints
    export STANCE=1.45
    case $G in
      *s) STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.35:0:0.10:50:0.03:0.10:20:1"
        STANCES="$STANCES 0.25:0.05:0.04:30:0.02:0.06:10:0" ;;
      *) export CLIP=1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in
      dev236 | dev236s)
        WALKS=""; for speed in 0.8 1.1 1.4; do for angle in 0 45 90 135 180 -135 -90 -45; do
          WALKS="$WALKS $speed:$angle:0"; done; done ;;
      *)
        BASE="1.1:0:0 1.1:60:0 1.1:-90:0 1.1:120:0 1.1:180:0 1.1:-150:0"
        WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
          WALKS="$WALKS $w:3.5:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
    esac ;;
  fresh235 | fresh235s | fresh235l | fresh235ls | fresh235r | fresh235rs)
    # Round 235: with a fixed heading to every side. fresh235: 24 walks and runs without a change of the speed, 0.6245
    # to 4.9125 m/s, and two that face where they go, to guard; the figure walks in its stance up to the speed a figure
    # is made with, as in the demo. fresh235l: walking in the stance (STANCE=1.1) on eight ways, off at 1.6773 m/s at
    # eight times 0.1 s apart from 1.11 s, back 1.31 s later; fresh235r: the same, running off at 3.4585 m/s. Out of
    # the aggressive stance, and with s out of four made stances that stand within the limits of their joints, a foot
    # turned out 24 to 57 degrees: speeds, times and stances that have not run
    case $G in
      *s) STANCES="0.29:0.07:0.05:41:0.03:0.06:13:0 0.36:0.10:0.06:57:0.04:0.08:20:1 0.23:0.11:0.04:24:0.02:0.05:9:1"
        STANCES="$STANCES 0.41:0.06:0.07:49:0.05:0.07:18:0" ;;
      *) export CLIP=1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in
      fresh235 | fresh235s)
        WALKS="0.6245:90:0 0.7615:-90:0 0.8743:45:0 0.9963:-45:0 1.1363:135:0 1.2583:-135:0 1.3893:180:0 1.4743:0:0"
        WALKS="$WALKS 1.5563:70:0 1.6885:-110:0 1.8145:160:0 1.9355:-20:0 2.4525:90:0 2.7135:-90:0 2.9675:45:0"
        WALKS="$WALKS 3.1845:-45:0 3.4215:135:0 3.6763:-135:0 3.8955:180:0 4.1385:0:0 4.3783:65:0 4.5237:-115:0"
        WALKS="$WALKS 4.7435:150:0 4.9125:-30:0 1.3287:0:1 3.7565:0:1" ;;
      *)
        export STANCE=1.1
        case $G in fresh235l | fresh235ls) TO=1.6773 ;; *) TO=3.4585 ;; esac
        BASE="0.6815:90:0 0.7745:-90:0 0.8385:50:0 0.9243:-130:0 0.7155:140:0 0.8943:-40:0 0.3723:25:0 0.4263:-165:0"
        WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
          WALKS="$WALKS $w:$TO:$(echo "1.11 + 0.1 * $i" | bc):$(echo "2.42 + 0.1 * $i" | bc)"; done; done ;;
    esac ;;
  fresh233 | fresh233r | fresh233x | fresh233s | fresh233rs | fresh233xs)
    # Round 233: walking in the stance backward and slanted backward, 127 to 177 degrees from ahead, and two walks to
    # guard, ahead and to the side, out of it at 1.5435 m/s (walking), 3.2685 and 4.5685 m/s (running) at eight times
    # 0.1 s apart from 1.09 s, back 1.32 s later, out of the aggressive stance and out of four made stances, a foot
    # turned out 34 to 73 degrees: speeds, ways, times and stances that have not run
    case $G in
      *s) export STANCE=1.1
        STANCES="0.34:0.08:0.06:47:0.04:0.07:17:0 0.40:0.10:0.05:59:0.05:0.08:21:1 0.31:0.11:0.07:73:0.03:0.06:15:0"
        STANCES="$STANCES 0.27:0.09:0.05:34:0.03:0.07:11:1" ;;
      *) export CLIP=1 STANCE=1.1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    case $G in fresh233 | fresh233s) TO=1.5435 ;; fresh233r | fresh233rs) TO=3.2685 ;; *) TO=4.5685 ;; esac
    BASE="0.7285:127:0 0.8215:-137:0 0.6975:146:0 0.8835:-157:0 0.7355:167:0 0.8095:-177:0 0.6565:21:0 0.7065:-81:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.09 + 0.1 * $i" | bc):$(echo "2.41 + 0.1 * $i" | bc)"; done; done ;;
  fresh231l | fresh231ls | fresh231lw | fresh231lws | fresh231lr | fresh231lrs)
    # Round 231: as fresh230l to fresh230lrs, out of eight other side steps in the stance, four of them 105 degrees or
    # more from ahead, and two other slow walks, at eight times 0.1 s apart from 1.19 s, back 1.31 s later, at speeds
    # that have not run, out of the aggressive stance and three made stances that have not run, a foot turned out 62 to
    # 81 degrees: steered at 0.9385 m/s to the side, walking off at 1.7265 m/s and running off at 3.5865 m/s
    case $G in
      *s) export STANCE=1.1
        STANCES="0.33:0.10:0.06:71:0.04:0.08:19:0 0.38:0.07:0.05:81:0.05:0.06:22:1 0.30:0.11:0.04:62:0.03:0.07:16:1" ;;
      *) export CLIP=1 STANCE=1.1; STANCES="0:0:0:0:0:0:0:0" ;;
    esac
    BASE="0.3645:68:0 0.4065:-74:0 0.4525:88:0 0.4955:-96:0 0.5315:106:0 0.5545:-111:0 0.5065:119:0 0.4685:-124:0"
    case $G in
      fresh231l | fresh231ls) TO=0.9385 ;;
      fresh231lw | fresh231lws) TO=1.7265; BASE="$BASE 0.3815:-18:0 0.4345:162:0" ;;
      *) TO=3.5865; BASE="$BASE 0.3815:-18:0 0.4345:162:0" ;;
    esac
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.19 + 0.1 * $i" | bc):$(echo "2.50 + 0.1 * $i" | bc)"; done; done ;;
  fresh228)
    # Round 228: walking in the aggressive stance with STANCE=1.1 at speeds and to sides that have not run, without a
    # change of the speed
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.2655:0:0 0.3085:45:0 0.3525:-60:0 0.3975:90:0 0.4415:-110:0 0.4825:135:0 0.5285:-155:0 0.5735:180:0"
    WALKS="$WALKS 0.6135:-20:0 0.6575:25:0 0.7005:0:0 0.7465:-40:0 0.7895:65:0 0.8335:-85:0 0.8865:10:0 0.9485:-5:0"
    WALKS="$WALKS 0.9755:0:0 1.0085:-15:0 0.3265:0:1 0.4605:-25:1 0.5915:115:0 0.7235:-140:0 0.8455:170:0 0.2945:-90:0" ;;
  fresh228s)
    # Round 228: walking in four made stances that have not run, the first 12 walks of fresh228: nothing loops with a
    # seam there, and every run stays as it was
    export STANCE=1.1
    STANCES="0.33:0.08:0.05:48:0.03:0.06:17:0 0.26:0.12:0.07:33:0.05:0.09:11:1 0.39:0.07:0.04:66:0.04:0.05:23:1"
    STANCES="$STANCES 0.21:0.10:0.06:27:0.02:0.07:9:0"
    WALKS="0.2655:0:0 0.3085:45:0 0.3525:-60:0 0.3975:90:0 0.4415:-110:0 0.4825:135:0 0.5285:-155:0 0.5735:180:0"
    WALKS="$WALKS 0.6135:-20:0 0.6575:25:0 0.7005:0:0 0.7465:-40:0" ;;
  fresh228l)
    # Round 228: walking in the aggressive stance, running off at 2.8735 m/s and back, at eight times each, as fresh226
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    BASE="0.7345:37:0 0.8165:-51:0 0.7785:83:0 0.8945:-107:0 0.7125:141:0 0.8605:-169:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:2.8735:$(echo "1.12 + 0.1 * $i" | bc):$(echo "2.43 + 0.1 * $i" | bc)"; done; done ;;
  fresh227)
    # Round 227: walking in the aggressive stance with STANCE=1.1 at speeds and to sides that have not run, without a
    # change of the speed
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.2865:0:0 0.4165:30:0 0.5385:-50:0 0.6325:0:0 0.3435:90:0 0.4675:-95:0 0.3195:130:0 0.5015:-145:0"
    WALKS="$WALKS 0.2715:180:0 0.7445:-10:0 0.8695:15:0 0.9715:0:0 0.3645:0:1 0.5545:20:1 0.4455:-35:0 0.6795:40:0"
    WALKS="$WALKS 0.3955:-80:0 0.5865:100:0 0.7215:160:0 0.8185:-170:0 0.2585:60:0 0.6015:-120:0 0.9185:-5:0 1.0335:0:0" ;;
  fresh227s)
    # Round 227: walking in three made stances whose foot behind turns out 59, 61 and 72 degrees and one turned 39, all
    # never run, with STANCE=1.1
    export STANCE=1.1
    STANCES="0.38:0.09:0.06:59:0.04:0.07:19:0 0.42:0.11:0.05:61:0.05:0.08:22:1 0.34:0.10:0.06:72:0.04:0.08:16:0"
    STANCES="$STANCES 0.27:0.08:0.05:39:0.03:0.06:13:1"
    WALKS="0.2865:0:0 0.4165:30:0 0.5385:-50:0 0.6325:0:0 0.3435:90:0 0.4675:-95:0 0.3195:130:0 0.5015:-145:0"
    WALKS="$WALKS 0.2715:180:0 0.7445:-10:0 0.8695:15:0 0.9715:0:0" ;;
  fresh226s | fresh226rs | fresh226xs)
    # Round 226: the same out of three made stances whose foot behind turns out 53, 66 and 78 degrees, and one to
    # guard, 37 degrees, all never run
    export STANCE=1.1
    STANCES="0.36:0.10:0.06:53:0.04:0.08:17:1 0.40:0.11:0.05:66:0.05:0.07:21:0 0.33:0.09:0.07:78:0.04:0.09:15:1"
    STANCES="$STANCES 0.29:0.09:0.05:37:0.03:0.06:12:0"
    case $G in fresh226s) TO=1.6075 ;; fresh226rs) TO=3.3485 ;; *) TO=4.6355 ;; esac
    BASE="0.7185:29:0 0.8435:-43:0 0.7665:71:0 0.9085:-99:0 0.7015:133:0 0.8815:-161:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.07 + 0.1 * $i" | bc):$(echo "2.38 + 0.1 * $i" | bc)"; done; done ;;
  phase224xs)
    # Round 224b: as phase224s, running at 4.8 m/s as the demo
    export STANCE=1.1
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.35:0:0.10:50:0.03:0.10:20:1"
    TO=4.8
    BASE="0.7:180:0 0.8:150:0 0.8:90:0 0.9:-110:0 0.9:0:0 0.8:20:0"
    # The walks of the group in the stance at their speed, the change at eight times 0.1 s apart over a step
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.0 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh224b)
    # Round 224b: changes at speeds that have not run out of six walks in the stance at speeds that have not run, the
    # change at eight times 0.1 s apart over a step, back 1.25 s later; walking at 1.5265 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=1.5265
    BASE="0.7045:165:0 0.8255:135:0 0.7635:100:0 0.9465:-80:0 0.8845:-145:0 0.7325:30:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.05 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh224bs)
    # Round 224b: as fresh224b, the same out of three staggered stances made as stance202.c makes them
    export STANCE=1.1
    STANCES="0.33:0.08:0.06:40:0.05:0.08:17:0 0.42:0.12:0.04:55:0.04:0.06:22:1 0.27:0.05:0.09:35:0.03:0.07:11:1"
    TO=1.5265
    BASE="0.7045:165:0 0.8255:135:0 0.7635:100:0 0.9465:-80:0 0.8845:-145:0 0.7325:30:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.05 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh224br)
    # Round 224b: as fresh224b, running out of it at 3.2965 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=3.2965
    BASE="0.7045:165:0 0.8255:135:0 0.7635:100:0 0.9465:-80:0 0.8845:-145:0 0.7325:30:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.05 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh224brs)
    # Round 224b: as fresh224b, the same out of the staggered stances
    export STANCE=1.1
    STANCES="0.33:0.08:0.06:40:0.05:0.08:17:0 0.42:0.12:0.04:55:0.04:0.06:22:1 0.27:0.05:0.09:35:0.03:0.07:11:1"
    TO=3.2965
    BASE="0.7045:165:0 0.8255:135:0 0.7635:100:0 0.9465:-80:0 0.8845:-145:0 0.7325:30:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.05 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh224bx)
    # Round 224b: as fresh224b, running out of it at 4.6635 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=4.6635
    BASE="0.7045:165:0 0.8255:135:0 0.7635:100:0 0.9465:-80:0 0.8845:-145:0 0.7325:30:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.05 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh224bxs)
    # Round 224b: as fresh224b, the same out of the staggered stances
    export STANCE=1.1
    STANCES="0.33:0.08:0.06:40:0.05:0.08:17:0 0.42:0.12:0.04:55:0.04:0.06:22:1 0.27:0.05:0.09:35:0.03:0.07:11:1"
    TO=4.6635
    BASE="0.7045:165:0 0.8255:135:0 0.7635:100:0 0.9465:-80:0 0.8845:-145:0 0.7325:30:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.05 + 0.1 * $i" | bc):$(echo "2.3 + 0.1 * $i" | bc)"; done; done ;;
  fresh224c)
    # Round 224c: as fresh224b with two walks each ahead, sideways and backward at speeds that have not run, the change
    # at eight times 0.1 s apart from 0.98 s on, back 1.3 s later; walking at 1.5585 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=1.5585
    BASE="0.6955:15:0 0.8565:-40:0 0.7785:85:0 0.9235:-115:0 0.7465:155:0 0.8135:-170:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "0.98 + 0.1 * $i" | bc):$(echo "2.28 + 0.1 * $i" | bc)"; done; done ;;
  fresh224cs)
    # Round 224c: as fresh224c, the same out of three staggered stances made as stance202.c makes them
    export STANCE=1.1
    STANCES="0.36:0.07:0.07:42:0.04:0.09:15:1 0.29:0.11:0.05:52:0.05:0.05:19:0 0.44:0.09:0.06:38:0.03:0.08:24:0"
    TO=1.5585
    BASE="0.6955:15:0 0.8565:-40:0 0.7785:85:0 0.9235:-115:0 0.7465:155:0 0.8135:-170:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "0.98 + 0.1 * $i" | bc):$(echo "2.28 + 0.1 * $i" | bc)"; done; done ;;
  fresh224cr)
    # Round 224c: as fresh224c, running out of it at 3.1885 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=3.1885
    BASE="0.6955:15:0 0.8565:-40:0 0.7785:85:0 0.9235:-115:0 0.7465:155:0 0.8135:-170:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "0.98 + 0.1 * $i" | bc):$(echo "2.28 + 0.1 * $i" | bc)"; done; done ;;
  fresh224crs)
    # Round 224c: as fresh224c, the same out of the staggered stances
    export STANCE=1.1
    STANCES="0.36:0.07:0.07:42:0.04:0.09:15:1 0.29:0.11:0.05:52:0.05:0.05:19:0 0.44:0.09:0.06:38:0.03:0.08:24:0"
    TO=3.1885
    BASE="0.6955:15:0 0.8565:-40:0 0.7785:85:0 0.9235:-115:0 0.7465:155:0 0.8135:-170:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "0.98 + 0.1 * $i" | bc):$(echo "2.28 + 0.1 * $i" | bc)"; done; done ;;
  fresh224cx)
    # Round 224c: as fresh224c, running out of it at 4.5215 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=4.5215
    BASE="0.6955:15:0 0.8565:-40:0 0.7785:85:0 0.9235:-115:0 0.7465:155:0 0.8135:-170:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "0.98 + 0.1 * $i" | bc):$(echo "2.28 + 0.1 * $i" | bc)"; done; done ;;
  fresh224cxs)
    # Round 224c: as fresh224c, the same out of the staggered stances
    export STANCE=1.1
    STANCES="0.36:0.07:0.07:42:0.04:0.09:15:1 0.29:0.11:0.05:52:0.05:0.05:19:0 0.44:0.09:0.06:38:0.03:0.08:24:0"
    TO=4.5215
    BASE="0.6955:15:0 0.8565:-40:0 0.7785:85:0 0.9235:-115:0 0.7465:155:0 0.8135:-170:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "0.98 + 0.1 * $i" | bc):$(echo "2.28 + 0.1 * $i" | bc)"; done; done ;;
  fresh224d)
    # Round 224d: as fresh224c, two walks each ahead, sideways and backward at speeds that have not run, the change at
    # eight times 0.1 s apart from 1.02 s on, back 1.27 s later; walking at 1.6185 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=1.6185
    BASE="0.7265:-10:0 0.8785:45:0 0.8045:-95:0 0.9365:110:0 0.6825:-150:0 0.8335:175:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.02 + 0.1 * $i" | bc):$(echo "2.29 + 0.1 * $i" | bc)"; done; done ;;
  fresh224ds)
    # Round 224d: as fresh224d, the same out of three staggered stances made as stance202.c makes them
    export STANCE=1.1
    STANCES="0.31:0.09:0.08:46:0.04:0.07:14:0 0.39:0.06:0.05:58:0.05:0.08:21:1 0.25:0.13:0.06:33:0.03:0.06:12:1"
    TO=1.6185
    BASE="0.7265:-10:0 0.8785:45:0 0.8045:-95:0 0.9365:110:0 0.6825:-150:0 0.8335:175:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.02 + 0.1 * $i" | bc):$(echo "2.29 + 0.1 * $i" | bc)"; done; done ;;
  fresh224dr)
    # Round 224d: as fresh224d, running out of it at 3.0735 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=3.0735
    BASE="0.7265:-10:0 0.8785:45:0 0.8045:-95:0 0.9365:110:0 0.6825:-150:0 0.8335:175:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.02 + 0.1 * $i" | bc):$(echo "2.29 + 0.1 * $i" | bc)"; done; done ;;
  fresh224drs)
    # Round 224d: as fresh224d, the same out of the staggered stances
    export STANCE=1.1
    STANCES="0.31:0.09:0.08:46:0.04:0.07:14:0 0.39:0.06:0.05:58:0.05:0.08:21:1 0.25:0.13:0.06:33:0.03:0.06:12:1"
    TO=3.0735
    BASE="0.7265:-10:0 0.8785:45:0 0.8045:-95:0 0.9365:110:0 0.6825:-150:0 0.8335:175:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.02 + 0.1 * $i" | bc):$(echo "2.29 + 0.1 * $i" | bc)"; done; done ;;
  fresh224dx)
    # Round 224d: as fresh224d, running out of it at 4.6865 m/s, the aggressive stance
    export CLIP=1 STANCE=1.1
    STANCES="0:0:0:0:0:0:0:0"; TO=4.6865
    BASE="0.7265:-10:0 0.8785:45:0 0.8045:-95:0 0.9365:110:0 0.6825:-150:0 0.8335:175:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.02 + 0.1 * $i" | bc):$(echo "2.29 + 0.1 * $i" | bc)"; done; done ;;
  fresh224dxs)
    # Round 224d: as fresh224d, the same out of the staggered stances
    export STANCE=1.1
    STANCES="0.31:0.09:0.08:46:0.04:0.07:14:0 0.39:0.06:0.05:58:0.05:0.08:21:1 0.25:0.13:0.06:33:0.03:0.06:12:1"
    TO=4.6865
    BASE="0.7265:-10:0 0.8785:45:0 0.8045:-95:0 0.9365:110:0 0.6825:-150:0 0.8335:175:0"
    WALKS=""; for w in $BASE; do for i in 0 1 2 3 4 5 6 7; do
      WALKS="$WALKS $w:$TO:$(echo "1.02 + 0.1 * $i" | bc):$(echo "2.29 + 0.1 * $i" | bc)"; done; done ;;
  shuffle220)
    # Round 220: slow walks backward and diagonally backward in the aggressive stance, for development
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.3:180:0 0.45:180:0 0.4:150:0 0.5:-150:0 0.35:-130:0 0.8:180:0 0.6:90:0" ;;
  shuffle220s)
    # Round 220: the same out of the known stances of dev and fresh202, for development
    STANCES="0.30:0.10:0.07:45:0.04:0.09:13:1 0.40:0.15:0.05:60:0.06:0.05:25:0 0.10:0.05:0.02:15:0:0.03:5:1"
    STANCES="$STANCES 0.25:0.05:0.04:30:0.02:0.06:10:0 0.15:0.10:0:0:0.05:0:0:1 0.35:0:0.10:50:0.03:0.10:20:1"
    WALKS="0.3:180:0 0.45:180:0 0.4:150:0 0.5:-150:0 0.35:-130:0" ;;
  shuffle217)
    # Round 217: slow walks ahead and diagonally ahead in the aggressive stance, and faster and other ways beside them
    export CLIP=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.3:0:0 0.5:0:0 0.7:0:0 0.4:30:0 0.6:-40:0 0.5:0:1 0.7:20:1 1.0:0:0 1.2:0:1 0.6:180:0 0.6:90:0 0.6:-90:0" ;;
  aggro215g)
    # Round 215: the same with the walk of demo/normal_walk.h, see GAIT in stance202.c
    export CLIP=1 GAIT=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6:0:0 1.0:0:1 1.4:0:1 1.4:0:0 1.0:90:0 1.0:-90:0 0.9:180:0 1.0:45:0 1.0:-135:0 2.0:0:1 3.5:0:1" ;;
  walk215)
    # Round 215: the walk of demo/normal_walk.h from the stance of the library
    export GAIT=1
    STANCES="0:0:0:0:0:0:0:0"
    WALKS="0.6:0:0 1.0:0:1 1.4:0:1 1.4:0:0 1.0:90:0 1.0:-90:0 0.9:180:0 1.0:45:0 1.0:-135:0 2.0:0:1 3.5:0:1" ;;
  fresh214)
    # Round 214: walks and runs out of stances of their own and back into them, from every direction
    STANCES="0.27:0.08:0.05:34:0.04:0.06:14:1 0.16:0.11:0.03:16:0.02:0.04:8:0 0.39:0.04:0.06:44:0.03:0.08:21:0"
    STANCES="$STANCES 0.22:0.13:0.02:20:0.01:0.05:10:1 0.33:0.03:0.09:50:0.05:0.07:18:1 0.10:0.07:0.04:10:0.02:0.02:5:0"
    WALKS="1.05:0:0 1.25:0:1 0.95:90:0 1.15:-90:0 0.85:170:0 1.0:-135:0 1.3:30:0 2.6:0:1" ;;
  fresh212)
    # Round 212: six of the ten walks go backward or diagonally backward, where a shin jolted as the back foot lifted
    STANCES="0.21:0.07:0.04:28:0.03:0.05:11:0 0.35:0.06:0.06:38:0.04:0.07:17:1 0.12:0.09:0.03:14:0.02:0.03:6:1"
    STANCES="$STANCES 0.28:0.01:0.07:48:0.05:0.06:20:0 0.43:0.09:0.04:42:0.03:0.09:22:1 0.18:0.11:0.02:22:0.02:0.04:9:0"
    WALKS="0.9:180:0 1.2:150:0 1.0:-150:0 1.3:125:0 0.8:-125:0 1.1:165:0 1.2:0:1 1.0:90:0 1.1:-90:0 0.9:45:0" ;;
  fresh211b)
    STANCES="0.17:0.08:0.04:25:0.03:0.04:9:0 0.33:0.05:0.05:30:0.02:0.07:15:1 0.13:0.10:0.03:12:0.02:0.03:6:1"
    STANCES="$STANCES 0.25:0.03:0.07:42:0.04:0.06:18:0 0.07:0.13:0.02:8:0.01:0.02:4:0 0.41:0.07:0.04:38:0.03:0.09:20:1"
    WALKS="1.15:0:1 0.95:0:0 0.85:165:0 1.05:105:0 1.0:-95:0 1.25:-145:0 0.75:30:0 2.4:0:1" ;;
  fresh211)
    STANCES="0.19:0.06:0.03:15:0.02:0.03:7:1 0.31:0.04:0.07:45:0.05:0.08:19:0 0.11:0.12:0.02:5:0.01:0.02:5:0"
    STANCES="$STANCES 0.29:0.02:0.06:35:0.03:0.05:14:1 0.09:0.15:0.05:20:0.04:0.02:11:0 0.39:0.08:0.03:40:0.02:0.08:18:1"
    WALKS="1.2:0:1 1.0:0:0 0.8:170:0 1.1:95:0 0.9:-85:0 1.3:-150:0 0.7:40:0 2.5:0:1" ;;
  fresh202)
    STANCES="0.25:0.05:0.04:30:0.02:0.06:10:0 0.15:0.10:0:0:0.05:0:0:1 0.35:0:0.10:50:0.03:0.10:20:1"
    STANCES="$STANCES 0.05:0.05:0.08:35:0:0.02:8:0 0:0.20:0.03:10:0.04:0.04:15:1"
    WALKS="1.6:0:1 1.1:0:0 0.9:180:0 1.3:60:0 1.0:-120:0 0.6:-45:0 2.4:0:1 3.0:20:1" ;;
  fresh205)
    STANCES="0.22:0.08:0.03:25:0.03:0.05:12:1 0.32:0.04:0.06:40:0.05:0.08:18:0 0.12:0.12:0:0:0.02:0:0:0"
    STANCES="$STANCES 0.18:0:0.09:55:0:0.04:6:1 0:0.15:0.05:20:0.03:0.02:10:0"
    WALKS="1.2:180:0 0.8:150:0 1.1:-150:0 1.3:120:0 0.9:-100:0 1.5:0:1 1.0:30:0 3.2:0:1" ;;
  *) echo "no set $G"; exit 1 ;;
esac
B=$W/box3d; O=$W/vb/$V; R=$W/res/$V
[ -f "$O/libnebenan.a" ] || { echo "no library of $V"; exit 1; }
# PEAK=1, round 231: what the leg does whose shin jolts hardest after a change of speed, see stance202.c, into
# peak202.<set>.jsonl. It reads the figure itself, so the headers of src have to be those the library was built from:
# for an older state, NB_SRC is a tree of that state.
# HUMAN=1, round 234: whether the poses are ones a person can take, see human234.h, into human202.<set>.jsonl
BIN="$R/stance202"; PEAKS=""
[ -n "$PEAK" ] && { BIN="$R/peak202"; PEAKS="-DPEAK -I$T/src"; }
[ -n "$HUMAN" ] && { BIN="$R/human202"; PEAKS="-DHUMAN"; }
gcc -O2 -DNDEBUG -std=gnu17 $PEAKS $PEAKDEF -o "$BIN" "$M/stance202.c" -I"$T/include" -I"$T/demo" \
  -isystem "$T/extern/box3d/include" -isystem "$B/extern/box3d/src" "$O/libnebenan.a" "$B/extern/box3d/src/libbox3d.a" -lm \
  -lpthread || exit 1
# SPEED=1, round 229: the speeds of stance202.c instead of its measures, into speed202.<set>.jsonl
OUT="$R/stance202.$G.jsonl"
[ -n "$SPEED" ] && OUT="$R/speed202.$G.jsonl"
[ -n "$PEAK" ] && OUT="$R/peak202.$G.jsonl"
[ -n "$HUMAN" ] && OUT="$R/human202.$G.jsonl"
for s in $STANCES; do for w in $WALKS; do echo "$s $w"; done; done |
  xargs -P 4 -L 1 sh -c '"$0" "$1" "$2" '"$G" "$BIN" | sort > "$OUT"
echo "$V $G: $(wc -l < "$OUT") runs"
