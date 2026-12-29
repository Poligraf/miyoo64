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
# The log (ssb64.log, rewritten at every start). Make an empty file "nolog" in the game folder to stop it.
LOG="${GAME_DIR}/ssb64.log"
if [ -e "${GAME_DIR}/nolog" ]; then LOG=/dev/null; fi
echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null) $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)" > "$LOG"
echo "stack limit: $(ulimit -s), $(grep -E 'MemAvailable|MemFree' /proc/meminfo 2>/dev/null | head -1)" >> "$LOG"
echo "volume: mixer at $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"
# SSB64_CARD: the card that is searched for the ROM. SSB64_VOLUME: percent, until VOLUME is changed in the menu.
HOME="$GAME_DIR" \
SSB64_CARD="${GAME_DIR%/pandory/ssb64}" \
SSB64_VOLUME=10 \
    ./"$BIN_NAME" "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
unset BIN_NAME GAME_DIR DIR GOV LOG
exit "$EXIT_CODE"
