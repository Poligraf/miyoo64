#!/bin/sh
# Super Smash Bros. launcher for Pandory DX. Lives in <card>/roms_pandory/scripts/; the game is in <card>/pandory/ssb64/.
BIN_NAME="SmashBros"
GAME_DIR=""
for DIR in \
    "/media/usb0/pandory/ssb64" \
    "/media/sdcard/pandory/ssb64" \
    "/mnt/sdcard/pandory/ssb64" \
    "/media/mmcblk1p1/pandory/ssb64"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; break; fi
done
if [ -z "$GAME_DIR" ]; then echo "ERROR: Could not find ${BIN_NAME}" >&2; exit 1; fi
cd "$GAME_DIR" || exit 1
for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    echo performance > "$GOV" 2>/dev/null
done
# No log, unless an empty file named "debug" is in the game folder: then ssb64.log, new at every start, with timing lines.
if [ -e "${GAME_DIR}/debug" ] || [ -n "$SSB64_DEBUG" ]; then LOG="${GAME_DIR}/ssb64.log"; else LOG=/dev/null; fi
C=/sys/devices/system/cpu/cpu0/cpufreq
echo "governor: $(cat $C/scaling_governor 2>/dev/null), cpu $(cat $C/scaling_cur_freq 2>/dev/null) of $(cat $C/cpuinfo_max_freq 2>/dev/null) kHz, cores $(cat /sys/devices/system/cpu/online 2>/dev/null)" > "$LOG"
echo "stack limit: $(ulimit -s), $(grep -E 'MemAvailable|MemFree' /proc/meminfo 2>/dev/null | head -1)" >> "$LOG"
# Sound: the stock sound setup first, then the stock card. SDL's "default" can be busy and the game would be mute.
[ -x /usr/bin/av_config_hp.sh ] && /usr/bin/av_config_hp.sh --set-playback internal >/dev/null 2>&1
amixer cset name='Playback Path' 'HP' >/dev/null 2>&1
AUDIODEV=internal; export AUDIODEV
HOLD=""; for P in $(fuser /dev/snd/pcmC*p 2>/dev/null); do case "$P" in *[!0-9]*) continue;; esac; HOLD="$HOLD $P($(cat /proc/$P/comm 2>/dev/null))"; done
echo "audio: /tmp/alsa_device.cfg = $(cat /tmp/alsa_device.cfg 2>/dev/null), AUDIODEV=$AUDIODEV, card held by:${HOLD:- nobody}, mixer $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"
# The graphics chip at full speed (the system keeps it at 200 of 480 MHz), and as it was when the game ends, also when it is
# stopped (the trap: this script goes on after it).
trap : TERM INT HUP
CLOCKS=""
for D in /sys/class/devfreq/*; do
    [ -e "$D/governor" ] || continue
    WAS="$(cat "$D/governor" 2>/dev/null)"
    CLOCKS="$CLOCKS $D=$WAS"
    echo performance > "$D/governor" 2>/dev/null
    echo "clock: ${D##*/}: $WAS -> $(cat "$D/governor" 2>/dev/null) $(cat "$D/cur_freq" 2>/dev/null) Hz" >> "$LOG"
done
# SSB64_CARD: the card that is searched for the ROM. Other switches (add them before ./"$BIN_NAME"): see README.txt.
# The log goes through a pipe: the card is slow to write, and the game must not wait for it.
RC="/tmp/ssb64.rc.$$"
{
    trap : TERM INT HUP
    HOME="$GAME_DIR" SSB64_CARD="${GAME_DIR%/pandory/ssb64}" \
        ./"$BIN_NAME" "$@" 2>&1
    echo $? > "$RC"
} | { trap '' TERM INT HUP; cat >> "$LOG"; }   # it outlives the game, or the game's last lines would find nobody
EXIT_CODE="$(cat "$RC" 2>/dev/null)"; EXIT_CODE="${EXIT_CODE:-1}"; rm -f "$RC"
for D in $CLOCKS; do echo "${D##*=}" > "${D%=*}/governor" 2>/dev/null; done
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
[ "$EXIT_CODE" = 137 ] && dmesg 2>/dev/null | grep -iE "out of memory|killed process" | tail -3 >> "$LOG"
unset BIN_NAME GAME_DIR DIR GOV LOG C HOLD P D WAS CLOCKS RC
exit "$EXIT_CODE"
