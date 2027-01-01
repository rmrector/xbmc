# Kodi in VR (OpenXR)

Optional OpenXR support for headsets: Kodi's video, subtitles and GUI are submitted as compositor
layers, with per-eye output for SBS/TAB 3D and controller input as a virtual gamepad.

It is off by default. Builds without `ENABLE_OPENXR=ON` are unchanged. VR starts only with the
`--vr` command-line flag. The only difference from the normal build guides
is the CMake options below, so follow the guide for your platform and add them.

| Target | Status | Graphics |
|---|---|---|
| Windows PC VR (SteamVR, streamed to a Steam Frame, others untested) | Works | D3D11 |
| Steam Frame standalone (Arm64 Linux) | Works | OpenGL via EGL |
| Quest 2/3 (Android APK) | Barely tested with Lepton | OpenGL ES |

## Windows

Follow [README.Windows.md](./README.Windows.md) (prerequisites, source, environment), and
add the OpenXR options when configuring:

```
cmake -G "Visual Studio 18 2026" -A x64 -T host=x64 -DENABLE_OPENXR=ON -DENABLE_INTERNAL_OPENXR=ON -DENABLE_INTERNAL_EDGE264MVC=ON <path-to-xbmc>
cmake --build . --config Release
```

`ENABLE_INTERNAL_EDGE264MVC` enables [edge264-mvc](https://github.com/jens-duttke/edge264-mvc) to decode MVC 3D in MKV/MP4 files.
`ENABLE_INTERNAL_OPENXR` downloads and builds the Khronos loader and installs `openxr_loader.dll`
next to the executable. Use a Visual Studio generator that matches your installation (see the
Windows guide). Run with the SteamVR (or another OpenXR) runtime active:

```
kodi.exe --vr
```

## Steam Frame (native Arm64, standalone)

Kodi is built for Valve's **Steam Linux Runtime 4.0 - Arm64** and started by Steam.

1. Build in the Steam Runtime 4 arm64 SDK container. Run it in a Kodi checkout on the Frame, or on
   any aarch64 Linux with podman (or x86 with QEMU binfmt):
   ```
   tools/steamframe/build-frame.sh
   ```
   Output: `build/steamframe/Kodi-SteamFrame-arm64.tar.gz`. Useful variables: `CONTAINER`
   (default `podman`), `JOBS`, `BINARY_ADDONS` (default `peripheral.joystick inputstream.adaptive`)
   and `KODI_CMAKE_EXTRA`.
2. Unpack it. The `kodi` folder is self-contained and has the OpenXR loader and its libraries.
3. Install the runtime on the Frame: `steam steam://install/4185400`.
4. Add `kodi-frame.sh` to Steam, either with the SteamOS Devkit Client (runtime *Steam Linux
   Runtime 4.0 - Arm64*, start command `kodi-frame.sh`), or as a non-Steam shortcut and then set
   the compatibility runtime in the shortcut properties. Change maximum resolution to 1080p while you are there.

`tools/steamframe/kodi-frame.sh` sets the environment and runs `kodi-x11 --vr --gl-interface=egl -p`
(EGL is needed for hardware decoding; remove the flag for GLX). Stderr logs go to `~/kodi-logs/`.
It runs in portable mode, putting all running data in `kodi/share/kodi/portable_data/`
of the unpacked archive.

The joystick add-on is needed for controller input: Kodi's VR gamepad is a virtual
joystick that uses `peripheral.joystick`'s button map, as on Android.

It includes [edge264-mvc](https://github.com/jens-duttke/edge264-mvc) to decode MVC 3D in MKV/MP4 files.

## Quest 2/3 (Android)

_Barely tested with Lepton on Steam Frame._

Follow [README.Android.md](./README.Android.md) and pass the OpenXR options to the Kodi
configure step (section 7, "Build Kodi"):

```
make -C tools/depends/target/cmakebuildsys CMAKE_EXTRA_ARGUMENTS="-DENABLE_OPENXR=ON -DENABLE_INTERNAL_OPENXR=ON"
```

then build and `make apk` as in the guide. OpenXR builds make the launcher activity
(`Splash`) immersive, add the head-tracking feature and the runtime broker `<queries>`, and
bundle `libopenxr_loader.so`. Sideload with `adb install`, and read `adb logcat -s Kodi`.

## Notes

- Everything above needs a runtime that implements OpenXR 1.0 or later; the loader is loaded at
  run time and Kodi falls back to the desktop window if none is found.
