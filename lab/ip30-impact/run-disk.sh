#!/bin/sh
# Copy next to iris.toml, nvram.bin, flash.bin and netbsd-xiri.chd.
set -eu
ulimit -c 0
cd "$(dirname "$0")"
if [ -f iris.sha256 ]; then
    # The qualified IMPACT build can draw even and odd scanlines in parallel.
    export IRIS_MGRAS_ENGINES=${IRIS_MGRAS_ENGINES:-2}
fi
if [ -z "${XIRI_IRIS:-}" ] && [ -f iris.sha256 ]; then
    # IMPACT test images are timed with the matching GR4 JIT build.
    read -r expected < iris.sha256
    for binary in ../../emulators/iris-xiri-*/accelerated/iris; do
        [ -x "$binary" ] || continue
        if [ "$(sha256sum "$binary" | cut -d' ' -f1)" = "$expected" ]; then
            XIRI_IRIS=$binary
            break
        fi
    done
    if [ -z "${XIRI_IRIS:-}" ]; then
        echo 'Matching IMPACT build missing. Set XIRI_IRIS to the IRIS executable.' >&2
        exit 1
    fi
fi
if [ -z "${XIRI_IRIS:-}" ]; then
    for binary in ../../emulators/iris-xiri-4d7666d9/accelerated/iris \
        ../../emulators/iris-ip30-jit-08e53ba7/iris ../../octane-fill/emulator/iris; do
        if [ -x "$binary" ]; then
            XIRI_IRIS=$binary
            break
        fi
    done
fi
unset IRIS_CHD_DIFF_DIR
# The IRIS environment registry renamed the negative switch to IRIS_IDLE.
export IRIS_NO_IDLE=1 IRIS_IDLE=0
exec "${XIRI_IRIS:-iris}" --config iris.toml "$@"
