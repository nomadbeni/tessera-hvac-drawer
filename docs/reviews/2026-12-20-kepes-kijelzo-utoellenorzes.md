# Utóellenőrzés: v0.5.0 (képes csempe, `hvac_drawer` Tessera plugin)

- Dátum: 2026-12-20
- Ellenőrző: Claude Opus 5.5 (Anthropic), független munkamenet; a kódot nem ő írta, az első ellenőrzést ő végezte
- Vizsgált ág / commit: `kepes-kijelzo` @ `d66ddd7`
- Előzmény: `2026-12-20-kepes-kijelzo.md`
- Eredmény: **elfogadva megjegyzésekkel**. Blokkoló hiba nincs, a három P2 hiba javítva. Pull requestként beküldhető, a tulajdonos jóváhagyása után beolvasztható.

## Lefuttatott ellenőrzések

- `tests/test_display.cpp`: 70447, `tests/test_schema.cpp`: 16849 ellenőrzés, mind sikeres (ASan + UBSan, `-Werror`).
- `tools/gen_vectors.py --check`: naprakész. Hivatalos plugin-ellenőrző: sikeres.
- Firmware-fordítás a `jc8012p4a1` kijelzőre: sikeres. Kijelzőre nem került.
- Hivatalos PC-s előnézet magyarul, 1:1 méretben, ASan + UBSan alatt: keret, ablak, értékek, régi ablak, 400 rontott üzenet, 60 elrendezés- és oldalváltási kör. Nem volt összeomlás vagy jelzés, a memóriahasználat nem nőtt. Ehhez a próbamásolatban a hosszú nyomás határa meg volt emelve, mert ez a fordítás lassú.
- Ugyanezek a keret-, ablak- és értékpróbák a változatlan pluginnel, ellenőrzők nélkül: sikeresek. A keret- és ablakpróbáknál itt a próba útvonalhibája miatt a háttérkép hiányzott; ez az eredményt nem érinti. Az értékpróbát képpel megismételtem.

## Az első ellenőrzés hibái

| # | Állapot | Mit láttam |
|---|---|---|
| P2-1 | javítva | Megjelenésváltás után a nyitott ablak képpontra azonos egy frissen nyitottal. |
| P2-2 | javítva | A kiválasztott terület kerete nyitott ablaknál látszik. Mégse, bezáró gomb, ablak melletti koppintás, új `rev` és nem elérhető entitás után nyom nélkül eltűnik. |
| P2-3 | javítva | A régi ablakban a bezáró gomb 21 pontján koppintva nem ment ki művelet, mindkét fordításban. A Mégse nem küld, a „Kapcsolás” pontosan egyet küld. |
| P3-1 | javítva | A várakozást jelző keret csak azonos entitásnál és `rev` értéknél jelenik meg (kód és egységteszt). |
| P3-2 | javítva | Az érték a kártya dobozán, saját doboz nélkül áll, mindkét megjelenésben olvasható. Hibánál piros keretet kap. Hosszú szöveg és hiba után a kép azonos a kiindulóval. |
| P3-3 | javítva | A kis háromszög felkiáltójele olvasható. |
| P3-4 | javítva | A README a kóddal egyezik. |

A README és a CHANGELOG állításai igazak; a régi ablak hibája és az, hogy valódi kijelzőn nem volt próba, szerepel bennük. Teszt, ellenőrzés vagy korlát nem gyengült. Az első jelentés változatlanul került a tárolóba.

## Megmaradt megjegyzések

Egyik sem akadálya a kiadásnak.

| # | Súlyosság | Hely | Leírás | Javaslat |
|---|---|---|---|---|
| U-1 | ⚠️ | `hvac_display.cpp`, `TapPopup` | A képernyő közepén lévő elem keretét az ablak eltakarhatja, ilyenkor a kérdés továbbra sem azonosítja az elemet. | Az elem neve kerüljön be a közös formátum következő változatába. |
| U-2 | ⚠️ | `hvac_drawer.cpp`, `ConfirmPopup` | Nincs `on_theme()`, ezért nyitott ablaknál megjelenésváltáskor a kérdés itt is olvashatatlanná válhat (kódolvasásból). Korábbi hiba, ritka helyzet. | Ugyanaz a néhány sor, mint az új ablaknál. |
| U-3 | ⚠️ | `hvac_display.cpp`, `draw_value` | A doboznál szélesebb szöveg háttér nélkül lóg ki, csőre is ráérhet. A próbált, szándékosan túl hosszú értékek olvashatók maradtak. | Elég a kártyán szélesebb helyet hagyni. |
| U-4 | ⚠️ | `docs/DISPLAY.md` | Nem rögzíti, hogy az érték alapját a küldő rajzolja a képbe; a plugin most már erre épít. | Egy mondat mindhárom példányba. |

## Az ellenőrző saját javításai

- nincs

## Ami nem volt ellenőrizhető

- Valódi kijelző: kirajzolási idő, memória, verem. Az első próbánál nézendő, hogy a rövid koppintás a teljes méretű csempén nem számít-e tartásnak (400 ms-os határ).
- Valódi Home Assistant.
