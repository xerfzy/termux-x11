# GPU driver for direct display
Vulkan (Mesa Turnip) and OpenGL (Mesa Zink) for a Linux container on a phone with a Qualcomm Adreno GPU. Together with the app of this branch, finished pictures go from the GPU to the screen without being copied by the CPU.

**Tested on one phone only:** OnePlus Nord (Adreno 620), Android 16, a Debian 13 arm64 container in Droidspaces. Other phones, other systems in the container and programs in Termux itself are not tested. There is no ready-built driver yet.

## Files
| File | What |
|---|---|
| `mesa.patch` | The changes to Mesa 26.3.3 |
| `getdebs.py`, `cross.ini.in`, `meson-options.txt` | For building Mesa on a PC |
| `icd.json` | Tells Vulkan programs where the patched driver is |
| `gpu` | Starts a program with the unchanged driver, pictures are copied |
| `gpu-direct` | Starts a program with the patched driver, pictures are not copied. Needs `gpu` |
| `fullscreen.c` | Helper of `gpu-direct --full`, makes the first window cover the screen |

## What the container needs
- Access to the GPU, `/dev/kgsl-3d0`, for the user who starts the programs.
- The display of Termux:X11, with `DISPLAY` set. In Droidspaces: GPU Access and Termux:X11 on, the user in the group `droidspaces-gpu`. `gpu` reads `/run/droidspaces.env` if it is there.
- Debian packages: `libvulkan1 libgl1 libegl1 libdrm2 libexpat1 libstdc++6 libx11-6 libx11-xcb1 libxcb-dri3-0 libxcb-glx0 libxcb-keysyms1 libxcb-present0 libxcb-randr0 libxcb-shm0 libxcb-sync1 libxcb-xfixes0 libxext6 libxshmfence1 libxxf86vm1 libzstd1 zlib1g`, and `gcc libxcb1-dev` to build the helper.

## 1. Build Mesa on a Linux PC
Needs clang, lld, llvm, meson, ninja, bison, flex, glslang, pkg-config, bsdtar and Python with `mako pyyaml packaging`. The two builds take the same source, once unchanged and once patched.

1. Get [`mesa_26.3.3.orig.tar.xz`](https://deb.debian.org/debian/pool/main/m/mesa/mesa_26.3.3.orig.tar.xz) from Debian, SHA-256 `36d5dd6f96244ceb3ab27e93cd20da63c8c57800151d032955d4d7adc81df025`.
2. Put `getdebs.py`, `cross.ini.in`, `meson-options.txt` and `mesa.patch` into an empty work folder. Its path must have no spaces. In it, get the arm64 libraries:
   ```
   mkdir debs sysroot
   python3 getdebs.py
   ln -s usr/lib sysroot/lib
   sed "s|@WORK@|$PWD|g" cross.ini.in > cross.ini
   ```
3. Unpack Mesa twice, patch the second one:
   ```
   mkdir src src-direct
   tar -xf mesa_26.3.3.orig.tar.xz -C src --strip-components=1
   tar -xf mesa_26.3.3.orig.tar.xz -C src-direct --strip-components=1
   patch -p1 -d src-direct < mesa.patch
   ```
4. Build the unchanged one whole, and of the patched one only the Vulkan driver:
   ```
   meson setup build src $(cat meson-options.txt)
   ninja -C build
   DESTDIR=$PWD/inst meson install -C build
   meson setup build-direct src-direct $(cat meson-options.txt) --prefix=/opt/mesa-kgsl-direct
   ninja -C build-direct src/freedreno/vulkan/libvulkan_freedreno.so
   llvm-strip build-direct/src/freedreno/vulkan/libvulkan_freedreno.so
   ```

## 2. Install in the container
As root:
- `/opt/mesa-kgsl`: from `inst/opt/mesa-kgsl` the folder `share`, and from `lib` only `dri`, `libEGL_mesa*`, `libGLX_mesa*`, `libgallium*` and `libvulkan_freedreno.so`.
- `/opt/mesa-kgsl-direct`: the patched `libvulkan_freedreno.so` and `icd.json`.
- The helper: `gcc -O2 -o /opt/mesa-kgsl-direct/fullscreen fullscreen.c -lxcb`
- `gpu` and `gpu-direct` to `/usr/local/bin`, executable.

To undo, delete these two folders and the two scripts.

## 3. Use
```
gpu-direct ./demo           in its own window
gpu-direct --full ./demo    covers the whole screen, also after turning the phone
gpu ./demo                  the old way, pictures are copied
```
Without the app of this branch, use `gpu`.

For the whole phone screen turn on Fullscreen and Hide display cutout in Termux:X11 and hide the extra keys (three-finger swipe down).

## What the patch changes
1. With only the KGSL kernel driver, Mesa leaves out libdrm and with it the code that shares pictures. It is now built in.
2. KGSL does not attach to a picture that the GPU is still drawing it. The driver now waits until it is finished before showing it.
3. Android refuses to pass on the shared memory of a fence, and the next picture in the same message was lost with it. The driver now goes on without that fence.

## Measured
OnePlus Nord, screen at 90 Hz, a simple ray marcher that does not wait for the screen, frames per second. The `gpu` values are single runs.

| Window | `gpu` | `gpu-direct` |
|---|---|---|
| 1280x720 | 67 | 94 to 95 |
| 960x540 | 74 | 194 to 200 |

These show the cost of getting pictures to the screen. A program that is limited by its own drawing gains less.

## Problems
- "no display" right after another program has ended: the display server starts anew when its last program ends. Start the program again.
- Keys held down do nothing: turn on "Prefer scancodes when possible" in the keyboard settings of Termux:X11.

## Licence
The files in this folder are under the MIT licence, see `LICENSE`, `mesa.patch` like Mesa itself. The app is under GPL-3.0.
