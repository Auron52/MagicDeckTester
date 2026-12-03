# Installing prerequisites

MagicDeckTester builds from source. Nothing here needs administrator setup beyond installing
the tools themselves, and no step needs a package manager for the project's own dependencies —
CMake downloads those (pugixml, nlohmann_json, doctest, and zlib if your system lacks it).

| Tool | Needed for | Minimum |
|---|---|---|
| C++ compiler | the engine | C++20 — developed on GCC 13 and MSVC 2022; GCC ≥ 11 / Clang ≥ 14 should work |
| CMake | the build | 3.21 (`build.sh` configures through `CMakePresets.json`, schema version 3) |
| Ninja | the build on Linux / macOS (`build.sh` uses the *Ninja Multi-Config* generator and stops without it) | any |
| Git | CMake downloads dependencies with it | any |
| Node.js | the browser play viewer | any current LTS |
| Python 3 | deck analysis (`scripts/`) | 3.9 |

Node and Python are each only needed for their own feature — the simulator itself needs
neither.

---

## Windows

Install the **Visual Studio Build Tools** with the *Desktop development with C++* workload.
That single workload provides the MSVC compiler, the Windows SDK, **and** CMake, so it covers
three rows of the table at once.

Any recent Visual Studio works — 2019, 2022, or 2026. The build does not pin a version; CMake
selects the newest one you have installed.

- Download: <https://visualstudio.microsoft.com/downloads/> → scroll to *Tools for Visual
  Studio* → *Build Tools for Visual Studio 2022*.
- (The full Visual Studio Community edition works too, if you'd rather have the IDE.)

Then the rest, most easily via `winget` in a terminal:

```bat
winget install Microsoft.VisualStudio.2022.BuildTools
winget install Git.Git
winget install OpenJS.NodeJS.LTS
winget install Python.Python.3.12
```

Close and reopen your terminal afterwards so the new tools are on `PATH`, then:

```bat
cd MagicDeckTester
play.cmd
```

**You do not need a Developer Command Prompt.** `build.cmd` uses the Visual Studio generator,
which locates the compiler itself. (If you *are* in a Developer Command Prompt and have Ninja
installed, the build automatically picks the faster Ninja route instead.)

**Why `.cmd` and not `.ps1`?** Windows defaults to a `Restricted` PowerShell execution policy
that blocks `.ps1` scripts outright. `build.cmd` and `play.cmd` are thin shims that invoke the
real PowerShell scripts with that policy bypassed, so they work from cmd.exe, from PowerShell,
and from a double-click in Explorer.

## Linux (native, without the dev container)

You don't need Docker or the [dev container](#dev-container-any-host-with-docker) on Linux.
Install the packages below and build directly.

> **Disclaimer: only one Linux setup is tested.** The project is developed and tested on
> **Ubuntu 24.04 with GCC 13** (the dev container's base image), and the CI job builds only
> Windows. The commands for other distributions below are based on their package names and the
> minimum versions in the table at the top. Nobody has run them end to end. If your
> distribution differs, install the same tools by whatever means it offers and check the
> versions yourself (see [Check the versions](#check-the-versions)). Please report any
> distribution where these commands don't work.

### What to install

**Required**

| Package (Debian/Ubuntu name) | Why |
|---|---|
| `build-essential` (g++ ≥ 11, make, libc headers) | compiles the engine (C++20). Clang ≥ 14 should also work. |
| `cmake` ≥ 3.21 | configures the build |
| `ninja-build` | the build generator; `build.sh` stops if `ninja` is missing |
| `git` | CMake's FetchContent clones pugixml, nlohmann_json and doctest from GitHub on the first configure |
| `ca-certificates` | the HTTPS clones above (usually already installed) |
| `nodejs` | the browser play viewer (`play.sh`). Only Node's built-in modules are used, so there is no `npm install` step. |
| `python3` ≥ 3.9 | deck analysis and the test scripts. They use only the standard library, so no `pip` packages are needed. |

**Optional**

| Package | What it adds |
|---|---|
| `libjemalloc-dev` | A faster allocator. The search allocates heavily, so this is a real speedup. CMake links it only if it's present. Results are identical with or without it. |
| `zlib1g-dev` | The system zlib, used to read gzipped deck profiles. Without it, CMake downloads and builds zlib itself, so this only saves a download. |
| `gdb`, `linux-tools-generic` (`perf`) | Debugging and profiling (`./build.sh relwithdebinfo` / `./build.sh profile`) |
| `time` | GNU `/usr/bin/time`, used by a few timing scripts under `scripts/` |
| `jq` | Handy for reading the engine's JSON game logs |

### Example: Ubuntu 24.04 (tested) and Debian 12

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build git ca-certificates nodejs python3 \
                 libjemalloc-dev zlib1g-dev
```

Ubuntu 24.04 ships GCC 13, CMake 3.28 and Node 18. Debian 12 ships GCC 12, CMake 3.25 and
Node 18. Both meet the minimums.

### Example: Ubuntu 22.04

Use the same `apt install` line as above. GCC 11 and CMake 3.22 meet the minimums. Its
`nodejs` package is **Node 12**, which is older than anything the viewer is tested with. If
`play.sh` fails to start the server, install a current LTS Node from
[nodejs.org](https://nodejs.org/en/download) (NodeSource packages or `nvm`).

### Older releases (Ubuntu 20.04, Debian 11 and earlier)

Their default GCC (9/10) and CMake (3.16/3.18) are too old. You need a newer toolchain from
outside the main archive, for example:

```bash
# Ubuntu 20.04 example -- untested
sudo add-apt-repository ppa:ubuntu-toolchain-r/test
sudo apt update
sudo apt install g++-13 ninja-build git python3
python3 -m pip install --user cmake        # a current CMake; or use Kitware's APT repository
CXX=g++-13 ./build.sh
```

CMake reads `CXX` only on the **first** configure. If `build/` already exists from an attempt
with the old compiler, delete it first.

### Example: Fedora

```bash
sudo dnf install gcc-c++ cmake ninja-build git nodejs python3 jemalloc-devel zlib-devel
```

### Example: Arch

```bash
sudo pacman -S --needed base-devel cmake ninja git nodejs python jemalloc zlib
```

### Check the versions

```bash
g++ --version        # 11 or newer (developed on 13)
cmake --version      # 3.21 or newer
ninja --version      # any
node --version       # a current LTS is safest
python3 --version    # 3.9 or newer
```

### Build and play

```bash
cd MagicDeckTester
./play.sh            # builds build/Release/mtg on first run, then serves http://localhost:8080
```

Then run the checks in [Verifying the install](#verifying-the-install).

### Native Linux vs the dev container

- **Build memory.** `build.sh` runs one compile job per core (`nproc`). A few of the engine's
  source files are very large, and each job can need several GB of RAM. If the machine starts
  swapping during the build, limit the jobs: `MTG_BUILD_JOBS=4 ./build.sh` (or 2 on a small
  machine).
- **Always build with `./build.sh`**, never a bare `cmake -S . -B build/Release`. A bare
  configure gives an unoptimized build that is about 10× slower (see
  [Troubleshooting](#troubleshooting)).
- **`./build.sh pgo`** (the ~1.3× faster PGO+LTO build) needs GCC. It uses
  `-fprofile-generate`/`-fprofile-use` and has been tested only with GCC.
- **Run the viewer from a permanent checkout.** It saves hand-played games under the checkout's
  `references/` folder, and it refuses to start from a temporary directory such as `/tmp`.
- The container's egress firewall, `build/` Docker volume and Windows-mount notes do not
  apply to a native install. There, `build/` is an ordinary directory inside the checkout.

## macOS

Untested, but expected to work: the engine is plain C++20 with no platform-specific code
outside a couple of guarded spots, and its shuffle is deliberately platform-independent.

```bash
xcode-select --install                  # Apple Clang
brew install cmake ninja node python3
./play.sh
```

If you try it, reports either way are welcome.

## Dev container (any host with Docker)

The repo ships a reproducible Linux container with the whole toolchain preinstalled — useful
on Windows if you'd rather not install a C++ toolchain natively. See
[.devcontainer/README.md](../.devcontainer/README.md). Note that the container applies a
default-deny egress firewall; the play viewer's card art comes from `api.scryfall.com`, which
is on the allowlist.

---

## Verifying the install

```bash
./build.sh                                    # build.cmd on Windows
ctest --test-dir build -C Release             # unit tests
./build/Release/mtg decks/Burn/Burn.txt --games 200 --seed 1001 --threads 1
```

That last command should print (as of December 2026):

```
avg (turns)   : 4.3150
```

**Exactly the same number on every platform, for a given version of the engine.** The engine is
bit-portable by design: a given seed produces identical games on Linux and Windows (see the
note in `src/core/Library.h`). The number itself changes whenever the engine's play changes, so
if yours differs from the one above, first compare against another machine built from the
**same commit**. If two platforms disagree on the same commit, something is genuinely wrong;
please open an issue with your OS, compiler version and commit.

## Troubleshooting

**`'cmake' is not recognized` / `command not found`** — the tool isn't on `PATH`. On Windows,
reopen the terminal after installing; the installer updates `PATH` only for new sessions.

**`No CMAKE_CXX_COMPILER could be found`** — the compiler is missing, not CMake. On Windows
that means the *Desktop development with C++* workload wasn't selected; re-run the Visual
Studio Installer and add it.

**Build fails downloading dependencies** — CMake's FetchContent clones from GitHub over HTTPS,
so it needs network access on the first configure. Behind a proxy, set `HTTPS_PROXY`.

**`stale single-config CMake tree at build/Release/`** — someone ran a bare
`cmake -S . -B build/Release` at some point, which compiles *unoptimized* (~10× slower) and
collides with the real build tree. Delete that directory as the message says and re-run.

**The viewer says the simulator binary is missing** — the engine isn't built. Run `./build.sh`
(`build.cmd`), or just use `./play.sh` (`play.cmd`), which builds it for you.

**Port 8080 is already in use** — `PORT=9000 ./play.sh`, or on Windows
`$env:PORT=9000; .\play.cmd`.
