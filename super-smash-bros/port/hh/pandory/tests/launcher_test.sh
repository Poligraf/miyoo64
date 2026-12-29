#!/bin/sh
# The real launcher on a pretend card, the game under qemu (binfmt), without a ROM: it must say so, end on a button and on a
# stop, pass the exit code on, and set up the sound. amixer is a stand-in that notes its arguments.
. "$(dirname "$0")/qemu.sh"
R=0
run() { # name keys stop-after
    D="$T/card-$1"; rm -rf "$D"; mkdir -p "$D/pandory/ssb64" "$D/bin"
    cp "$PORT/build/pandory/ssb64" "$D/pandory/ssb64/SmashBros"; : > "$D/pandory/ssb64/debug"
    sed "s|/media/usb0|$D|" "$PORT/hh/pandory/dist/ssb64.sh" > "$D/launch.sh"
    printf '#!/bin/sh\necho "$*" >> "%s/amixer.txt"\n[ "$1" = cget ] && echo "  : values=3,3"\nexit 0\n' "$D" > "$D/bin/amixer"; chmod +x "$D/bin/amixer"
    PATH="$D/bin:$PATH" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=/dev/null QEMU_LD_PREFIX="$PDX/ports/.sysroot" \
        QEMU_SET_ENV="LD_LIBRARY_PATH=$PDX/libraries_from_pandoradx" SSB64_TESTKEYS="$2" sh "$D/launch.sh" > "$D/out.txt" 2>&1 &
    L=$!
    i=0; while ! grep -q "FAILED: No Super" "$D/pandory/ssb64/ssb64.log" 2>/dev/null && [ $i -lt 100 ]; do sleep 0.1; i=$((i + 1)); done
    [ -n "$3" ] && { sleep 0.3; G=$(ps -eo pid,args | grep "$D\|./SmashBros" | grep qemu | awk '{print $1}'); for g in $G; do
        [ "$(readlink /proc/$g/cwd)" = "$(readlink -f "$D/pandory/ssb64")" ] && kill -TERM "$g"; done; }
    i=0; while kill -0 $L 2>/dev/null && [ $i -lt 100 ]; do sleep 0.1; i=$((i + 1)); done
    if kill -0 $L 2>/dev/null; then echo "FAIL $1: still running after 10 s"; R=1
        for g in $(ps -eo pid,args | grep SmashBros | grep qemu | awk '{print $1}'); do [ "$(readlink /proc/$g/cwd)" = "$(readlink -f "$D/pandory/ssb64")" ] && kill -9 "$g"; done; return; fi
    wait $L; rc=$?
    for w in "SmashBros exit code: 1 " "AUDIODEV=internal" "mixer 3,3" "display: "; do grep -q "$w" "$D/pandory/ssb64/ssb64.log" || { echo "FAIL $1: no \"$w\" in the log"; R=1; }; done
    grep -q "Playback Path" "$D/amixer.txt" || { echo "FAIL $1: the sound was not set up"; R=1; }
    [ $rc = 1 ] || { echo "FAIL $1: exit code $rc"; R=1; }
    echo "$1: ended, exit code $rc"
}
run button "40:4+,45:4-" ""
# as it ships, without the file "debug": the same end, and no log
D="$T/card-button"; rm -f "$D/pandory/ssb64/debug" "$D/pandory/ssb64/ssb64.log"
PATH="$D/bin:$PATH" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=/dev/null QEMU_LD_PREFIX="$PDX/ports/.sysroot" \
    QEMU_SET_ENV="LD_LIBRARY_PATH=$PDX/libraries_from_pandoradx" SSB64_TESTKEYS="40:4+,45:4-" timeout 20 sh "$D/launch.sh" > "$D/out.txt" 2>&1; rc=$?
[ $rc = 1 ] && [ ! -e "$D/pandory/ssb64/ssb64.log" ] && echo "no log: ended, exit code 1" || { echo "FAIL without debug: exit code $rc, $(ls "$D/pandory/ssb64")"; R=1; }
run stop "" yes
[ $R = 0 ] && echo "launcher ok" || echo "launcher FAILED"; exit $R
