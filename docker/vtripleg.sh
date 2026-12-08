#!/bin/sh
set -eu

build_dir=/opt/lexibox/build
mkdir -p "$build_dir"
if [ ! -f "$build_dir/.dependencies-installed" ]; then
    if ! command -v apt-get >/dev/null 2>&1; then
        printf '%s\n' 'LexiBox requires a Debian or Ubuntu base with apt-get.' >&2
        exit 1
    fi
    apt-get update
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build qt6-base-dev qt6-qpa-plugins \
        fonts-dejavu-core fonts-noto-core fonts-noto-cjk \
        xvfb xauth x11vnc novnc websockify openbox tzdata util-linux
    touch "$build_dir/.dependencies-installed"
fi

cmake -S /workspace -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$build_dir" --parallel 2
ctest --test-dir "$build_dir" --output-on-failure --verbose

if ! id -u lexibox >/dev/null 2>&1; then
    useradd --create-home lexibox
fi
install -d -o lexibox -g "$(id -gn lexibox)" /data
export XDG_DATA_HOME=/data
export LEXIBOX_BIN="$build_dir/lexibox"
exec runuser -u lexibox -- /bin/sh /workspace/docker/desktop.sh
