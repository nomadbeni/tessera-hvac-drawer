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
- Az értéket és opciót küldő ablak ugyanazt a visszajelzést használja, mint a megerősített kapcsolás (`tell_tap`, `ask`). Számérték csak a várakozó érintési területen fekvő elemnél számít válasznak; ha az új érték máshol vagy nem látszik a rajzon, 10 másodperc után „Nem látszik változás” jelenhet meg.
- Az integráció hibakódja (`too_often`) nem jut el a pluginhoz: a Tessera app minden elutasításnál ugyanazt a mondatot adja. Ezért a plugin maga várja ki a 2 másodpercet (`HistoryPace`), és ismeretlen hibánál egyszer újra kér. Valóban hiányzó előzménynél a „nincs adat” így kb. 2 másodperccel később jelenik meg.
- A PR #31 a 0.8.0 kiadása után olvadt be, ezért a pótolt CHANGELOG-bejegyzése is a kiadatlanok között van.
- Nyitva: a trend-ablak új rajznál nyitva marad (a #37 csak a két küldő ablakról szól). Valódi kijelzőn nincs kipróbálva (`docs/KIJELZOS-PROBA.md` 8.5, 8.10, 8.11, 9.9).
