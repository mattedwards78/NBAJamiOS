<div align="center">

# NBAJamiOS

**NBA Jam (Xbox 360, 2010) recompiled to native ARM64 and rendered with Metal on an iPhone.**

![Platform](https://img.shields.io/badge/platform-iOS%2026-black)
![CPU](https://img.shields.io/badge/CPU-native%20ARM64-blue)
![Graphics](https://img.shields.io/badge/graphics-direct%20Metal-orange)
![Status](https://img.shields.io/badge/status-experimental-yellow)

</div>

An experimental static recompilation of the retail Xbox 360 release of NBA Jam, built with
[ReXGlue](https://github.com/rexglue/rexglue-sdk). The game's PowerPC code is translated to C++ ahead
of time and compiled for the phone, so no CPU is emulated while it runs. Graphics go to Metal through
the [XeniOS](https://github.com/xenios-jp/XeniOS) renderer.

The iOS app shell, Metal driver glue, runtime patches and tools come from
[NCA14iOS](https://github.com/ibuhs/NCA14iOS) by ibuhs, used with his permission. It also plugs into
[Xenith](https://github.com/ibuhs/Xenith), the one-app library for these ports.

> [!IMPORTANT]
> This repository contains **no game code or assets**: no executable, no generated C++, no disc data.
> You need your own NBA Jam disc image, in the revision below, and your own iOS signing.

## Status

| Area | State |
| --- | --- |
| Boot, menus, matches | Working on macOS (windowed test build) and on an iPhone in Xenith |
| Audio | Correct on iPhone. The macOS test build plays it slow and garbled (iOS uses its own audio driver) |
| Longer sessions | Only a few minutes of play tested so far |

Online features need EA and Xbox LIVE servers and are not available. The touch layout is the
generic one shared by these ports.

## What you need

- An Apple Silicon Mac with Xcode, CMake, Ninja and Python 3.9+
- The [ReXGlue 0.13.1](https://github.com/rexglue/rexglue-sdk/releases/tag/v0.13.1) macOS ARM64 SDK
- The [MoltenVK 1.4.2](https://github.com/KhronosGroup/MoltenVK/releases/tag/v1.4.2) iOS release (the runtime links it)
- A [XeniOS](https://github.com/xenios-jp/XeniOS) iOS build (commit `0761cac`) for the Metal driver
- Your own NBA Jam disc image in the verified revision
- An iPhone on iOS 26 and an iOS development signing identity

### Verified disc revision

| Field | Value |
| --- | --- |
| Title | NBA Jam (USA, Europe), retail disc. Not the XBLA *On Fire Edition* |
| Title ID | `4541094C` |
| Media ID | `72098D69` |
| Executable | `default.xex`, version `0.0.0.2` |

[disc-manifest.json](disc-manifest.json) pins the SHA-256 of `default.xex`; `stage.py` refuses any other revision.

## Build

Everything generated goes into `local/`, which git ignores. Keep it private: it holds the original
executable, the generated C++ and the compiled game code.

### 1. Translate the game code

```sh
rexglue_sdk='/path/to/extracted/rexglue-sdk'
python3 stage.py '/path/to/NBA Jam.iso'
cd local && "$rexglue_sdk/bin/rexglue" codegen nbajam_manifest.toml && cd ..
```

Code generation writes 304 C++ files, with no unresolved branches.

### 2. Build the iOS runtime

The ReXGlue 0.13.1 release libraries target macOS, so the runtime is built from source with
[runtime-patches](runtime-patches) applied. `moltenvk_ios` is the full path of
`static/MoltenVK.xcframework/ios-arm64/libMoltenVK.a` from the MoltenVK package.

```sh
git clone --branch v0.13.1 --recurse-submodules \
  https://github.com/rexglue/rexglue-sdk.git local/rexglue-source
for patch in runtime-patches/*.patch; do
  git -C local/rexglue-source apply "$PWD/$patch" || break
done
moltenvk_ios='/path/to/ios-arm64/libMoltenVK.a'
ios_sdk=$(xcrun --sdk iphoneos --show-sdk-path)
cmake -S local/rexglue-source -B local/rexglue-source/out/build/ios-arm64 -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_MACOSX_BUNDLE=OFF \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_BUILD_TESTS=OFF -DREXGLUE_ENABLE_TRACY=OFF \
  -DIconv_IS_BUILT_IN=OFF -DIconv_LIBRARY="$ios_sdk/usr/lib/libiconv.tbd" \
  -DREXGLUE_IOS_MOLTENVK_LIBRARY="$moltenvk_ios"
cmake --build local/rexglue-source/out/build/ios-arm64 --parallel 8 --target \
  rexapp rexxam rexxbdm rexfilesystem rexapu rexhid rexui rexgpu-xenos-vulkan \
  rexapu-sdl3 rexhid-sdl3 rexui-sdl3
```

The app expects the `.dylib` files in `local/rexglue-source/out/ios-arm64`.

### 3. Build XeniOS and the Metal driver

XeniOS's iOS build needs two things its own build doesn't fetch:

- a native macOS `xenia-shader-cc`, built from a macOS configure of the same tree;
- the Slang compiler (`python3 xenia-build.py slang`) and its data repos (`python3 xenia-build.py fetchdata`).

```sh
cd /path/to/XeniOS
git checkout 0761cac && git submodule update --init --recursive
python3 xenia-build.py slang && python3 xenia-build.py fetchdata
export SLANGC_PATH="$(find .slang -type f -name slangc | head -1)"
mkdir -p build/data_repos/xenia-manager-database/data/game-compatibility   # only checked, not used
cmake -S . -B macos-host-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build macos-host-build --target xenia-shader-cc
cmake -S . -B ios-release-build -G Ninja -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=26.0 -DCMAKE_BUILD_TYPE=Release \
  -DXENIA_IOS_HOST_SHADER_COMPILER="$PWD/macos-host-build/host_tools/xenia-shader-cc" \
  -DXENIA_IOS_COMPATIBILITY_DATA_DIR="$PWD/build/data_repos/xenia-manager-database/data/game-compatibility"
cmake --build ios-release-build --target xenia-gpu-metal xenia-ui-metal xenia-ui xenia-base \
  glslang-spirv fmt snappy xxhash zlib-ng
cd -
XENIOS_SOURCE='/path/to/XeniOS' XENIOS_BUILD='/path/to/XeniOS/ios-release-build' \
REXGLUE_SDK="$rexglue_sdk" metal-driver/build-ios.sh
```

The result is `local/xenios-gpu/ios/librexgpu-xenos-metal.dylib`.

### 4. Build the app

```sh
cmake -S ios-app -B local/build-ios -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -DREXGLUE_SDK="$rexglue_sdk" -DREXGLUE_IOS_SOURCE="$PWD/local/rexglue-source" \
  -DNBAJAM_METAL_DRIVER="$PWD/local/xenios-gpu/ios/librexgpu-xenos-metal.dylib"
cmake --build local/build-ios --parallel 8
```

### Windowed macOS build for testing

`stage.py` also makes `local/` a buildable macOS source tree. Without the Metal driver it runs on
ReXGlue's Vulkan driver through MoltenVK:

```sh
cmake -S local -B local/build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -Drexglue_DIR="$rexglue_sdk/lib/cmake/rexglue"
cmake --build local/build-mac --parallel 10
mkdir -p local/mac-run
local/build-mac/nbajam --app.root="$PWD/local/mac-run" --title.game_root='/path/to/NBA Jam.iso' \
  --gpu.driver=vulkan --ui.fullscreen=false --hid.mnk_mode=true
```

## Install and run

**As its own app:** sign `local/build-ios/nbajam.app`, including the libraries in `Frameworks`, with
your development identity and install it (bundle ID `org.nbajamrecomp.ios`, or set
`-DNBAJAM_BUNDLE_IDENTIFIER`). Copy the disc image to `Documents/NBA Jam.iso` in the app's container,
for example with `xcrun devicectl device copy to ... --domain-type appDataContainer`.

**In Xenith:** clone this repository next to Xenith in a folder named `nba-jam`, build it up to
step 4, and add this entry to Xenith's `games.json`:

```json
{ "id": "nba-jam", "program": "nbajam", "title": "NBA Jam", "genre": "Sports", "year": 2010,
  "artFocus": 0.5, "image": "NBA Jam.iso", "playDisc": 1 }
```

Then follow Xenith's build steps. Its `prepare.py` picks the port up, and a square image at
`local/AppIcon.xcassets/AppIcon.appiconset/` becomes the game's cover.

## Technical notes

### What this port changes

- **Split functions.** Two short wrappers (`0x8234BA18`, `0x8234C0F0`) fall straight into functions
  that other code also branches to (`0x8234BA30`, `0x8234C130`). Codegen folded each target into its
  wrapper, which left 10 branches with no function to go to. [nbajam_manifest.toml](nbajam_manifest.toml)
  declares all four with their sizes.
- **setjmp and longjmp.** The C runtime's `setjmp` (`0x829B5950`) and `longjmp` (`0x829B5630`) are
  mapped to ReXGlue's native jump handling. They were found by the register save and restore
  (`std r13,152(r3)` / `ld r13,152(r7)`), the same buffer layout as NCAA Football 14.
- **No game hooks yet.** [game_fixes.cpp](game_fixes.cpp) is empty. NCAA 14's hooks were tied to its
  own addresses and are not carried over. If an EA-engine problem appears, NCA14iOS's fixes are the
  first place to look.

### Shared parts

The iOS app (touch controls, HUD, settings, RemoteIO audio driver, shader store), the Metal driver
glue and runtime patches 0001–0017 are NCA14iOS's, renamed for this game. See that repository for
how they work.

## Repository layout

| Path | Contents |
| --- | --- |
| [stage.py](stage.py), [tools/](tools) | Disc verification and staging, shader store merging |
| [nbajam_manifest.toml](nbajam_manifest.toml), [disc-manifest.json](disc-manifest.json) | Recompilation manifest and pinned disc hash |
| [game_fixes.cpp](game_fixes.cpp) | Game-specific hooks (none yet) |
| [templates/](templates) | Code generation template |
| [ios-cpu/](ios-cpu), [ios-app/](ios-app) | iOS build of the recompiled code and the app shell |
| [mac-app/](mac-app) | Windowed macOS host for testing |
| [metal-driver/](metal-driver) | Direct Metal graphics driver on the XeniOS renderer |
| [runtime-patches/](runtime-patches) | Patches for the ReXGlue 0.13.1 runtime |
| [third-party/](third-party) | Upstream license notices |

## Credits and license

- [ibuhs](https://github.com/ibuhs): NCA14iOS, which this port is built from, used with permission, and Xenith
- [ReXGlue](https://github.com/rexglue/rexglue-sdk): the recompiler and runtime
- [XeniOS](https://github.com/xenios-jp/XeniOS) and [Xenia](https://xenia.jp): the renderer

The ReXGlue-derived patches and code generation template keep the [upstream license notice](third-party/ReXGlue-LICENSE).
The Metal driver's stand-in headers mirror XeniOS and Xenia interfaces, whose [license notice](third-party/XeniOS-LICENSE) is included.

NBA Jam is the property of its respective owners. This project is not affiliated with or endorsed
by them, ships none of their code or assets, and requires a disc you own.
