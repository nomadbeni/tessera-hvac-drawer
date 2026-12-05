# Changelog

## [0.1.0] – Unreleased

### Added
- Initial Tessera Plugin (API `0.31`) implementing the `hvac-tessera-v1` compact schematic format.
- Pure C++17 parser and state evaluator (`components/hvac_drawer/hvac_schema.h`) with standalone unit tests (`tests/test_schema.cpp`).
- Native LVGL grid tile (`schematic`, 2×2 to 5×5) and full-screen card (`detail`, wide) supporting pipes, 19 symbol categories, live value labels, alarm bells, up to 12 Home Assistant entities (`e1`–`e12`), and tap-to-toggle actions (`homeassistant.toggle`).
- English and Hungarian translations (`translations/en.json`, `translations/hu.json`) and Tessera preview fixture (`preview.yaml`).
