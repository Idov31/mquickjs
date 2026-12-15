# Micro QuickJS for Windows kernel drivers

The WDK solution builds a static C library for x64 and ARM64 drivers. The x64
archive targets Windows 10 1507 through Windows 11 25H2. Use Visual Studio 2026 with the matching 10.0.28000
SDK and WDK, the x64 and ARM64 MSVC build tools, and LLVM clang-cl 22.1.6.
The build runs the standard-library generator as an x64 user-mode tool.

## Build

Run from the repository root in a Visual Studio Developer Command Prompt.

```bat
msbuild windows\kernel\mquickjs_kernel.slnx /p:Configuration=Release /p:Platform=x64
msbuild windows\kernel\mquickjs_kernel.slnx /p:Configuration=Release /p:Platform=ARM64
```

Pass `/p:MquickjsClangBin=...` if LLVM is installed outside `%ProgramW6432%\LLVM\bin`.
Each command produces `mquickjs_kernel.lib` and `kernel_smoke.sys` under
`windows/kernel/out/<Platform>/Release/`. To build just the archive, pass
`windows\kernel\mquickjs_kernel.vcxproj` to MSBuild with the same properties.
`/t:Rebuild` rebuilds the host tool and regenerates the atom and ROM headers.

The archive uses clang's kernel mode, stack cookies, and Control Flow Guard.
LLVM 22.1.6 does not implement MSVC's `/Qspectre` switch. The WDK projects for
this port turn off that switch. A consuming driver controls its own compiler
settings.

## Integrate with a driver

Add the repository root and `windows/kernel` to the driver's include paths.
Include `mquickjs_kernel.h` from C or C++. Link the matching archive and the
WDK `libcntpr.lib` runtime support library alongside the normal WDK kernel link
dependencies, including `ntoskrnl.lib` and the WDK stack-cookie support library.

Use `JS_NewContext(arena, arena_size, &mquickjs_kernel_stdlib)` with a driver-owned,
8-byte-aligned arena. The smoke driver uses a 64 KiB nonpaged pool allocation.
Size the arena for the workload, keep it alive until `JS_FreeContext` returns,
and release it using the driver's allocator. Call engine APIs at `PASSIVE_LEVEL`
and serialize access to a context. Run driver-controlled scripts with bounded
input and native call depth. `JS_SetInterruptHandler` can interrupt script
execution at VM polling points. The driver remains responsible for native stack
headroom and work performed by its callbacks.

The kernel standard library includes a `Nidhogg` object. To enable its methods,
set the context opaque pointer to a `MquickjsKernelHost` with a `dispatch`
callback. Method IDs are declared in `mquickjs_nidhogg_methods.h`. Without a
host, methods throw a JavaScript type error. Keep the host and its opaque data
alive until the context is freed.

The embedded library retains the interpreter built-ins, including `Math`,
`JSON`, `RegExp`, typed arrays, and `Date`. The kernel profile omits CLI file
loading, timers, `console`, `print`, `performance`, and the explicit `gc()`
global. Use `JS_SetLogFunc` to route engine diagnostics to driver-owned logging.

## Verify changes

Build the solution for both architectures. The link test compiles a C++ WDM
consumer and links the entire archive with `/KERNEL` and `/NODEFAULTLIB`.
Check the output with `llvm-readobj --file-headers --coff-imports kernel_smoke.sys`.
Expect the matching machine type, native subsystem, and imports from
`ntoskrnl.exe`. `llvm-nm mquickjs_kernel.lib` can confirm the `@feat.00` kernel
flag (`0x40000000`) on each object. Inspect the adapter object with
`llvm-readobj --sections --relocations mquickjs_kernel.obj` for a 64-byte-aligned
ROM section and architecture-appropriate `ADDR64` relocations.

For runtime verification, sign the matching `kernel_smoke.sys` using the test
target's existing driver-signing setup. Copy it to an x64 or ARM64 supported Windows
test target and run the following from an elevated command prompt, using
the full local path to the signed driver.

```bat
sc.exe create MquickjsKernelSmoke type= kernel start= demand binPath= C:\Test\kernel_smoke.sys
sc.exe start MquickjsKernelSmoke
sc.exe stop MquickjsKernelSmoke
sc.exe delete MquickjsKernelSmoke
```

A successful start means `DriverEntry` completed the built-in, syntax-error
recovery, and interruption checks and freed the arena. Repeat on both
architectures. Use `make test` in the upstream GNU build to check for regressions
in the CLI, bytecode, and C API example.

## Apply upstream updates

Keep fork `main` aligned with upstream. Maintain the kernel changes as commits
on top of a known upstream base. To update a published port, replay it on a
fresh branch so the old branch stays available for comparison.

```text
git fetch upstream
git switch -c @feature/windows-kernel-next upstream/HEAD
git cherry-pick <old-base>..<old-port-tip>
git range-diff <old-base>..<old-port-tip> upstream/HEAD..HEAD
```

If `upstream/HEAD` is unset, run `git remote set-head upstream --auto` after
fetching. Resolve shared-source conflicts in the portability hooks and the
standard-library profile. Review new upstream built-ins for host callbacks.
Rebuild both platforms from clean outputs and rerun the verification above.
Generated headers and binaries stay under the ignored `out/` directory.
