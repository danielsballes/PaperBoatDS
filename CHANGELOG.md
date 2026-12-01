# Changelog

## [0.1.1](https://github.com/danielsballes/PaperBoatDS/compare/v0.1.0...v0.1.1) (2026-12-01)

### Bug Fixes

* **android:** striped 2D textures and silent audio on Adreno devices ([#8](https://github.com/danielsballes/PaperBoatDS/issues/8)) ([47207a5](https://github.com/danielsballes/PaperBoatDS/commit/47207a5fdf9ab63420bd625c7938b6d806b92811)), references [HarbourMasters/PaperBoat#275](https://github.com/HarbourMasters/PaperBoat/issues/275) [#274](https://github.com/danielsballes/PaperBoatDS/issues/274) [#11](https://github.com/danielsballes/PaperBoatDS/issues/11)

### Documentation

* debugging rules, Android pitfalls and plan decisions from the device test ([#9](https://github.com/danielsballes/PaperBoatDS/issues/9)) ([096ac66](https://github.com/danielsballes/PaperBoatDS/commit/096ac66b4fd63198ea0de3566a480bb5085ff995)), closes [#275](https://github.com/danielsballes/PaperBoatDS/issues/275), references [PaperBoat#274](https://github.com/PaperBoat/issues/274) [#275](https://github.com/danielsballes/PaperBoatDS/issues/275)
* **plan:** record OpenGL ES as the Android renderer, Vulkan as future ([#7](https://github.com/danielsballes/PaperBoatDS/issues/7)) ([192cd95](https://github.com/danielsballes/PaperBoatDS/commit/192cd9530acf7e1e19d32bf5cb0e51a3d8de59a3))

### Continuous Integration

* cache Android native objects and skip builds for docs-only changes ([#3](https://github.com/danielsballes/PaperBoatDS/issues/3)) ([fa05f35](https://github.com/danielsballes/PaperBoatDS/commit/fa05f358dd330ba4a39638313f5b042857377be8))
* list every commit type in the release notes and changelog ([#5](https://github.com/danielsballes/PaperBoatDS/issues/5)) ([6a8acfd](https://github.com/danielsballes/PaperBoatDS/commit/6a8acfd6def5eb724d2e9e4a9e935320a0f8ecf9))

## [0.1.0](https://github.com/danielsballes/PaperBoatDS/compare/v0.0.0...v0.1.0) (2026-12-01)

### Features

* **extractor:** accept .v64 and .n64 ROM dumps ([847be29](https://github.com/danielsballes/PaperBoatDS/commit/847be297dd75fe738f090b7fbd0939ab02a46af9))

### Bug Fixes

* **build:** include fmt before defining PACKED for fmt >= 10 ([ef69206](https://github.com/danielsballes/PaperBoatDS/commit/ef69206536d1b7fdcc6bfea8bebe4932b51e548f))
* **extractor:** keep the ROM folder scan from throwing ([4edf818](https://github.com/danielsballes/PaperBoatDS/commit/4edf81821d4bd1fe811cef62c200cb354e0e12c2))
