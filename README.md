# MetalGearSolidHDiOS

**Metal Gear Solid HD Collection for Xbox 360, statically recompiled to native ARM64, with an iOS app that has never been built or run.**

> [!WARNING]
> **This is an unfinished, half-ass port, and it is not tested.** Work stopped on 2026-12-20. The complete iOS app was never built, and nothing here has ever run on an iPhone. On a Mac all three games start and draw correctly in the parts that were looked at, and that is all that is known. Expect things to be broken. Nothing more is planned.

ReXGlue translates the collection's executables. The app is meant to read levels, movies and sound from the player's own two disc images. This repository contains the build scripts, host code and patches. Keep the images, generated sources, compiled app, signing material and shader recordings private.

## Contents

[Status](#status) · [What was not tested](#what-was-not-tested) · [How it works](#how-it-works) · [What you need](#what-you-need) · [Build](#build) · [Technical notes](#technical-notes) · [Repository layout](#repository-layout) · [License](#license)

## Status

Everything below was seen on an Apple Silicon Mac, muted, in short scripted sessions.

| Part | What was seen on the Mac |
| --- | --- |
| iPhone | **Nothing.** The build was stopped near its beginning and has never finished |
| Collection menu | Opens and starts Metal Gear Solid 2 |
| Metal Gear Solid 2: Sons of Liberty | Title, menus, a new game, the opening, the first codec call, the Tanker's deck. A test command opened levels of the Tanker and some of the Plant; in many of them the player was outside the level, so they show little |
| Metal Gear Solid 3: Snake Eater | Title, menus, part of the opening. A test command opened the first jungle area, the Survival Viewer and a few more areas |
| Peace Walker | Title, menus, a new game, the training on the beach, comic scenes and the start of the first mission. Started directly, not from the collection's menu |
| Metal Gear and Metal Gear 2: Solid Snake | Translated and listed in Metal Gear Solid 3's menu. **Never started** |
| Discs | The hashes of all executables on both discs verified |

Frame rates on the Mac were 51 to 60 FPS in Metal Gear Solid 2 and up to 60 FPS in Peace Walker. With many other programs busy on the same Mac they were often between 15 and 40 FPS. They say nothing about a phone.

## What was not tested

- **The iOS app, in any way:** whether it finishes building, starts, is fast enough, fits in memory, or comes back after being minimized. The touch controls, the settings panel and the **Switch Game** row have not been tried in this app.
- The two MSX games.
- Saving, and loading a save after a restart.
- Going back to the collection's menu from a game, and choosing Peace Walker in that menu.
- Sound by ear: every test ran muted.
- Any chapter or mission played through, boss fights, co-op and online modes.
- The pause that stops rendering while the app is in the background, and the **Background shader compilation** switch.
- Whether the crashes seen in Metal Gear Solid 2 on the Mac can happen in normal play (see [Level changes](#level-changes)).

Only a small part of the shaders was recorded, so new scenes would pause while theirs are built.

## How it works

```mermaid
flowchart LR
  D1[Disc 1 image] --> V[Verify and stage]
  D2[Disc 2 image] --> V
  V --> M[Menu]
  V --> S2[Metal Gear Solid 2]
  V --> S3[Metal Gear Solid 3 and the MSX games]
  V --> PW[Peace Walker]
  M & S2 & S3 & PW --> R[ReXGlue] --> A[One ARM64 app]
  A --> X[XeniOS Metal renderer]
```

| Component | Role |
| --- | --- |
| CPU | ReXGlue 0.13.1 translates PowerPC functions ahead of time |
| GPU | The Metal driver translates Xbox 360 shaders and records pipelines |
| System | The patched runtime handles guest memory, files and input. RemoteIO plays sound on iOS |

## What you need

Use an Apple Silicon Mac with Xcode, the iPhoneOS SDK, CMake 3.25 or later, Ninja, Python 3, the ReXGlue 0.13.1 ARM64 SDK, MoltenVK and a Release Ninja build of XeniOS. The Metal driver requires iOS 26 or later. Use your own development signing identity and provisioning profile.

### Verified disc revisions

| Title ID | Media ID | Version | Disc |
| --- | --- | --- | --- |
| 4B4E0840 | 34C740C3 | 0.0.0.4 | 1 of 2 (menu, Metal Gear Solid 2 and 3) |
| 4B4E083C | 64B881AA | 0.0.0.9 | 2 of 2 (Peace Walker) |

[disc-manifest.json](disc-manifest.json) pins the executable hashes.

## Build

Run from the project root. Use a private working directory under `local/`. The steps up to the Mac build were used; the iOS app's build (step 4) never finished.

### 1. Translate the game code

Put both images in one folder.

```sh
rexglue_sdk='/path/to/extracted/rexglue-sdk'
python3 stage.py /path/to/folder-with-both-images
for program in mgshd mgs2 mgs3 mgspw; do
  (cd local && "$rexglue_sdk/bin/rexglue" codegen ${program}_manifest.toml) || exit 1
done
```

`stage.py` verifies both discs and extracts the executables.

### 2. Build the iOS runtime

The released ReXGlue 0.13.1 libraries target macOS, so the runtime is built from source with the [runtime patches](runtime-patches) applied. Set `moltenvk_ios` to the full path of `static/MoltenVK.xcframework/ios-arm64/libMoltenVK.a` in the MoltenVK package.

```sh
git clone --branch v0.13.1 --recurse-submodules \
  https://github.com/rexglue/rexglue-sdk.git local/rexglue-source
for patch in runtime-patches/*.patch; do
  git -C local/rexglue-source apply "$PWD/$patch" || exit 1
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

The app expects the finished `.dylib` files in `local/rexglue-source/out/ios-arm64`.

### 3. Build the Metal driver

Build XeniOS for iOS first. The driver applies the [renderer patches](metal-driver/patches) to local copies of the affected source files. When Xcode has replaced the SDK version the XeniOS build was configured with, the scripts use the installed SDK.

```sh
XENIOS_SOURCE='/path/to/XeniOS' \
XENIOS_BUILD='/path/to/XeniOS/ios-release-build' \
REXGLUE_SDK="$rexglue_sdk" \
  metal-driver/build-ios.sh
```

The result is `local/xenios-gpu/ios/librexgpu-xenos-metal.dylib`.

### 4. Build the app (never finished)

```sh
cmake -S ios-app -B local/build-ios -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=18.0 \
  -DCMAKE_BUILD_TYPE=Release -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -DREXGLUE_SDK="$rexglue_sdk" -DREXGLUE_IOS_SOURCE="$PWD/local/rexglue-source" \
  -DMGSHD_METAL_DRIVER="$PWD/local/xenios-gpu/ios/librexgpu-xenos-metal.dylib"
cmake --build local/build-ios --parallel 8
```

Recorded shaders go in `local/shader-store/` before configuring, one pair of files for each title ID (`4B4E0840` and `4B4E083C`). The app looks for `Metal Gear Solid HD Collection.iso` and `Metal Gear Solid HD Collection Disc 2.iso` in its Documents folder. Sign the libraries in `mgshd.app/Frameworks` and then the app with your own profile for `org.mgshdrecomp.ios`.

### Windowed macOS build for testing

```sh
REXGLUE_SDK="$rexglue_sdk" sh metal-driver/build-mac.sh
cmake -S local -B local/build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DREXGLUE_RECOMP_OPTIMIZATION=O1 \
  -Drexglue_DIR="$rexglue_sdk/lib/cmake/rexglue"
cmake --build local/build-mac --parallel 8
cp local/xenios-gpu/librexgpu-xenos-metal.dylib local/build-mac/
mkdir -p local/mac-run
(cd local/build-mac && MGSHD_DISC1='/path/to/Disc 1.iso' MGSHD_DISC2='/path/to/Disc 2.iso' \
  ./mgshd --app.root="$PWD/../mac-run" --gpu.driver=metal --apu.mute=true \
  --ui.fullscreen=false --hid.shared_pads=true --kernel.headless=true)
```

`MGSHD_ENTRY=mgs2.xex`, `mgs3.xex` or `mgs_pw.xex` starts a game without the menu. `MGSHD_INPUT=<file>` attaches a scripted gamepad ([input_script.cpp](mac-app/input_script.cpp)), and `MGSHD_STAGE=<file>` opens levels by name ([stage_command.h](mac-app/stage_command.h)).

## Technical notes

### Four programs in one app

Disc 1 has a menu, `mgs2.xex` and `mgs3.xex`; disc 2's `default.xex` is Peace Walker, under a title ID of its own. All four load at the same address, so each game is a library that exports one function. The menu starts a game with `XamLoaderLaunchTitle`, which the runtime only records. [title_switch.cpp](title_switch.cpp) supplies that call, and the host then ends the running program and starts the next one. The MSX games are DLLs that Metal Gear Solid 3 loads.

The menu contains pages for Peace Walker that the Xbox 360 release leaves out. [game_fixes.cpp](game_fixes.cpp) shows them when disc 2 is there.

### A codec call that never went on

The first codec call of Metal Gear Solid 2 stayed on one line. The sound library watches the play position of a short ring, and the host asked for four blocks at once, so the position went once around between two looks. Requests are now spaced 5 ms apart in all four programs ([common_fixes.h](common_fixes.h)), and the call plays through.

### Peace Walker's start

[game_fixes_mgspw.cpp](game_fixes_mgspw.cpp) has two fixes. The loading thread could reach its gate before the main thread had closed it, and the main thread then waited for ever on a black screen. Two system calls that only newer dashboards have returned their own argument, which the game took for an error, and it then read through an empty pointer.

### Level changes

While the test command opened one level after another, Metal Gear Solid 2 crashed five times. Four crashes were in the same function (`sub_82629AF0`), reading a model that was not there. They are put down to the command, which opened levels of the Plant without that chapter's shared data, but that was not proven. In the fifth, the music player read a track without data; such a track now counts as ended, and a log line reports it ([game_fixes_mgs2.cpp](game_fixes_mgs2.cpp)). The line has not appeared since, so it is not known whether the fix is needed in normal play.

### Waiting and thread names

Each program's Direct3D check for the GPU sleeps instead of spinning, and a thread's name is dropped when it arrives before the thread has started, which made other ports abort.

### Runtime patches

| Patch | Purpose |
| --- | --- |
| [0001](runtime-patches/0001-darwin-vm-region.patch) | Memory region queries on Darwin |
| [0002](runtime-patches/0002-ios-runtime-build.patch) | Build the runtime libraries for iPhoneOS |
| [0003](runtime-patches/0003-ios-metal-presentation.patch) | Present through the UIKit window's Metal layer |
| [0004](runtime-patches/0004-ios-guest-memory.patch) | Guest memory backing on iOS |
| [0005](runtime-patches/0005-stream-large-disc-images.patch) | Read large disc images in chunks when a whole-file mapping fails |
| [0006](runtime-patches/0006-ios-gpu-timing.patch) | GPU timing for the HUD |
| [0007](runtime-patches/0007-sdl-display-pixel-density.patch) | Selectable output pixel density |
| [0008](runtime-patches/0008-integer-resolve-destinations.patch) | Correct integer-format render-target copies |
| [0009](runtime-patches/0009-readback-size-limit.patch) | `gpu.xenos.readback_resolve_max_kb` |
| [0010](runtime-patches/0010-idle-yield-sleep.patch) | Idle workers sleep instead of spinning |
| [0011](runtime-patches/0011-guest-memory-uploads-at-submission-start.patch) | `gpu.vulkan.upload_guest_memory_at_submission_start` |
| [0012](runtime-patches/0012-pause-gpu-while-inactive.patch) | Stop GPU work while the app is not active |
| [0013](runtime-patches/0013-resolve-to-texture.patch) | `gpu.xenos.resolve_to_texture` |
| [0014](runtime-patches/0014-no-placeholder-pipelines.patch) | No render-thread stalls for shader compilation |
| [0015](runtime-patches/0015-reset-gpu-ring-on-initialization.patch) | Reset both GPU ring positions when a ring is initialized again |
| [0016](runtime-patches/0016-memexport-readback-changed-words.patch) | Copy back only the words a shader export changed |
| [0017](runtime-patches/0017-stream-large-packages.patch) | Read large STFS packages in chunks when a whole-file mapping fails |

Patches 0008, 0009 and 0011–0016 apply to the Vulkan fallback.

## Repository layout

| Path | Contents |
| --- | --- |
| `ios-app/`, `ios-cpu/` | UIKit host, controls, audio and CPU build (not tested) |
| `mac-app/` | Windowed test host, scripted SDL gamepad and level command |
| `metal-driver/` | Renderer adapter, patches and build scripts |
| `tools/`, `templates/` | Disc verification, shader merging and registration template |
| `local/` | Ignored private build files |

## License

The runtime patches and registration template retain the [ReXGlue license](third-party/ReXGlue-LICENSE). The driver headers mirror XeniOS and Xenia interfaces and retain their [license notice](third-party/XeniOS-LICENSE). The games and their assets belong to their respective owners.
