# HVAC Drawer – Tessera Plugin

Natív LVGL **Tessera** plugin ESP32 érintőkijelzőkre, amely a [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) Home Assistant Lovelace kártya szerkesztőjéből exportált kompakt gépészeti sémát (`hvac-tessera-v3`, a régi `v2` is olvasható) jeleníti meg élő állapotokkal és érintéses vezérléssel.

## Funkciók

- **Natív LVGL rajzolás:** csővezetékek közegszínekkel, 19 gépészeti szimbólumkategória saját rajzzal (vonal, ív, keret, a forgatás szerint), szelep- és zsaluállás-sáv (`current_position`), élő értékfeliratok és rajzolt riasztóharang minden Tessera által támogatott ESP32 kijelzőn (2,8″–10,1″).
- **Áramlásanimáció (opció, alapból ki):** az áramló cső szaggatása másodpercenként lép.
- **Riasztáslista:** a harangra koppintva felugró ablak sorolja fel az aktív riasztásokat.
- **Megerősítés (opció, alapból ki):** kapcsolás előtt felugró ablak kérdez rá.
- **Érintéses vezérlés:** az interaktív (`toggle`) szimbólumokra koppintva közvetlenül kapcsolja a kötött Home Assistant entitást (`homeassistant.toggle`).
- **Teljes képernyős kártyanézet:** a csempe üres részére koppintva teljes képernyős nézet nyílik nagyobb érintési felületekkel, a rajz mellett entitáslistával és nagy kapcsolókkal.
- **Akár 18 Home Assistant entitás (`e1`–`e18`)** egyetlen csempén belül, a Tessera Plugin API `0.31` 1280 B (`OPTIONS_BYTES`) korlátjához tervezve.
- **Darabolt séma:** a `schema` opció szöveglista (`multiple: 16`, elemenként legfeljebb 64 karakter, mert a Tessera egy szöveges opciója ennyit enged); a plugin az elemeket sorrendben összefűzi (legfeljebb 1024 karakter).
- **Torzításmentes rajz:** a séma fejléce (`v3;r=…`) hordozza a rajzlap képarányát; a plugin egységes léptékkel, középre igazítva rajzol, és az érintésvizsgálat ugyanezt a leképezést használja.
- **Valós szimbólumméret:** a `v3` séma minden szimbólum saját méretét is hordozza, így a csövek a szimbólum széléhez érnek; a túl kicsi szimbólum arányosan nagyobb lesz (érinthetőnél legalább 7 mm). A szögletes rajzok (tartály, kazán, radiátor) a dobozt kitöltik, a kerek részt tartalmazók (szivattyú, ventilátor) arányosak maradnak.
- **Kontrasztos állapotjelzés:** a szimbólum doboza semleges marad, az állapot a rajz és a keret tónusában látszik; működés, fűtés, hűtés és hiba közben keret is jelzi (nem csak szín).
- **Riasztás elérhetetlenségre:** az `u` jelzős szimbólum-riasztás és a `,u` jelzős harang akkor is riaszt, ha a kötött entitás `unavailable` vagy `unknown`.
- **Érthető hibaüzenet:** hibás sémánál a plugin semmit nem rajzol, és a hibakódot is kiírja (pl. `bad_ratio`, a kódok listája: a kártya `docs/TESSERA.md` 4.3 pontja). A régi `v1;…` sémát nem rajzolja, újraexportálást kér.

## Set up (telepítés Tesserába)

1. Nyisd meg a **Tessera** alkalmazást Home Assistantban, majd lépj a **Plugins** fülre.
2. Kattints az **Add with a link** gombra, és add meg ennek a tárolónak a címét:
   `https://github.com/nomadbeni/tessera-hvac-drawer`
3. Pipáld ki a kijelző(ke)t, amelyekre telepíteni szeretnéd, majd alkalmazd (a Tessera belefordítja a firmware-be).
4. A **Layout** szerkesztőben helyezd el az **HVAC Schematic** (`Gépészeti séma`) csempét.
5. A **HVAC Drawer** kártya (1.3.0 vagy újabb) grafikus szerkesztőjében nyisd meg az **Import / Export** ablakot, és válaszd a **Tessera (kompakt séma, v3)** formátumot (a kártya következő, v3-at exportáló kiadásától; a régebbi kártya `v2`-t exportál, ezt a plugin egyforma szimbólumméretekkel rajzolja). A `v3;r=…` kezdetű séma soronként legfeljebb 64 karakteres darabokban jelenik meg: a csempe `schema` listájába **soronként egy elemet** vegyél fel, **ugyanabban a sorrendben**. Ezután állítsd be az `e1`–`e18` entitásokat a kiírt táblázat alapján. Ha a plugint linkkel adtad hozzá, új változat után a Tessera **Plugins** oldalán frissíteni kell.

## Felelősség és védjegyek

Nem hivatalos bővítmény. Nem áll kapcsolatban a Home Assistant / Open Home Foundation, sem a Tessera projekt készítőivel. A Tessera licence AGPL-3.0; ez a tároló nem tartalmaz a Tesserából átvett kódot, kizárólag a nyilvános Plugin API (`0.31`) felületére épít MIT licenc alatt.

## Tesztek

A `tests/test_schema.cpp` egységtesztek (C++17, ESPHome és LVGL nélkül) a GitHub CI-ben futnak. A közös tesztvektorok (`tests/fixtures/tessera-v3-vectors.json` és a befagyasztott `tessera-v2-vectors.json`) a [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) kártya `test/fixtures/` fájljainak változatlan másolatai; a `python3 tools/gen_vectors.py` ezekből készíti a `tests/tessera_v3_vectors.h` és `tests/tessera_v2_vectors.h` fejlécet (a CI ellenőrzi, hogy naprakészek-e).

A CI ezenkívül két külső ellenőrzést futtat rögzített (commit SHA-ra kötött) Tessera-változatokkal: a Tessera hivatalos plugin-ellenőrzőjét (`MaxGramser/tessera-plugins` `tools/check.py`: manifest, fordítások, README, CHANGELOG, kódszabályok), valamint egy ESPHome firmware-fordítást, amely a Tessera Guition 4848S040 képernyő-konfigurációjába építi be a plugint (ugyanúgy, ahogy a Tessera saját CI-je a `host_probe` mintaplugint). Ez csak azt bizonyítja, hogy a kód lefordul; valódi kijelzős próbát nem helyettesít.

## MI-jelölés

A tárolóban minden kódot és leírást teljes egészében mesterséges intelligencia (Gemini, Google; Claude, Anthropic) készíti; minden kiadás előtt egy másik, független MI ellenőrzi.

---

## English summary

**HVAC Drawer – Tessera Plugin** is an unofficial, MIT-licensed native LVGL plugin for [Tessera](https://github.com/MaxGramser/homeassistant_espscreen) ESP32 touch displays (Plugin API `0.31`). It renders compact `hvac-tessera-v3` mechanical schematics (the legacy `v2` still reads) exported from the [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) Home Assistant Lovelace card, with live states for up to 18 entities (`e1`–`e18`), symbols at their own drawing size, alarm badges, tap-to-toggle control (`homeassistant.toggle`), and a full-screen detail card.

The `schema` option is a text list (`multiple: 16`): paste the exported `v3;r=…` lines (each at most 64 characters, Tessera's text option limit) one per item, in order; the plugin joins them. The header carries the drawing's aspect ratio, so the schematic is drawn at one uniform, centred scale and taps are tested with the same mapping. Symbol alarms with the `u` flag and bells with `,u` also alarm when the entity is `unavailable` or `unknown`. An invalid schema draws nothing and shows its error code; the legacy `v1;…` format is no longer drawn (export again). Shared test vectors are verbatim copies of the card's `test/fixtures/tessera-v3-vectors.json` and the frozen `tessera-v2-vectors.json`, turned into C++ headers by `tools/gen_vectors.py`.

### AI notice

All code and documentation in this repository are created entirely by AI (Gemini, Google; Claude, Anthropic) and reviewed by another independent AI before each release.
