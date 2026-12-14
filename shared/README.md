# Shared Local Assets

This directory is the single physical store for reusable local materials:

- `toolchain/`: OBS/Qt/CMake/Ninja archives and extracted toolchains, MSVC/Windows SDK files, downloads, and SDK import libraries.
- `runtime/`: OBS portable runtimes used by installation and regression checks.
- `research/`: reusable Python environments, Hugging Face caches, algorithm source trees, and model weights.

Active build and verification scripts use these canonical paths directly. Historical reports retain the paths used at the time they were produced; historical helper scripts are stored under `archive/versions/<version>/tools/` and are not current entry points.

Before downloading or importing a dependency, check `assets-manifest.json` and verify the SHA256 of the local candidate. New reusable assets belong under `shared/` and must be added to the manifest with source, version, license, and hash.
