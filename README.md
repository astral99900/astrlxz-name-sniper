# astrlxz checker (native .exe)

A real Win32 desktop app, no browser involved. Pick a length + character
type from the list (3/4/5-letter, 3/4/5-character), type how many you want,
hit GENERATE. Uniqueness is tracked for the whole run, so you never get the
same value twice across repeated generates.

## Build (pick one)

### Option A — CMake + Visual Studio
```
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```
The .exe lands in `build/Release/astrlxz_checker.exe`.

### Option B — plain cl.exe, no CMake
Open an **x64 Native Tools Command Prompt for VS** in this folder and run:
```
build.bat
```
This produces `astrlxz_checker.exe` right here.

### Option C — GitHub Actions, no local install at all
If you don't want to install anything on your own machine: push this whole
folder (including the `.github/workflows/build.yml` file) to a GitHub repo,
then go to that repo's **Actions** tab and run the "build" workflow (or just
push a commit — it runs automatically). GitHub's `windows-latest` runner
already has Visual Studio 2022 and CMake installed, so it compiles the exe
for you. When the run finishes, open it and download the `astrlxz_checker`
artifact at the bottom of the page — that zip contains your `.exe`.

## Requirements
- Windows 10 or 11, x64.
- MSVC (Visual Studio 2019/2022, or the standalone Build Tools with the
  "Desktop development with C++" workload). No other dependencies —
  it only links against user32, gdi32 and dwmapi, which ship with Windows.

## Status (read before trusting it blind, this covers the GitHub Actions workflow too)
- **Not built or tested here.** This sandbox is Linux-only with no network,
  so there's no cl.exe, no MinGW, nothing that produces a Windows binary.
  I could not actually compile or run this app.
- What I *did* do: syntax-checked `main.cpp` against stub Windows headers
  with g++ to catch real C++ mistakes (typos, bad braces, type errors in my
  own logic) — it came back clean. I also unit-tested the exact same
  generation algorithm (pool-size math, cross-batch uniqueness, behavior
  when you ask for more than exist) in a separate script before porting it
  to C++; results matched expectations.
- What that does **not** prove: that it links against the real Windows SDK
  (MSVC's actual macro/struct definitions could differ from my stand-in
  ones in some corner I didn't hit), or that the UI actually looks and
  behaves right on screen.
- **If `build.bat` or the CMake build throws compiler errors, send me the
  exact error text and I'll fix it** — that's the fastest path to a working
  binary, faster than me guessing.
- The `.github/workflows/build.yml` file is a standard, widely-used pattern
  (checkout, cmake configure, cmake build, upload-artifact on a
  `windows-latest` runner), but I haven't actually triggered it on a real
  GitHub repo myself, since this sandbox has no network access to GitHub
  either. If the Actions run fails, the log it produces will show you
  exactly which step and why — paste that to me too.
