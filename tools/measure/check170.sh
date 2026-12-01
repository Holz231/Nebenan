#!/bin/bash
# check170.sh state group [nudges]: legs167.py, gait155.py and steer162.py on one variant of build.sh (built with
# lab101.c and "-DLAB_BEND") at each nudge, default 0 1 2 3 percent, into <state>_n<p>, for compare170.py. A run that is
# there already is kept. The groups as in check167.sh, and fresh167, fresh169, fresh172, fresh174, fresh175,
# fresh177, fresh178, fresh179, fresh182, fresh183, fresh184, fresh185, fresh186, fresh188, fresh189, fresh191,
# fresh192, fresh193, fresh194, fresh195, fresh197, fresh199, fresh203, fresh207, fresh208, fresh211, fresh211b,
# fresh212 and fresh214 for the fresh sets of those rounds.
. "$(dirname "$0")/common.sh"
case $2 in
  dev1) SETS="h1 h2 h5 h6 h9 h10";;
  dev2) SETS="h11 h12 h13 h14 h15 h29";;
  fresh167) SETS="h186 h187 h188 h189";;
  fresh169) SETS="h190 h191 h192 h193";;
  fresh172) SETS="h194 h195 h196 h197";;
  fresh174) SETS="h198 h199 h200 h201";;
  fresh175) SETS="h202 h203 h204 h205";;
  fresh177) SETS="h206 h207 h208 h209";;
  fresh178) SETS="h210 h211 h212 h213";;
  fresh179) SETS="h214 h215 h216 h217";;
  fresh182) SETS="h218 h219 h220 h221";;
  fresh183) SETS="h222 h223 h224 h225";;
  fresh184) SETS="h226 h227 h228 h229";;
  fresh185) SETS="h230 h231 h232 h233";;
  fresh186) SETS="h234 h235 h236 h237";;
  fresh188) SETS="h238 h239 h240 h241";;
  fresh189) SETS="h242 h243 h244 h245";;
  fresh191) SETS="h246 h247 h248 h249";;
  fresh192) SETS="h250 h251 h252 h253";;
  fresh193) SETS="h254 h255 h256 h257";;
  fresh194) SETS="h258 h259 h260 h261";;
  fresh195) SETS="h262 h263 h264 h265";;
  fresh197) SETS="h266 h267 h268 h269";;
  fresh199) SETS="h270 h271 h272 h273";;
  fresh203) SETS="h274 h275 h276 h277";;
  fresh207) SETS="h278 h279 h280 h281";;
  fresh208) SETS="h282 h283 h284 h285";;
  fresh211) SETS="h286 h287 h288 h289";;
  fresh211b) SETS="h290 h291 h292 h293";;
  fresh212) SETS="h294 h295 h296 h297";;
  fresh214) SETS="h298 h299 h300 h301";;
  *) echo "check170.sh state group [nudges], group: dev1, dev2 or fresh<round>, see the case above"; exit 1;;
esac
for k in ${3:-0 1 2 3}; do
  v=$1_n$k
  mkdir -p "$W/res/$v" && cp "$W/res/$1/lab101" "$W/res/$v/lab101" || exit 1
  [ -f "$W/res/$v/steer162.$2.json" ] && continue
  for tool in legs167 gait155 steer162; do
    env -u START NUDGE=$k python3 -I "$M/$tool.py" $v $SETS > "$W/res/$v/$tool.$2.txt" 2>&1 ||
      { echo "$tool failed on $v"; exit 1; }
    mv "$W/res/$v/$tool.json" "$W/res/$v/$tool.$2.json" || exit 1
  done
done
