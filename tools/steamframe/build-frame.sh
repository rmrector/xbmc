#!/usr/bin/env bash
# Build Kodi (piers-openxr, X11/GLX, OpenXR) as a self-contained Arm64 folder for
# the Steam Frame, inside Valve's Steam Runtime 4 (steamrt4, Debian 13) arm64 SDK.
#
# Run from a Kodi checkout on the Frame (or any aarch64 Linux with podman, or x86 with QEMU binfmt):
#   tools/steamframe/build-frame.sh   # output: build/steamframe/Kodi-SteamFrame-arm64.tar.gz
# Then upload the unpacked "kodi" folder with the SteamOS Devkit Client
# (Runtime: Steam Linux Runtime 4.0 - Arm64, Start Command: kodi-frame.sh).
# The runtime is app ID 4185400: `steam steam://install/4185400`.
# You can also untar it somewhere and add `kodi-frame.sh` to Steam with the desktop,
# then adjust the runtime in Steam.
set -euo pipefail

# "latest" of steamrt/steamrt4/sdk/arm64 = 4.0.20261021.265997 when this was written.
SDK_IMAGE="${STEAM_FRAME_SDK_IMAGE:-registry.gitlab.steamos.cloud/steamrt/steamrt4/sdk/arm64@sha256:70ebbe2516891eab1666844369ec70529ba53a001a0b68010a7fce2c36f4d8d6}"
OPENXR_VERSION=1.1.65
OPENXR_SHA512=50e9149e21f8ee7e9b18367f013ff97ccb4f09da4a23835430eed572e7fadde0d701433773a478348899f47e902ad401486502e5ca64f3052b46774ce4b423c5
INTERNAL_DEPS="CURL NGHTTP2 BROTLI FFMPEG FMT SPDLOG TAGLIB CROSSGUID FSTRCMP FLATBUFFERS EXIV2 PCRE2 LIBDVDCSS LIBDVDNAV LIBDVDREAD"
# Already in the SDK: libasound2, libavahi-client, libbrotli, libcurl4-openssl, libdbus-1,
# libegl, libgl, libfontconfig, libfreetype, libfribidi, libgcrypt20, libgnutls28, libjpeg,
# libpng, libpulse, libsqlite3, libssl, libudev, libva, libxkbcommon, libxmu, libxrandr, libxt, uuid.
APT_PACKAGES="${APT_PACKAGES:-python3-dev gettext gawk gperf swig unzip zip nasm libass-dev
  libbluray-dev libbz2-dev libcdio-dev libdrm-dev libegl1-mesa-dev libgif-dev libglu1-mesa-dev libiso9660-dev liblcms2-dev
  liblzo2-dev libmicrohttpd-dev libnfs-dev libplist-dev libpugixml-dev libsmbclient-dev
  libtinyxml2-dev libtinyxml-dev libudfread-dev libvdpau-dev libunistring-dev libxslt1-dev
  nlohmann-json3-dev zlib1g-dev}"
# Provided by the host/pressure-vessel graphics stack or the Platform; never bundled.
NO_BUNDLE='^(ld-linux|libc\.|libm\.|libdl\.|libpthread|librt\.|libutil\.so|libresolv|libgcc_s|libstdc\+\+|libz\.|libGL|libEGL|libOpenGL|libGLX|libGLdispatch|libX|libxcb|libdrm|libvulkan|libwayland|libasound|libpulse|libudev|libdbus|libssl|libcrypto|libicu)'

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
JOBS="${JOBS:-$(nproc)}"
BINARY_ADDONS="${BINARY_ADDONS:-peripheral.joystick inputstream.adaptive}"

if [ -z "${STEAM_FRAME_IN_CONTAINER:-}" ]; then
  CONTAINER="${CONTAINER:-podman}"
  mkdir -p "$ROOT/build/home"
  case "$CONTAINER" in
    podman*) USER_ARGS=() ;;
    *) USER_ARGS=(-u "$(id -u):$(id -g)") ;;
  esac
  exec "$CONTAINER" run --rm --platform linux/arm64 ${USER_ARGS[@]+"${USER_ARGS[@]}"} \
    -e HOME=/src/build/home -e STEAM_FRAME_IN_CONTAINER=1 -e JOBS -e BUILD_DIR \
    -e KODI_CMAKE_EXTRA -e BINARY_ADDONS -v "$ROOT:/src" -w /src "$SDK_IMAGE" tools/steamframe/build-frame.sh "$@"
fi

SRC=/src
OUT="${BUILD_DIR:-/src/build/steamframe}"
STAGE="$OUT/stage/kodi"
mkdir -p "$OUT" "$STAGE/lib"

if [ "$(id -u)" = 0 ]; then
  apt-get update || true
  # One at a time: the SDK carries patched Steam Runtime builds of some libraries
  # whose -dev package cannot be installed; skip those and report.
  skipped=""
  for p in $APT_PACKAGES; do
    if ! DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
         "$p" > /tmp/apt.log 2>&1; then
      skipped="$skipped $p"
      echo "--- $p failed:"; grep -E "^(E:|The following packages have unmet|  )" /tmp/apt.log | head -8
    fi
  done
  echo "apt packages skipped:${skipped:- none}"
fi

cmake --version | head -1
CMAKE_MIN="$(sed -n 's/^cmake_minimum_required(VERSION \([0-9.]*\)).*/\1/p' "$SRC/CMakeLists.txt" | head -1)"
echo "Kodi needs CMake >= $CMAKE_MIN on Linux (SDK has 3.31.6)"

# OpenXR loader, bundled so the pinned version is the one used.
if [ ! -f "$OUT/openxr/lib/libopenxr_loader.so" ]; then
  curl -fL -o "$OUT/openxr.tar.gz" \
    "https://github.com/KhronosGroup/OpenXR-SDK/archive/refs/tags/release-$OPENXR_VERSION.tar.gz"
  echo "$OPENXR_SHA512  $OUT/openxr.tar.gz" | sha512sum -c -
  mkdir -p "$OUT/openxr-src" && tar -xzf "$OUT/openxr.tar.gz" -C "$OUT/openxr-src" --strip-components=1
  cmake -S "$OUT/openxr-src" -B "$OUT/openxr-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$OUT/openxr" -DCMAKE_INSTALL_LIBDIR=lib -DBUILD_LOADER=ON \
    -DBUILD_API_LAYERS=OFF -DBUILD_TESTS=OFF -DBUILD_CONFORMANCE_TESTS=OFF -DBUILD_SHARED_LIBS=ON
  cmake --build "$OUT/openxr-build" -j "$JOBS" --target install
fi

export CC=gcc-14 CXX=g++-14
command -v "$CXX" > /dev/null || { echo "error: $CXX not found in the SDK image" >&2; exit 1; }
echo "using $CXX"
if [ "$(cat "$OUT/.compiler" 2>/dev/null)" != "$CXX" ]; then
  rm -rf "$OUT/kodi-build" "$OUT/addons-build"
  echo "$CXX" > "$OUT/.compiler"
fi

INTERNAL=""
for dep in $INTERNAL_DEPS; do INTERNAL="$INTERNAL -DENABLE_INTERNAL_$dep=ON"; done

# shellcheck disable=SC2086
cmake -S "$SRC" -B "$OUT/kodi-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -UHAVE_EGLEXTANGLE -DCMAKE_INSTALL_PREFIX=/kodi -DCORE_PLATFORM_NAME=x11 -DAPP_RENDER_SYSTEM=gl \
  -DENABLE_GLX=ON -DENABLE_OPENXR=ON -DENABLE_INTERNAL_OPENXR=ON -DENABLE_INTERNAL_EDGE264MVC=ON -DENABLE_INTERNAL_SWIG=ON -DENABLE_VAAPI=OFF -DENABLE_VDPAU=OFF -DENABLE_TESTING=OFF \
  -DFFMPEG_EXTRA_FLAGS="--enable-libdrm" \
  -DCMAKE_CXX_FLAGS="-DDRM_FORMAT_ABGR16161616=0x38344241u" \
  $INTERNAL ${KODI_CMAKE_EXTRA:-}
cmake --build "$OUT/kodi-build" -j "$JOBS"
DESTDIR="$OUT/stage" cmake --install "$OUT/kodi-build"

# KodiConfig.cmake has the install prefix (/kodi) baked in, but the install is staged.
ln -sfn "$STAGE" /kodi

BENTO4_URL=https://github.com/xbmc/Bento4/archive/refs/tags/1.6.0-641-6-Piers.tar.gz
BENTO4_SHA256=cb5006cd30889238760556e6148f69be34fef4dc48e8d895a9822f805504a5c0
build_addon() {
  local id=$1 url=$2 ref=$3; shift 3
  local src="$OUT/addon-src/$id"
  if [ ! -d "$src/.git" ]; then
    mkdir -p "$OUT/addon-src" && git clone "$url" "$src"
  fi
  git -C "$src" fetch --tags origin "$ref"
  git -C "$src" checkout -f FETCH_HEAD
  cmake -S "$src" -B "$OUT/addons-build/$id" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    -DCMAKE_PREFIX_PATH="$STAGE" -DCMAKE_INSTALL_PREFIX="$STAGE" "$@"
  cmake --build "$OUT/addons-build/$id" -j "$JOBS"
  cmake --install "$OUT/addons-build/$id"
}
for id in $BINARY_ADDONS; do
  case "$id" in
    peripheral.joystick)
      build_addon "$id" https://github.com/xbmc/peripheral.joystick Piers ;;
    inputstream.adaptive)
      if [ ! -f "$OUT/bento4.tar.gz" ]; then
        curl -fL -o "$OUT/bento4.tar.gz" "$BENTO4_URL"
        echo "$BENTO4_SHA256  $OUT/bento4.tar.gz" | sha256sum -c -
      fi
      build_addon "$id" https://github.com/xbmc/inputstream.adaptive Piers \
        -DENABLE_INTERNAL_BENTO4=ON -DBENTO4_URL="$OUT/bento4.tar.gz" ;;
    *) echo "error: no build recipe for add-on $id" >&2; exit 1 ;;
  esac
done

cp -a "$OUT"/openxr/lib/libopenxr_loader.so* "$STAGE/lib/"
install -m 0755 "$HERE/kodi-frame.sh" "$STAGE/kodi-frame.sh"

# Bundle shared libraries the binary and its add-ons need, except system ones.
export LD_LIBRARY_PATH="$STAGE/lib:/usr/lib/aarch64-linux-gnu/samba${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
for _ in 1 2 3; do
  find "$STAGE" -type f \( -name 'kodi-*' -o -name '*.so*' \) | while read -r f; do
    { ldd "$f" 2>/dev/null || true; } | awk '$3 ~ /^\// {print $1, $3}'
  done | sort -u | while read -r name path; do
    if ! [[ "$name" =~ $NO_BUNDLE ]] && [ ! -e "$STAGE/lib/$name" ]; then cp -L "$path" "$STAGE/lib/$name"; fi
  done
done

# Data the bundled libraries expect (kodi-frame.sh sets PYTHONHOME to the install).
PYVER="$(python3 -c 'import sys; print("%d.%d" % sys.version_info[:2])')"
rm -rf "$STAGE/lib/python$PYVER" "$STAGE/lib/spa-0.2" "$STAGE/lib/pipewire-0.3"
cp -a "/usr/lib/python$PYVER" "$STAGE/lib/python$PYVER"
rm -rf "$STAGE/lib/python$PYVER"/{test,idlelib,tkinter,turtledemo,config-$PYVER-*}
for d in spa-0.2 pipewire-0.3; do
  [ -d "/usr/lib/aarch64-linux-gnu/$d" ] && cp -a "/usr/lib/aarch64-linux-gnu/$d" "$STAGE/lib/$d"
done

find "$STAGE" -type f \( -name 'kodi-*' -o -name '*.so*' \) | while read -r f; do
  { ldd "$f" 2>/dev/null || true; } | grep 'not found' | sed "s#^#unresolved in ${f#$STAGE/}:#"
done | sort -u || true

# The steamrt4 runtime ships glibc 2.41; anything newer cannot load there.
newest="$(find "$STAGE" -type f \( -name 'kodi-*' -o -name '*.so*' \) -exec objdump -T {} + 2>/dev/null \
  | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -V | tail -1)" || true
echo "newest GLIBC symbol: ${newest:-none}"
if [ -n "$newest" ] && [ "$(printf '%s\n2.41\n' "$newest" | sort -V | tail -1)" != "2.41" ]; then
  echo "error: needs glibc $newest, the steamrt4 runtime has 2.41" >&2
  exit 1
fi

tar -C "$OUT/stage" -czf "$OUT/Kodi-SteamFrame-arm64.tar.gz" kodi
echo "done: $OUT/Kodi-SteamFrame-arm64.tar.gz"
