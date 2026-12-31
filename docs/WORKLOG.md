# Munkanapló

A legújabb bejegyzés alul. Röviden: mi készült el, mi maradt nyitva, mit kell tudnia a következőnek.

## 2026-12-31 – Claude (Anthropic) – élő riasztáslista és trendnyíl (#32, #35)

- Az azonos `rev` melletti frissítés a `hvac_display.h` `take_values` függvényébe került, így LVGL nélkül tesztelhető; a `change_to` ezt hívja.
- A függvény az `an`/`a` listát mindig átveszi, a trendjel változása pedig újrarajzolást kér. A nyíl szélessége a `TextFit::arrow` mezőben van.
- Nyitva: a már nyitott riasztásablak nem frissül élőben, csak a következő koppintás mutatja az új listát. Valódi kijelzőn nincs kipróbálva (`docs/KIJELZOS-PROBA.md` 3.4 és 3.5).
- A `CHANGELOG.md`-ben nem lehet „Kiadatlan” fejléc: a hivatalos Tessera-ellenőrzés szerint az első fejléc a manifest verziója. A kiadatlan tételek ezért a legutóbbi verzió alatt, megjelölve állnak; a következő kiadáskor az új verzió alá kell tenni őket.
