# HVAC Drawer – Tessera Plugin

Natív LVGL **Tessera** plugin ESP32 érintőkijelzőkre, amely a [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) Home Assistant Lovelace kártya szerkesztőjéből exportált kompakt gépészeti sémát (`hvac-tessera-v1`) jeleníti meg élő állapotokkal és érintéses vezérléssel.

## Funkciók

- **Natív LVGL rajzolás:** csővezetékek közegszínekkel, 19 gépészeti szimbólumkategória, élő értékfeliratok és riasztás-jelvények minden Tessera által támogatott ESP32 kijelzőn (2,8″–10,1″).
- **Érintéses vezérlés:** az interaktív (`toggle`) szimbólumokra koppintva közvetlenül kapcsolja a kötött Home Assistant entitást (`homeassistant.toggle`).
- **Teljes képernyős kártyanézet:** a csempe üres részére koppintva teljes képernyős nézet nyílik nagyobb érintési felületekkel.
- **Akár 12 Home Assistant entitás (`e1`–`e12`)** egyetlen csempén belül, a Tessera Plugin API `0.31` 1280 B (`OPTIONS_BYTES`) korlátjához tervezve.

## Telepítés Tesserába

1. Nyisd meg a **Tessera** alkalmazást Home Assistantban, majd lépj a **Plugins** fülre.
2. Kattints az **Add with a link** gombra, és add meg ennek a tárolónak a címét:
   `https://github.com/nomadbeni/tessera-hvac-drawer`
3. Pipáld ki a kijelző(ke)t, amelyekre telepíteni szeretnéd, majd alkalmazd (a Tessera belefordítja a firmware-be).
4. A **Layout** szerkesztőben helyezd el az **HVAC Schematic** (`Gépészeti séma`) csempét.
5. A **HVAC Drawer** kártya grafikus szerkesztőjében nyisd meg az **Import / Export** ablakot, válaszd a **Tessera (kompakt séma)** formátumot, másold át a `v1;…` szöveget a `schema` mezőbe, majd állítsd be az `e1`–`e12` entitásokat a kiírt táblázat alapján.

## Felelősség és védjegyek

Nem hivatalos bővítmény. Nem áll kapcsolatban a Home Assistant / Open Home Foundation, sem a Tessera projekt készítőivel. A Tessera licence AGPL-3.0; ez a tároló nem tartalmaz a Tesserából átvett kódot, kizárólag a nyilvános Plugin API (`0.31`) felületére épít MIT licenc alatt.

## MI-jelölés

A tárolóban minden kódot és leírást teljes egészében mesterséges intelligencia (Gemini, Google) készíti; minden kiadás előtt egy másik, független MI ellenőrzi.

---

## English summary

**HVAC Drawer – Tessera Plugin** is an unofficial, MIT-licensed native LVGL plugin for [Tessera](https://github.com/MaxGramser/homeassistant_espscreen) ESP32 touch displays (Plugin API `0.31`). It renders compact `hvac-tessera-v1` mechanical schematics exported from the [HVAC Drawer](https://github.com/nomadbeni/ha-hvac-drawer) Home Assistant Lovelace card, with live states for up to 12 entities (`e1`–`e12`), alarm badges, tap-to-toggle control (`homeassistant.toggle`), and a full-screen detail card.

### AI notice

All code and documentation in this repository are created entirely by AI (Gemini, Google) and reviewed by another independent AI before each release.
