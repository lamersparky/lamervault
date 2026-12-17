# LamerVault 1.0.0 cross-platform engineering build

This source tree extends the supplied **LamerVault 1.1.0** Linux CLI without replacing its vault format. It builds a reusable C++20 core and a CLI executable named `lamervault`. When Qt 6 Widgets development files are available, CMake also builds `lamervault-gui`, a native Qt desktop application for KDE and other desktop environments.

The Windows CLI is built from the same core and source tree. Its executable name is `lamervault.exe` and the Windows release version is `1.0.0`.

## Important security notice

LamerVault 1.1.0 uses a fixed reversible obfuscation transformation and an integrity checksum. **It is not encryption.** There is no master password. Anyone who obtains the vault file and the program can recover the passwords. Do not treat the existing format as protection against theft, malware, or another person with access to the file.

## Preserving the original

The unmodified supplied files are retained in `legacy/`:

- `lamervault-1.1.0.cpp`
- `CMakeLists-1.1.0.txt`
- `README-1.1.0.txt`
- `lamervault-1.1.0` (original Linux executable)

`tests/fixtures/legacy 1.1.0 fixture.dat` is a small test database created by running that unmodified executable with `--add`. It contains dummy credentials only.

## Build

See [docs/BUILDING.md](docs/BUILDING.md) for Linux, Qt GUI, and Windows instructions. A CLI/core build does not require third-party libraries. The native GUI requires Qt 6 Widgets. The CMake configure step reports and omits the GUI target when Qt 6 is unavailable; use `-DLAMERVAULT_REQUIRE_GUI=ON` when a GUI build is mandatory.

## Current capabilities in this source tree

- Shared format reader/writer based on the original JSON parser, serializer, `LMRVLT01` header, FNV-1a checksum, and reversible transformation.
- Refactored CLI with interactive add/edit/delete/search/reveal, list, import, CSV export, `--help`, `--version`, and self-test.
- Format-compatible backup before replacing an existing valid vault (`<vault>.bak`). Invalid existing files are refused rather than overwritten.
- Linux tab-completable path prompts and visible password entry.
- Native Qt 6 GUI source: vault management, entry CRUD, favorites and recent-entry metadata in a separate `.gui.ini` sidecar, search/sorting, password generation using OS randomness, reveal/copy controls, and clipboard clear timer.
- Windows CLI source with Unicode command-line path conversion, executable-directory default vault selection, and Windows atomic replacement.
- Automated core and Linux original-CLI compatibility tests.

## Vault compatibility

The database payload remains the original version-1 structure with `format`, `version`, and `entries`. Every entry retains the original `title`, `url`, `username`, `password`, and `notes` field names. GUI-only favorites and entry timestamps are stored in a separate `<vault>.gui.ini` sidecar and are deliberately not injected into the shared vault file, because the original CLI does not preserve unknown entry fields.

See [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md) and [docs/TESTING.md](docs/TESTING.md).

## License

No license file was present in the supplied 1.1.0 package. This engineering source package does not invent or assign a license. Confirm the project's intended license before redistribution.
