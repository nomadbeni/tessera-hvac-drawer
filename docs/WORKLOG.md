# Munkanapló

A legújabb bejegyzés alul. Röviden: mi készült el, mi maradt nyitva, mit kell tudnia a következőnek.

## 2026-12-31 – Claude (Anthropic) – élő riasztáslista és trendnyíl (#32, #35)

- Az azonos `rev` melletti frissítés a `hvac_display.h` `take_values` függvényébe került, így LVGL nélkül tesztelhető; a `change_to` ezt hívja.
- A függvény az `an`/`a` listát mindig átveszi, a trendjel változása pedig újrarajzolást kér. A nyíl szélessége a `TextFit::arrow` mezőben van.
- Nyitva: a már nyitott riasztásablak nem frissül élőben, csak a következő koppintás mutatja az új listát. Valódi kijelzőn nincs kipróbálva (`docs/KIJELZOS-PROBA.md` 3.4 és 3.5).
- A `CHANGELOG.md`-ben nem lehet „Kiadatlan” fejléc: a hivatalos Tessera-ellenőrzés szerint az első fejléc a manifest verziója. A kiadatlan tételek ezért a legutóbbi verzió alatt, megjelölve állnak; a következő kiadáskor az új verzió alá kell tenni őket.

## 2026-12-31 – Claude (Anthropic) – ablakok elrendezése és gombjai (#33, #41, #42)

- A felugró ablakok méretei a `hvac_display.h` „Popups” részében számolódnak (`head_height`, `option_grid`, `list_layout`), LVGL nélkül tesztelve a rögzített Tessera-változat összes táblájának méretével, fekvő és álló helyzetben.
- A riasztáslista egy hasáb; ha nem fér el, kettő. Ez 12 névnél a három 3,5″-os táblán (`jc3248w535`, `waveshare35`, `wt32sc01plus`) fordul elő. Átlagos betűszélességnél 12 darab 24 bájtos név mindenhol elfér; csupa nagybetűs, hosszú nevekből ezeken a táblákon fekve 10 látszik, a többit „…” jelzi.
- Később megjelenő gombot is az `open()` alatt kell létrehozni (`PopupKey::make`, `hide`), a válasz csak feliratot és helyet ad neki (`show_as`). Ezt a `test_popup_code` a forrásból ellenőrzi.
- Nyitva: 320×240-en 11–12 opciónál a gombok csak kb. 18 képpont magasak (eddig 22), mert a bezáró gomb alatt kevesebb a hely. Valódi kijelzőn nincs kipróbálva (`docs/KIJELZOS-PROBA.md` 3.6–3.8).

## 2026-12-31 – Claude (Anthropic) – visszajelzés, előzménykérés, léptetés, dokumentáció (#37, #38, #39, #43)

- Pontosítás a #41-hez: 12 hosszú, csupa nagybetűs név nemcsak fekve, hanem állva sem biztos, hogy elfér a három 3,5″-os táblán (`jc3248w535`, `waveshare35`, `wt32sc01plus`); ilyenkor ott is „…” zárja a listát.
- A `docs/KIJELZOS-PROBA.md` `fmt` 3-as sorai a 2. szakaszból a 9. szakaszba kerültek: a korábbi bejegyzésekben említett 3.4–3.8 most 9.4–9.8. A 3. szakasz számozása nem változott.
- Az értéket és opciót küldő ablak a megerősített kapcsolás visszajelzését használja. A szerződés nem mondja meg, melyik elem mutatja a beállított értéket, ezért a plugin a kártya elrendezéséből következtet (`shows_tap`): felirat az érintési terület közepén, állássáv a terület közelében. „Nem látszik változás” csak biztos találatnál jelenik meg. Ha a kártya elrendezése változik: `node tools/gen_card_layouts.mjs <kártya klón>`.
- Az integráció `too_often` hibakódja a Tessera appon át nem jut el a pluginhoz, ezért a plugin maga várja ki a 2 másodpercet (`HistoryPace`), és ismeretlen hibánál egyszer újra kér. Valóban hiányzó előzménynél a „nincs adat” így kb. 2 másodperccel később jelenik meg.
- Nyitva: a trend-ablak új rajznál nyitva marad (a #37 csak a két küldő ablakról szól); azonos kezdetű, a rajzon levágott opcióneveknél a „Nem látszik változás” téves lehet. Valódi kijelzőn nincs kipróbálva (`docs/KIJELZOS-PROBA.md` 8.5, 8.10–8.12, 9.9).

## 2026-12-31 – Claude (Anthropic) – riasztáslisták, számok az ablakokban, közös szerződés (#36, #40)

- A `docs/DISPLAY.md` a három tárolóban közös, végleges szöveg; a `fmt` 3 marad. A `decimal` mező elhagyható, ezért régi integrációval is működik minden, ponttal.
- Az `an` és az `a` egyetlen 2068 bájtos pufferben áll (`alarm_lists`), mert egyszerre nem lehet mindkettő a leghosszabb. A képes csempe becslése 9526 B, a manifest 12800 B (a tartalék a korábbival közel azonos).
- Az ArduinoJson a legfeljebb 7 jegyű törtet `float`-ként tárolja, ezért a válaszok számait `clean_number` állítja vissza. Új számmezőt is ezen át kell olvasni. 7 értékes jegynél az utolsó jegy eltérhet.
- Az integráció oldala külön PR: a `decimal` küldése, a kis értékek kerekítése (`0,042`) és a 48 bájtnál hosszabb opciók kihagyása (#34). Addig a kis értékek innen egy tizedesre kerekítve érkeznek.
- Valódi kijelzőn nincs kipróbálva (`docs/KIJELZOS-PROBA.md` 5.3, 8.13, 9.10, 9.11).

## 2026-12-31 – Claude (Anthropic) – 0.9.0 próbakiadás előkészítése

- A manifest verziója 0.9.0. A „-beta.1” csak a kiadás címkéjében szerepel (`v0.9.0-beta.1`), mert a hivatalos ellenőrzés a CHANGELOG első fejlécét a manifest verziójával veti össze.
- A „Kiadatlan, a 0.8.0 után” tételek a CHANGELOG új 0.9.0 részébe kerültek, a 0.8.0 része újra a kiadott szöveg. Működő kód nem változott; új teszt védi a harangok neveinek szétválogatását vegyes rajzon.
- Következik: próba valódi kijelzőn a `docs/KIJELZOS-PROBA.md` szerint (az új pontok: 5.3, 8.5, 8.10–8.13, 9.4–9.11), utána a végleges kiadás. A próbához az integráció friss bétája is kell (`decimal`, 48 bájtos opciókorlát).

## 2027-01-01 – Claude (Anthropic) – README: fordítás Windowson futó build szerveren

- Tesztelői napló (ESPHome 2026.11.1, ESP32-P4, távoli fordítás Windows 11-en): az `esp_hosted` 3.1.0 egyik mintafájlja 267 karakteres útvonalra kerülne, a Windows alapkorlátja 260. A fordítás a plugin kódjáig nem jutott el, ezért a napló a plugin fordíthatóságáról semmit nem mond.
- A README magyar és angol része leírja a `LongPathsEnabled` beállítást. Működő kód nem változott.
- Nyitva: a tesztelő visszajelzése, hogy a beállítás után lefordul-e. Ha igen, a README-ből a „még nem próbáltuk ki” és a „not yet confirmed” kivehető.
