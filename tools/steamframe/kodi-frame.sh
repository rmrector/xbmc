#!/usr/bin/env bash
# Start command for Kodi on the Steam Frame. Steam must launch this (Devkit
# Client or a non-Steam shortcut) so SteamVR sees an app it started.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$HERE" || exit 1

export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export KODI_HOME="$HERE/share/kodi"
export KODI_BIN_HOME="$HERE/lib/kodi"
export PYTHONHOME="$HERE"
export SPA_PLUGIN_DIR="$HERE/lib/spa-0.2"
export PIPEWIRE_MODULE_DIR="$HERE/lib/pipewire-0.3"

mkdir -p "$HOME/kodi-logs"
exec "$HERE/lib/kodi/kodi-x11" --vr --gl-interface=egl -p "$@" 2> "$HOME/kodi-logs/kodi-stderr.log"
