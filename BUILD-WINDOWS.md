# Building Digitribe.vst3 on Windows

## 1. Install once
[Visual Studio Community](https://visualstudio.microsoft.com/vs/community/). In the installer tick:
- **Desktop development with C++** (compiler, CMake)
- under Individual components: **C++ Clang Compiler for Windows** and **MSBuild support for LLVM (clang-cl)**
- **Git for Windows** (CMake uses it to download JUCE)

## 2. Unzip
Use a short path such as `C:\dev\digitribe-vst`: Windows dislikes long ones.

## 3. Build
Open **Developer PowerShell for VS** from the Start menu.

```powershell
cd C:\dev\digitribe-vst
```

Configure: read `CMakeLists.txt` and create a Visual Studio project in `build\`.
`-S .` = sources are here, `-B build` = put generated files there,
`-T ClangCL` = compile with Clang, because the firmware uses GCC syntax (`__attribute__`)
that Microsoft's compiler rejects. The first run downloads JUCE.

```powershell
cmake -S . -B build -T ClangCL
```

Compile. `--config Release` = optimised (a Debug build is far too slow for audio),
`--target Digitribe_VST3` = only the plugin, not the tests.

```powershell
cmake --build build --config Release --target Digitribe_VST3
```

## 4. Install
Run this in a PowerShell opened **as administrator**, from the same folder.
`-Recurse` copies the whole `.vst3`, which is a folder, not a single file.

```powershell
Copy-Item -Recurse -Force "build\Digitribe_artefacts\Release\VST3\Digitribe.vst3" "C:\Program Files\Common Files\VST3\"
```

Rescan plugins in your DAW. Digitribe appears as an instrument by Sk0ll0 Tek.

## If it fails
Copy the **first** line containing `error`, not the last: the rest usually follows from it.

## Using it
- Screen starts in the boot menu: turn a dial, press PLAY.
- The pattern follows your DAW's play button and tempo.
- Right-click a button or pad to keep it held (for SHIFT, MENU or a step).
- The DAW project saves your Digitribe project. WRITE/LOAD and SD samples don't work.
- One instance per DAW.

## Licence
AGPL-3.0-or-later (see `LICENSE`). If you give someone the plugin, give them the source too.
