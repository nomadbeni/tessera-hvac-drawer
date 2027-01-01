# HVAC Drawer – Tessera Plugin

> **Fontos:** ez a tároló **nem önálló termék**, hanem a [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) kártya kiegészítő része. A fő kártya nélkül nem használható (a képes csempéhez a [HVAC Drawer integráció](https://github.com/nomadbeni/ha-hvac-drawer-integration) is szükséges; a régebbi sémacsempe is a kártyából exportált sémát igényli). Teljes képes funkcióleírás: [HVAC Drawer – `docs/FEATURES.md`](https://github.com/nomadbeni/ha-hvac-drawer/blob/main/docs/FEATURES.md).

Natív LVGL **Tessera** plugin ESP32 érintőkijelzőkre, amely a [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) Home Assistant Lovelace kártya szerkesztőjéből exportált kompakt gépészeti sémát (`hvac-tessera-v3`, a régi `v2` is olvasható) jeleníti meg élő állapotokkal és érintéses vezérléssel.

Két csempe van benne:

- **Gépészeti rajz (kép)**, az ajánlott módszer (0.5.0-tól): a kártyán megrajzolt ábra kész képként jelenik meg, fölötte az élő elemekkel. Egyetlen entitást kell kiválasztani. Kell hozzá a HVAC Drawer Home Assistant integrációja. A gépek az állapotuk színében látszanak (0.6.0-tól, az integráció 0.2.0 változatával). **Valódi kijelzőn még nincs kipróbálva.**
- **Gépészeti séma (régebbi módszer)**: a plugin maga rajzolja ki a kártyából exportált szöveges sémát. Integráció nélkül működik, változatlanul.

## A képes csempe

- **Kép 1:1 méretben**, világos és sötét megjelenéshez külön; a csempe a kijelző megjelenését követi. Mozgó áramlás nincs.
- **Értékek** három szövegméretben. Az alapjukat a kártya rajzolja a képbe; hiba esetén a plugin piros keretet tesz köréjük. A túl széles szöveg kisebb méretre vált; a legkisebbnél inkább kilóg, de számjegy nem vész el.
- **Állapotjelek**, amelyek alakban is különböznek, nem csak színben:

| Jel | Állapot | Jel | Állapot |
|---|---|---|---|
| `r` | jár | `h` | fűt |
| `x` | áll | `c` | hűt |
| `f` | hiba, riasztás (négyzet, felkiáltójellel) | `d` | leolvaszt |
| `w` | figyelmeztetés (háromszög, felkiáltójellel) | `i` | készenlét |
| `m` | kézi üzem | `0` | kikapcsolva |
| `u` | nem elérhető (kérdőjel) | `o` / `z` | nyitva / zárva |

- **Szelepállás-sáv**, **álló áramlásnyíl** (csak áramláskor látszik) és **harang** a riasztások számával.
- **Érintés**: a rajzon kapcsolhatónak jelölt elemre koppintva a plugin bekeretezi az elemet, ha kell, rákérdez, majd a `hvac_drawer.tap` műveletet küldi; az integráció csak a közzétett elemeket kapcsolja. Máshová koppintva teljes képernyős nézet nyílik.
- **Érthető üzenet**, ha valami hiányzik (nincs entitás, nem elérhető, hiányos adat, nem jött meg a kép, más méretű csempe).
- **Nem friss kép jelzése** (0.6.2-től): ha a gépek színe egy régebbi képről látszik, mert az új 10 másodperc alatt sem érkezett meg, a csempe jobb felső sarkában kis üreges kör jelenik meg óramutatókkal, alul pedig a „Régi színek” sor. Ha a kép egyáltalán nem jött meg, üreges négyzet áthúzott képpel. A jel alakjáról is felismerhető, nem csak a színéről, és nem takarja el a rajzot.
- Az első valódi kijelzős próba ellenőrzőlistája: [`docs/KIJELZOS-PROBA.md`](docs/KIJELZOS-PROBA.md).
- Legfeljebb 120 élő elem és 40 érintési terület. Az adatformátum: [`docs/DISPLAY.md`](docs/DISPLAY.md).

## Funkciók (a régebbi sémacsempe)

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
   Ha a plugint linkkel adtad hozzá, új változat után a Tessera **Plugins** oldalán frissíteni kell.

### Képes csempe (ajánlott)

1. Telepítsd a HVAC Drawer Home Assistant integrációját, és a kártya olyan változatát, amelynek a szerkesztőjében van **Kijelzőre küldés**.
2. A Tessera **Layout** szerkesztőjében helyezd el a **Gépészeti rajz (kép)** (`HVAC drawing (picture)`) csempét a végleges méretében, entitás nélkül, és küldd a kijelzőre. A csempe nagy számokkal kiírja a pontos belső méretét képpontban.
3. A kártya szerkesztőjében válaszd a **Kijelzőre küldés** gombot, és add meg ezt a méretet. (A küldéshez rendszergazdai belépés kell; az oldalak 200 és 1280 képpont közöttiek lehetnek.)
4. A Tesserában válaszd ki a csempéhez az így létrejött **képentitást**. Két entitás készül: a fő hordozza az adatokat, a másik csak a világos kép, azt ne válaszd.
5. Ha kapcsolni is szeretnél a kijelzőről: a Home Assistantban, az **ESPHome** integrációban a kijelző eszközbeállításainál engedélyezd, hogy az eszköz Home Assistant műveleteket hajtson végre. Enélkül a koppintás elmegy, de nem történik semmi; a kijelző ilyenkor kb. 10 másodperc után jelzi, hogy nem látszik változás.

A rajz vagy a csempe méretének módosítása után küldd el újra a rajzot a kártyából. A kijelzőn mást nem kell állítani.

### Sémacsempe (régebbi módszer)

1. A **Layout** szerkesztőben helyezd el a **Gépészeti séma (régebbi módszer)** (`HVAC Schematic (older method)`) csempét.
2. A **HVAC Drawer** kártya (1.3.0 vagy újabb) grafikus szerkesztőjében nyisd meg az **Import / Export** ablakot, és válaszd a **Tessera (kompakt séma, v3)** formátumot (a kártya következő, v3-at exportáló kiadásától; a régebbi kártya `v2`-t exportál, ezt a plugin egyforma szimbólumméretekkel rajzolja). A `v3;r=…` kezdetű séma soronként legfeljebb 64 karakteres darabokban jelenik meg: a csempe `schema` listájába **soronként egy elemet** vegyél fel, **ugyanabban a sorrendben**. Ezután állítsd be az `e1`–`e18` entitásokat a kiírt táblázat alapján.

### Ha Windowson fut az ESPHome build szerver

ESP32-P4 alapú kijelzőnél a fordítás már az előkészítéskor leállhat ezzel a hibával:

```text
FileNotFoundError: [Errno 2] No such file or directory: '…\espressif__esp_hosted_…\examples\…'
ERROR CMake configure failed with exit code 1
```

Ezt nem ez a plugin okozza: az ESPHome által letöltött `esp_hosted` csomag egyes fájljainak útvonala hosszabb a Windows alapértelmezett, 260 karakteres korlátjánál. Az újrapróbálás nem segít. Engedélyezd a hosszú útvonalakat egy **rendszergazdaként** megnyitott PowerShellben:

```powershell
Set-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem' LongPathsEnabled 1
```

Utána indítsd újra a gépet, és fordíts újra. Ugyanezt a beállítást javasolja az ESPHome is a hosszú útvonalakra ([a Microsoft leírása](https://learn.microsoft.com/windows/win32/fileio/maximum-file-path-limitation)). A hibát tesztelői naplóban láttuk; a megoldást ennél a csomagnál windowsos gépen még nem próbáltuk ki. Ha a rendszerbeállításon nem szeretnél változtatni, fordíts Linuxon.

## Felelősség és védjegyek

Nem hivatalos bővítmény. Nem áll kapcsolatban a Home Assistant / Open Home Foundation, sem a Tessera projekt készítőivel. A Tessera licence AGPL-3.0; ez a tároló nem tartalmaz a Tesserából átvett kódot, kizárólag a nyilvános Plugin API (`0.31`) felületére épít MIT licenc alatt.

## Tesztek

A `tests/test_schema.cpp` egységtesztek (C++17, ESPHome és LVGL nélkül) a GitHub CI-ben futnak. A közös tesztvektorok (`tests/fixtures/tessera-v3-vectors.json` és a befagyasztott `tessera-v2-vectors.json`) a [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) kártya `test/fixtures/` fájljainak változatlan másolatai; a `python3 tools/gen_vectors.py` ezekből készíti a `tests/tessera_v3_vectors.h` és `tests/tessera_v2_vectors.h` fejlécet (a CI ellenőrzi, hogy naprakészek-e).

A `tests/test_display.cpp` a képes csempe adatolvasását, elhelyezését és érintésvizsgálatát ellenőrzi, véletlenszerűen rontott bemenettel is; a CI-ben memória- és viselkedésellenőrzővel (AddressSanitizer, UBSan) fut. A tárolóból futtatandó:

```bash
g++ -std=c++17 -Wall -Wextra -Werror tests/test_display.cpp -o test_display && ./test_display
```

A CI ezenkívül két külső ellenőrzést futtat rögzített (commit SHA-ra kötött) Tessera-változatokkal: a Tessera hivatalos plugin-ellenőrzőjét (`MaxGramser/tessera-plugins` `tools/check.py`: manifest, fordítások, README, CHANGELOG, kódszabályok), valamint egy ESPHome firmware-fordítást, amely a Tessera Guition 4848S040 képernyő-konfigurációjába építi be a plugint (ugyanúgy, ahogy a Tessera saját CI-je a `host_probe` mintaplugint). Ez csak azt bizonyítja, hogy a kód lefordul; valódi kijelzős próbát nem helyettesít.

## MI-jelölés

A tárolóban minden kódot és leírást teljes egészében mesterséges intelligencia (Gemini, Google; Claude, Anthropic) készíti; minden kiadás előtt egy másik, független MI ellenőrzi.

---

## English summary

> **Important:** this repository is **not a standalone product**; it is a companion plugin of the [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) card and cannot be used without it (the picture tile also requires the [HVAC Drawer integration](https://github.com/nomadbeni/ha-hvac-drawer-integration)). Full visual feature guide (Hungarian): [`docs/FEATURES.md`](https://github.com/nomadbeni/ha-hvac-drawer/blob/main/docs/FEATURES.md).

**HVAC Drawer – Tessera Plugin** is an unofficial, MIT-licensed native LVGL plugin for [Tessera](https://github.com/MaxGramser/homeassistant_espscreen) ESP32 touch displays (Plugin API `0.31`). It renders compact `hvac-tessera-v3` mechanical schematics (the legacy `v2` still reads) exported from the [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) Home Assistant Lovelace card, with live states for up to 18 entities (`e1`–`e18`), symbols at their own drawing size, alarm badges, tap-to-toggle control (`homeassistant.toggle`), and a full-screen detail card.

The `schema` option is a text list (`multiple: 16`): paste the exported `v3;r=…` lines (each at most 64 characters, Tessera's text option limit) one per item, in order; the plugin joins them. The header carries the drawing's aspect ratio, so the schematic is drawn at one uniform, centred scale and taps are tested with the same mapping. Symbol alarms with the `u` flag and bells with `,u` also alarm when the entity is `unavailable` or `unknown`. An invalid schema draws nothing and shows its error code; the legacy `v1;…` format is no longer drawn (export again). Shared test vectors are verbatim copies of the card's `test/fixtures/tessera-v3-vectors.json` and the frozen `tessera-v2-vectors.json`, turned into C++ headers by `tools/gen_vectors.py`.

Since 0.5.0 there is a second, recommended tile, **HVAC drawing (picture)**: the card sends a finished picture to the HVAC Drawer Home Assistant integration, and the plugin shows it at 1:1 with the live values, state marks, valve positions, still flow arrows and alarm bells drawn over it. Place the tile without an entity first: it shows its exact inner size in pixels. Enter that size in the card's **Send to display** dialog, then choose the new image entity for the tile. To switch things from the display, allow the device to perform Home Assistant actions in the ESPHome integration. Machines take the colour of their state (since 0.6.0, with integration 0.2.0). The format is described in [`docs/DISPLAY.md`](docs/DISPLAY.md) (Hungarian). Since 0.6.2 a small hollow badge in the top right corner says when the picture is not current (a clock: its colours are of an older version, the new picture did not come within 10 s; a struck-through picture: no picture came). A checklist for the first trial on a real display is in [`docs/KIJELZOS-PROBA.md`](docs/KIJELZOS-PROBA.md) (Hungarian). **Not yet tried on a real display.** The schematic tile described above keeps working and is now labelled as the older method.

**Building on a Windows ESPHome build server:** for ESP32-P4 displays the build can stop with `FileNotFoundError` on an `espressif__esp_hosted_…\examples\…` file. This plugin is not the cause: some paths in the `esp_hosted` package that ESPHome downloads are longer than the default 260-character Windows limit. Enable long paths in an elevated PowerShell, restart the computer and build again (seen in a tester's log; the fix is not yet confirmed on Windows for this package):

```powershell
Set-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem' LongPathsEnabled 1
```

### AI notice

All code and documentation in this repository are created entirely by AI (Gemini, Google; Claude, Anthropic) and reviewed by another independent AI before each release.
