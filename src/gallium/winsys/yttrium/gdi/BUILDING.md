# Cross-Compiling Yttrium `viogpu_d3d10.dll` on Linux

This repository builds the Windows Direct3D 10/11 user-mode driver (`viogpu_d3d10.dll`) for Yttrium VirtIO GPU from Linux without MSVC by pairing Meson/Ninja with `zig cc`/`zig c++` (targeting `x86_64-windows-gnu` and `x86-windows-gnu`), `llvm-dlltool`, `llvm-windres`, and Windows SDK/WDK headers.

## Prerequisites

- `meson`, `ninja`, `zig` (>= 0.14), `llvm-dlltool`, `llvm-windres`, `llvm-strip`, `python3-mako`, `python3-yaml`
- Windows 10/11 SDK and WDK include directories (`10.0.26100.0`, providing `d3dkmthk.h`, `d3dkmdt.h`, `d3dumddi.h`, `d3d10umddi.h`)

## Build Outputs

All generated cross-compilation wrappers, Meson build trees, and compiled DLLs live under gitignored `build/`:

- `build/x64/src/gallium/targets/d3d10umd/viogpu_d3d10.dll` (64-bit `System32\viogpu_d3d10.dll`)
- `build/x86/src/gallium/targets/d3d10umd/viogpu_d3d10.dll` (32-bit WOW64 `SysWOW64\viogpu_d3d10.dll`)
- `build/dist/x64/viogpu_d3d10.dll` and `build/dist/x86/viogpu_d3d10.dll` (staged release artifacts)

## Configure and Build (x64)

```bash
WDK=/path/to/microsoft.windows.wdk.x64/c/Include/10.0.26100.0
SDK=/path/to/microsoft.windows.sdk.cpp/c/Include/10.0.26100.0
mkdir -p build/toolchain-x64/lib

llvm-dlltool -m i386:x86-64 \
  -d /usr/lib/zig/libc/mingw/lib-common/api-ms-win-core-synch-l1-2-0.def \
  -l build/toolchain-x64/lib/libsynchronization.a

cat > build/toolchain-x64/cc <<EOF
#!/bin/sh
exec zig cc -target x86_64-windows-gnu -idirafter "$WDK/um" -idirafter "$WDK/shared" -idirafter "$SDK/shared" -idirafter "$SDK/um" -L"$PWD/build/toolchain-x64/lib" "\$@"
EOF
cat > build/toolchain-x64/cxx <<EOF
#!/bin/sh
exec zig c++ -target x86_64-windows-gnu -idirafter "$WDK/um" -idirafter "$WDK/shared" -idirafter "$SDK/shared" -idirafter "$SDK/um" -L"$PWD/build/toolchain-x64/lib" "\$@"
EOF
printf '#!/bin/sh\nexec zig ar "$@"\n' > build/toolchain-x64/ar
printf '#!/bin/sh\nexec llvm-windres --target=x86_64-w64-mingw32 "$@"\n' > build/toolchain-x64/windres
chmod +x build/toolchain-x64/{cc,cxx,ar,windres}

cat > build/toolchain-x64/cross.ini <<EOF
[binaries]
c = '$PWD/build/toolchain-x64/cc'
cpp = '$PWD/build/toolchain-x64/cxx'
ar = '$PWD/build/toolchain-x64/ar'
strip = '/usr/bin/llvm-strip'
windres = '$PWD/build/toolchain-x64/windres'

[built-in options]
c_args = ['-Wno-error']
cpp_args = ['-Wno-error']
c_link_args = ['-static-libgcc']
cpp_link_args = ['-static-libgcc', '-static-libstdc++']

[host_machine]
system = 'windows'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
EOF

meson setup build/x64 . \
  --cross-file build/toolchain-x64/cross.ini \
  --buildtype=release \
  -Dgallium-drivers=virgl \
  -Dgallium-yttrium=true \
  -Dgallium-d3d10umd=true \
  -Dgallium-d3d10-dll-name=viogpu_d3d10 \
  -Dopengl=false -Dglx=disabled -Degl=disabled -Dgles1=disabled -Dgles2=disabled \
  -Dvulkan-drivers= -Dzlib=disabled -Dzstd=disabled -Dllvm=disabled \
  -Dshared-glapi=disabled -Dmicrosoft-clc=disabled -Dc_std=c11

ninja -C build/x64 src/gallium/targets/d3d10umd/viogpu_d3d10.dll
```

## Configure and Build (x86 WOW64)

Repeat the x64 setup into `build/toolchain-x86` and `build/x86` with:

- `llvm-dlltool -m i386`
- `zig cc -target x86-windows-gnu` and `llvm-windres --target=i686-w64-mingw32`
- `cpu_family = 'x86'` and `cpu = 'i686'`
- `-include` a compatibility header guarded by `#if defined(__i386__) && !defined(_MSC_VER) && __has_builtin(_InterlockedIncrement64)` defining `_InterlockedIncrement64` via `__atomic_add_fetch` (working around MinGW `winbase.h` skipping its inline helper under `-fms-extensions`).

## Regression Tests

Host unit test for vertex upload span arithmetic:

```bash
cc -O2 -Wall -Wextra -Werror \
  -Isrc/gallium/winsys/yttrium/gdi \
  src/gallium/winsys/yttrium/gdi/tests/yttrium_vertex_span_test.c \
  -o build/yttrium_vertex_span_test && ./build/yttrium_vertex_span_test
```

Windows guest regression binaries (run inside Windows against Yttrium hardware):

```bash
zig c++ -target x86_64-windows-gnu -O2 -static \
  src/gallium/targets/d3d10umd/tests/sliding_window_vb.cpp \
  -ld3d11 -ld3dcompiler_47 -o build/dist/tests/sliding_window_vb_x64.exe

zig c++ -target x86-windows-gnu -O2 -static \
  src/gallium/targets/d3d10umd/tests/sliding_window_vb.cpp \
  -ld3d11 -ld3dcompiler_47 -o build/dist/tests/sliding_window_vb_x86.exe

zig c++ -target x86_64-windows-gnu -O2 -static \
  src/gallium/targets/d3d10umd/tests/d2d_ink_repro.cpp \
  -ld3d11 -ldxgi -ld2d1 -o build/dist/tests/d2d_ink_repro_x64.exe
```
