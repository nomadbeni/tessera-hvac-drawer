# Changelog

## [0.1.0] – Unreleased

### Added
- Initial Tessera Plugin (API `0.31`) implementing the `hvac-tessera-v1` compact schematic format.
- Pure C++17 parser and state evaluator (`components/hvac_drawer/hvac_schema.h`) with standalone unit tests (`tests/test_schema.cpp`).
- Native LVGL grid tile (`schematic`, 2×2 to 5×5) and full-screen card (`detail`, wide) supporting pipes, 19 symbol categories, live value labels, alarm bells, up to 12 Home Assistant entities (`e1`–`e12`), and tap-to-toggle actions (`homeassistant.toggle`).
- English and Hungarian translations (`translations/en.json`, `translations/hu.json`) and Tessera preview fixture (`preview.yaml`).

### Fixed
- Tessera kódszabályok (#3): a színek témaszerepből és `Tone`-ból jönnek (`lv_color_hex` nélkül); a közegeket a tónus mellett szaggatás is megkülönbözteti (visszatérő, cirkulációs, elszívott levegő szaggatott), a folyásjelzés a kártya színét használja.
- Minden LVGL objektum a `create()`/`open()`-ben jön létre a teljes kapacitásra; az `on_state` csak elhelyez, elrejt/megjelenít és újrafest (a séma változását ujjlenyomat jelzi, a 1280 B-os másolat megszűnt).
- Kapacitások csökkentve (16 cső, 16 szimbólum, 12 felirat, 4 harang), a `memory` 1400 B helyett 14 336 B, a tesztben számolt becslés (13 185 B) alapján; a teszt ellenőrzi, hogy a manifest értéke ≥ becslés és ≤ 16 384 B.
- Az érinthető szimbólum a csempén is legalább `ui::mm(7)` (korábban `ui::mm(6)`); csak az interaktív szimbólum kattintható.
- A szimbólumok rövidítései („BO”, „RAD”, „FAN”…) a `translations/` fájlokba kerültek (`sym_*` kulcsok).
