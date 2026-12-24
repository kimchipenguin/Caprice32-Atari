#!/bin/zsh
# usage: hatari_run.sh <name> <dir> <prg> <script> [hatari options...]
# Boots a 14 MB Falcon (TOS 4.04, VGA) with <dir> as drive C:, auto-starts
# <prg>, then runs <script>: lines "sleep N", "shot NAME", "key SCANCODE" (held 0.6 s),
# "down SCANCODE", "up SCANCODE" (hex scancodes, e.g. 0x1c = Return).
name=$1 dir=$2 prg=$3 script=$4; shift 4
S=${0:A:h}/..; out=$S/test/shots; mkdir -p $out
tmp=$(mktemp -d /tmp/cap32XXXX)   # Hatari cannot save to paths with spaces
fifo=$tmp/hatari.fifo
# NOAUTO=1: no --auto (the drive's own NEWDESK.INF starts the program)
autoopt=(--auto "C:\\$prg"); [[ -n $NOAUTO ]] && autoopt=()
H=${HATARI_HOME:-$S/test/.hatari-home}; mkdir -p $H
HOME=$H hatari --machine falcon --tos /Users/miajaap/Documents/ST/TOS404.IMG \
  -s 14 --monitor ${MONITOR:-vga} -d $dir $autoopt --cmd-fifo $fifo \
  --sound off --fast-boot on --confirm-quit off --conout 2 --statusbar off \
  --log-level error "$@" > $out/$name.log 2>&1 &
pid=$!
for i in {1..50}; do [[ -p $fifo ]] && break; sleep 0.2; done
while read -r cmd arg; do
  case $cmd in
    sleep) sleep $arg;;
    shot) echo "hatari-debug screenshot $tmp/$name-$arg.png" > $fifo; sleep 1; mv $tmp/$name-$arg.png $out/ 2>/dev/null;;
    key) echo "hatari-event keydown $arg" > $fifo; sleep 0.6; echo "hatari-event keyup $arg" > $fifo; sleep 0.3;;
    down) echo "hatari-event keydown $arg" > $fifo; sleep 0.1;;
    up) echo "hatari-event keyup $arg" > $fifo; sleep 0.1;;
    dbg) echo "hatari-debug $arg" > $fifo; sleep 1;;
  esac
done < $script
echo "hatari-debug quit" > $fifo
for i in {1..25}; do kill -0 $pid 2>/dev/null || break; sleep 0.2; done
kill $pid 2>/dev/null; rm -rf $tmp
echo "--- $name"; tr -d '\033' < $out/$name.log | strings | grep -v '^$' | tail -20
