# Changelog

All notable changes to Stairwell to Heaven. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

To release: rename `[Unreleased]` to `[X.Y.Z] - YYYY-MM-DD`, start a new empty
`[Unreleased]` above it, commit, then tag `vX.Y.Z`. The version comes from the
tag alone (`cmake/Version.cmake`).

## [Unreleased]

## [0.1.3] - 2026-12-19

### Added

- **GUI size.** A gear in the top bar opens the settings: the size of the
  window and everything in it, 50 to 200 % in steps of 10. Saved for every
  instance; open windows follow at once.
- **Makefile** (Linux). `make` builds the plugins in Release; `make install`
  also copies them in: VST3 to `~/.vst3`, CLAP to `~/.clap`, the standalone
  app to `~/bin`. `make uninstall` removes them.

## [0.1.2] - 2026-12-11

### Added

- The decay display shows the low and high cuts: the steps they remove dim,
  and a dashed line marks each cut's frequency.

## [0.1.1] - 2026-12-11

### Fixed

- The Linux build (the plugin and the standalone) is made on Ubuntu 24.04:
  built on GitHub's newest Ubuntu, it asked for glibc 2.43 and did not load
  on older systems. It now runs with glibc 2.39 or later (Ubuntu 24.04,
  Debian 13 and later).

## [0.1.0] - 2026-11-18

First release.

[Unreleased]: https://github.com/odoare/StairwellToHeaven/compare/v0.1.3...HEAD
[0.1.3]: https://github.com/odoare/StairwellToHeaven/compare/v0.1.2...v0.1.3
[0.1.2]: https://github.com/odoare/StairwellToHeaven/compare/v0.1.1...v0.1.2
[0.1.1]: https://github.com/odoare/StairwellToHeaven/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/odoare/StairwellToHeaven/releases/tag/v0.1.0
