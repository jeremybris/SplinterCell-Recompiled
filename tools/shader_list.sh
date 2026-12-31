#!/bin/bash
# Records the kinds of draw the game makes into src/game/shader_list.inc and its vertex programs into vertex_programs.inc, in copies of the
# build under out/sweep/21 to 24, 4 at a time. What earlier runs left in analysis/list stays in the list.
#   tools/shader_list.sh play <seconds> <seed> <level>...           plays about in levels, another way for each seed
#   tools/shader_list.sh script <seconds> <level or -> <script>...  input scripts, from the start page or in a level
#   tools/shader_list.sh write                                      puts what was recorded into the list, then build
# After a change to PixelKey, FixedKey or PsoKey in sdk/runtime/gpu the lines no longer fit: empty analysis/list, record again
cd "$(dirname "$0")/.." || exit 1
here=$(cygpath -m "$PWD"); n=0; L=analysis/list; mkdir -p $L
run() {  # name, seconds, level, script
    local slot=$((n % 4 + 21)); n=$((n + 1))
    XBE_SHADER_LIST="$here/$L/$1.txt" NOBUILD=1 SC_NO_MOVIES=1 SLOT=$slot WINDOW=1 LINES_OUT=1 \
        bash tools/test.sh "sl-$1" "$2" "$3" "$4" > "analysis/sl-$1.out" 2>&1 &
    [ $((n % 4)) = 0 ] && wait
}
what=$1; shift
case $what in
play) secs=$1; seed=$2; shift 2
    for l in "$@"; do python -P tools/roam.py "$secs" "$seed-$l" > "$L/$l-$seed.pad"; run "$l-$seed" "$secs" "$l" "$L/$l-$seed.pad"; done; wait ;;
script) secs=$1; l=${2#-}; shift 2
    for s in "$@"; do run "s-$(basename "$s" .txt)$l" "$secs" "$l" "$s"; done; wait ;;
write) ;;
*) sed -n 2,7p "$0"; exit 1 ;;
esac
cat $L/*.txt 2>/dev/null | tr -d '\r' | LC_ALL=C sort -u > $L.all
if [ "$what" = write ]; then
    sed 's/.*/"&",/' $L.all > src/game/shader_list.inc
    cat $L/*.programs | tr -d '\r' | LC_ALL=C sort -u | sed 's/$/,/' > src/game/vertex_programs.inc   # where the game keeps those it used
fi
echo "$(wc -l < $L.all) kinds of draw recorded, $(wc -l < src/game/shader_list.inc) in the list"
