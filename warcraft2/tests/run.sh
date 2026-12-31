#!/bin/sh
# Compile and run the tests: run.sh [directory of the game data] [test...]
# They need the full version of the game and its map files. Without names everything runs, the matches over the network too.
# Pictures and output of the tests are in build/.
here=$(cd "$(dirname "$0")" && pwd)
data=${1:-$here/../DOS}
[ $# -gt 0 ] && shift
[ -d "$data" ] || { echo "no game data in $data"; exit 1; }
data=$(cd "$data" && pwd)
mkdir -p "$here/build" && cd "$here/build" || exit 1
flags="-std=c23 -I. -I.. $(pkg-config --cflags --libs sdl3 sdl3-net) -lm"
export data flags

# the tests have their own main, and for the search of the local network a computer has to hear itself
sed 's/^#define SDL_MAIN_USE_CALLBACKS.*//' ../../war2.c > engine.c
awk '{ print } /NET_SendDatagram\(n->lan, nullptr, NET_PORT, question/ {
	print "{ static NET_Address *lo; if (!lo) { lo = NET_ResolveHostname(\"127.0.0.1\"); NET_WaitUntilResolved(lo, 1000); } NET_SendDatagram(n->lan, lo, NET_PORT, question, sizeof(question)); }"
}' engine.c > engine_lan.c

cat > one.sh <<'END'
rm -rf "$1.dir" "$1"; mkdir -p "$1.dir"
cc -g -O1 -fsanitize=address,undefined ../$1.c -o "$1" $flags > "$1.log" 2>&1 || { echo "FAILED  $1 (does not compile, see build/$1.log)"; exit 1; }
[ "$1" = computers ] && args="25 9000 1"
(cd "$1.dir" && "../$1" "$data" $args) > "$1.log" 2>&1
code=$?
if [ $code -ne 0 ] || grep -q 'FAIL\|no spot\|runtime error' "$1.log" || ! grep -q 'failed 0\|0 failed' "$1.log"; then
	echo "FAILED  $1 (exit $code, see build/$1.log)"; exit 1
fi
echo "ok      $1"
END

names=$*
if [ -z "$names" ]; then names=$(cd .. && ls *.c | sed 's/\.c$//' | grep -v '^net_'); network=1; fi
jobs=$(getconf _NPROCESSORS_ONLN); [ "$jobs" -gt 2 ] && jobs=$((jobs - 1))
bad=0
printf '%s\n' $names | xargs -P "$jobs" -n 1 sh one.sh || bad=1
[ -z "$network" ] && exit $bad

for t in net_match net_battle net_menus net_allies net_saved net_lobby; do cc -O2 ../$t.c -o $t $flags > $t.log 2>&1 || { echo "FAILED  $t (does not compile)"; bad=1; } & done; wait

# four computers play the same match, the game may not differ
match() { # name ticks
	"./$1" "$data" host "$data/MUTTON.PUD" 4 0 "$2" > "$1.0.log" 2>&1 &
	sleep 2
	for i in 1 2 3; do "./$1" "$data" join - 4 $((i % 2)) "$2" > "$1.$i.log" 2>&1 & sleep 0.3; done
	wait
	if python3 -I ../net_compare.py "$1.0.log" "$1.1.log" "$1.2.log" "$1.3.log" > "$1.log" 2>&1; then echo "ok      $1"; else echo "FAILED  $1 (see build/$1.log)"; bad=1; fi
}
matches() { bad=0; match net_match 3000; match net_battle 2000; return $bad; }


# three players with chat, alliances and saved matches, the second program goes on with the match which the first one has saved
group() { # name for the logs, program, the two clients, arguments behind the role
	program=$2 log=$1 role2=$3 role3=$4; shift 4
	"./$program" "$data" host "$@" > "$log.0.log" 2>&1 & sleep 2
	"./$program" "$data" "$role2" "$@" > "$log.1.log" 2>&1 & sleep 1
	"./$program" "$data" "$role3" "$@" > "$log.2.log" 2>&1 &
	wait
	if [ "$(cat "$log".[012].log | grep -c 'failed 0')" = 3 ] && ! grep -q 'runtime error' "$log".[012].log && python3 -I ../net_compare.py "$log.0.log" "$log.1.log" "$log.2.log" > "$log.log" 2>&1; then echo "ok      $log"; else echo "FAILED  $log (see build/$log.*.log)"; bad=1; fi
}
groups() { bad=0; group net_allies net_allies anna bert allies; group net_watch net_allies anna bert watch; group net_saved net_saved neu anna; group net_lobby net_lobby anna bert; return $bad; }

matches & matches=$! # they use other ports than the menus
groups & groups=$!

# the menus: one opens a game, two others join it by address and by search
./net_menus "$data" host > net_menus.0.log 2>&1 & sleep 9
./net_menus "$data" join > net_menus.1.log 2>&1 & sleep 2
./net_menus "$data" lan > net_menus.2.log 2>&1
wait $matches || bad=1
wait $groups || bad=1
wait
if [ "$(cat net_menus.?.log | grep -c 'failed 0')" = 3 ]; then echo "ok      net_menus"; else echo "FAILED  net_menus (see build/net_menus.*.log)"; bad=1; fi
exit $bad
