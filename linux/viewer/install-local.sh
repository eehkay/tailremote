#!/usr/bin/env bash
# Install the fork alongside the distribution package for the current user.
set -euo pipefail
cd "$(dirname "$0")/../.."
build=.build/omarchy
cmake -S linux -B "$build" -DTR_NATIVE_VIEWER=ON -DTAILREMOTE_VERSION=2.6.0 -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --target tailremote -j "${JOBS:-3}"

app="$HOME/.local/lib/tailremote-omarchy"
bin="$HOME/.local/bin"
apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
install -d "$app" "$bin" "$apps"
install -m755 "$build/tailremote" "$build/tailremote-viewer" "$app/"
install -m755 linux/viewer/tailremote-omarchy "$bin/"
install -m644 linux/viewer/tailremote-omarchy.desktop "$apps/"
echo "Installed TailRemote Omarchy. Run tailremote-omarchy to open the hub."
