# Changelog

## 0.2.0
- Állapot: előzetes kiadás (GitHub pre-release `v0.2.0`, 2026-12-09); valódi kijelzőn még nem próbálták, ezért nincs kiadási dátuma. Végleges kiadás csak valódi kijelzős próba után.
- Változás: **Formátum: `hvac-tessera-v2`** (a kártya `docs/TESSERA.md` 4. pontja): `v2;r=<képarány>` fejléc, kétjegyű 36-os számrendszerű koordináták (0–1295), `P`/`S`/`L`/`B` rekordok. Az értelmező hibakódjai megegyeznek a kártya referencia-értelmezőjéével (`edParseTessera()`); a kapacitás-túllépés (`too_many_*`) hiba, nem csendes elhagyás.
- Változás: **#2:** a `schema` opció szöveglista (`kind: text`, `multiple: 16`); a plugin az elemeket sorrendben összefűzi. Üres vagy nem szöveges elem `bad_chunk`, 64 karakternél hosszabb `chunk_too_long`, 16-nál több `too_many_chunks`, két azonos elem `duplicate_chunk` (a Tessera az ismétlődő értékű listát eldobja, ezért a kártya exportálója egyedi darabokat ad).
- Változás: **Frissítés után a `schema` listát újra ki kell tölteni** a kártya v2 exportjából: a régi, egyetlen szöveges értéket a Tessera eldobja (nem lista), ezért a csempe a frissítés után üres ("Illessz be HVAC sémát") marad.
- Változás: A séma-összefűzéshez használt 1280 bájtos puffer a nézet tagja (PSRAM), nem statikus belső RAM.
- Változás: Az érintésvizsgálat a rajzolt szimbólum téglalapját (kis ujjtoleranciával) használja kör helyett.
- Változás: Ismert, szándékos eltérés a referencia-értelmezőtől: a `too_big` (1280 bájt feletti összefűzött séma) a Tesseráról el nem érkező, kézzel gyártott bemenetnél más kódot adhat, mint a JS (pl. `bad_label`).
- Változás: **#4:** egységes, középre igazított lépték a fejléc képarányából (letterbox); a csövek, szimbólumok, feliratok, harangok és az érintésvizsgálat ugyanazt a leképezést használják. A szimbólumméret a léptéket követi, érintésbarát alsó korláttal (csempén `ui::mm(7)`).
- Változás: Hibás sémánál a kijelző a hibakódot is kiírja.
- Új: `u` jelző: a szimbólum riasztó entitásának, illetve `,u` esetén a harang entitásainak `unavailable`/`unknown` állapota is riasztás.
- Új: Közös tesztvektorok (`tests/fixtures/tessera-v2-vectors.json`, a kártya tárolójából másolva) és a `tools/gen_vectors.py` generátor; a CI ellenőrzi, hogy a generált fejléc naprakész.
- Eltávolítva: A `hvac-tessera-v1` megjelenítése: a régi séma `legacy_v1` hibát ad („exportáld újra v2 formátumban”). A v1 nem hordozott képarányt, és a 64 karakteres szövegopción át nem juthatott el a kijelzőre.
- Javítás: **#3, Tessera kódszabályok:** a színek témaszerepből és `Tone`-ból jönnek (`lv_color_hex` nélkül, `ui::tone_color`, `theme::OFF`); a közegeket a tónus mellett szaggatás is megkülönbözteti (visszatérő, cirkulációs és elszívott levegő szaggatott). A nem létező `tessera::theme` névtér helyett `theme::` (fordítási hiba).
- Javítás: Minden LVGL objektum a `create()`/`open()`-ben jön létre a v2 teljes kapacitására (24 cső, 24 szimbólum, 16 felirat, 6 harang); az `on_state` csak elhelyez, elrejt/megjelenít és újrafest, a séma változását továbbra is az FNV-ujjlenyomat jelzi.
- Javítás: Őszinte `memory`: 1400 B helyett 15 360 B, a `estimated_view_bytes()` becslés (14 968 B) alapján; a teszt ellenőrzi, hogy a manifest értéke ≥ becslés és ≤ 16 384 B, a chipre fordításkor `static_assert` tartja a nézet méretét a becslésen belül. A kapacitások nem csökkentek (a kártya exportálója 24/24/16/6-ra számol); helyette az áramlást a cső vastagsága és fedettsége jelzi (nincs külön szaggatott áramlásvonal), a szimbólum iránya a keret egyik oldala (nincs külön jelölőobjektum), és az 1280 B-os összefűző puffer csak az értelmezés idejére foglalt PSRAM-lista, nem a nézet tagja.
- Javítás: `ui::takes_taps` a `create()`/`open()`-ben minden szimbólumdobozon; csak az interaktív szimbólum marad kattintható.
- Javítás: A szimbólumok rövidítései („BO”, „RAD”, „FAN”…) a `translations/` fájlokba kerültek (`sym_*` kulcsok).

## 0.1.0
- Állapot: kiadásként nem jelent meg (nincs hozzá tag), valódi kijelzőn nem próbálták.
- Új: Initial Tessera Plugin (API `0.31`) implementing the `hvac-tessera-v1` compact schematic format.
- Új: Pure C++17 parser and state evaluator (`components/hvac_drawer/hvac_schema.h`) with standalone unit tests (`tests/test_schema.cpp`).
- Új: Native LVGL grid tile (`schematic`, 2×2 to 5×5) and full-screen card (`detail`, wide) supporting pipes, 19 symbol categories, live value labels, alarm bells, up to 12 Home Assistant entities (`e1`–`e12`), and tap-to-toggle actions (`homeassistant.toggle`).
- Új: English and Hungarian translations (`translations/en.json`, `translations/hu.json`) and Tessera preview fixture (`preview.yaml`).
