> **Modified version.** This is OpenUSM with the changes of Ultimate Spider-Man Recompiled, made since December 2026. What is different: [`NOTICE.md`](../../NOTICE.md). Below is the original text.

OpenUSM
======

OpenUSM is an open-source game engine that supports playing Ultimate Spider-Man by Treyarch. You need to own the game for OpenUSM to play Ultimate Spider-Man.

Current Status
--------------

The engine is not complete and is at the prototyping stage.

Requirements
------------

* Build host: Linux or WSL on Windows.
* 32-bit MinGW-w64 cross toolchain `i686-w64-mingw32` (`gcc`, `g++`, `as`) for the default Linux/WSL build.
* CMake 3.12 or newer, Ninja and Git.
* Network access during the first configure: CMake fetches its external dependencies via `FetchContent`.
* Optional: `ccache` for faster rebuilds.
* Optional: Docker for the `check-format` target.
* Optional: Wine for running the test suite on Linux/WSL.
* A PC copy of Ultimate Spider-Man is required to run the game, but not to build the project.


Build
-----

On Linux or WSL:

```bash
git clone --depth=1 https://gitlab.com/MrMartinIden/openusm.git
cd openusm
cmake -G Ninja -B build
cmake --build build -jN
```

`N` is the number of threads to use for compilation. CMake automatically uses `cmake/i686-pc-mingw32.cmake`, so the default build targets 32-bit Windows and produces `build/binkw32.dll`.

Useful CMake options:

* `-DENABLE_TESTS=OFF` — do not build the GoogleTest suite (enabled by default).
* `-DSETUP_STANDALONE_SYSTEM=ON` — build the `usm` library and tests without the `binkw32.dll` proxy.
* `-DUSE_GLM=ON` — use GLM instead of the bundled math types.

Standalone build:

```bash
cmake -G Ninja -B build -DSETUP_STANDALONE_SYSTEM=ON
cmake --build build -jN
```


Install
-------

* Copy the `shaders` directory from the project into the game's folder.
* Rename the original `binkw32.dll` in the game's folder to `binkw32_.dll`.

The project directory must be next to the game's directory for the build to be copied automatically.


Tests
-----

Tests are built by default with GoogleTest (`-DENABLE_TESTS=ON`). Run them from the build directory:

```bash
ctest --output-on-failure -jN
```

On Linux and WSL the test executables are 32-bit Windows binaries and must be run through Wine. `test/run.sh` uses the `WINE` environment variable, or sources `test/wine.sh` if it is not set. Set `WINE` to your Wine binary (or adjust `test/wine.sh` for your setup), for example:

```bash
WINE=wine ctest --output-on-failure -jN
```

Some tests are only registered in standalone builds (`-DSETUP_STANDALONE_SYSTEM=ON`): `resource_manager_test` by example.

Formatting check (requires Docker):

```bash
cmake --build build --target check-format
```


License
------------

The code should only be used for educational, documentation and modding purposes.
I do not encourage piracy or commercial use.
Please keep derivate work open source and give proper credit.
