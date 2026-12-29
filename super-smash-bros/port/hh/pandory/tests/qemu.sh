# sourced by the tests: runs a program built for the cabinet on this PC, with the cabinet's own libraries (SDL 2.0.7)
PDX=${PDX:-/opt/pandorydx}; PORT=${PORT:-$(cd "$(dirname "$0")/../../.." && pwd)}; T=${T:-$PORT/build/test}; mkdir -p "$T"
[ -d "$PDX/ports/.sysroot/lib" ] || { mkdir -p "$PDX/ports/.sysroot"; ln -sfn "$PDX/libraries_from_pandoradx" "$PDX/ports/.sysroot/lib"; }
box() { # box <seconds> <program> [args]: the device's SDL has no "dummy" sound
    s=$1; shift
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=/dev/null timeout "$s" qemu-arm-static -L "$PDX/ports/.sysroot" \
        -E LD_LIBRARY_PATH="$PDX/libraries_from_pandoradx" "$@"
}
