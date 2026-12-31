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
