# Ellenőrzés: v0.5.0 (képes csempe, `hvac_drawer` Tessera plugin)

- Dátum: 2026-12-20
- Ellenőrző: Claude Opus 5.5 (Anthropic), független munkamenet; a kód írásában nem vett részt
- Vizsgált ág / commit: `kepes-kijelzo`, még nem commitolt változtatás az `origin/main` fölött
- Eredmény: **elfogadva megjegyzésekkel**. Blokkoló (P1) hiba nincs. A három P2 hibát kiadás előtt érdemes javítani.

## Lefuttatott ellenőrzések

- `tests/test_display.cpp` ASan + UBSan alatt, `-Wall -Wextra -Werror`: sikeres, 69955 ellenőrzés. Memóriabecslés 6006 B, a manifestben 8192 B.
- A régi séma egységtesztje: sikeres, 2467 ellenőrzés (13798 B a 14336 B-ból).
- `tools/gen_vectors.py --check`: naprakész.
- Hivatalos plugin-ellenőrző: sikeres (egy javaslat: nincs `store.png`).
- Firmware-fordítás a `jc8012p4a1` kijelzőre, Tessera 0.4.124: sikeres. Kijelzőre nem került.
- Hivatalos PC-s előnézet, magyar nyelven, kitalált adatokkal. Kétféle fordítás:
  - ASan + UBSan, 1228×685-ös kép 1:1 méretben: megjelenésváltás, értékváltozás, új `rev`, képhibák, hibaüzenetek, teljes képernyős kártya, 400 rontott üzenet, 60 elrendezés- és oldalváltási kör. Nem volt összeomlás, sem ASan- vagy UBSan-jelzés. A memóriahasználat a körök alatt nem nőtt (531–560 MB között ingadozott).
  - Változatlan plugin ellenőrzők nélkül, kicsinyített képpel: az érintéses forgatókönyvek mind sikeresek.
- Az érintéses forgatókönyvek ASan alatt is lefutottak, de ehhez a próbamásolatban meg kellett emelni a hosszú nyomás határát: a lassú fordításban egy teljes újrarajzolás kb. 430 ms, ezért a koppintás tartásnak számított. Itt két ellenőrzés (Mégse, bezáró gomb) azért jelzett hibát, mert a próba 0,5 s után nézte az ablakot; a napló szerint az ablak bezárult, és művelet nem ment ki. Az ellenőrzők nélküli fordításban mindkettő sikeres.
- Egy korábbi futás ütközött egy másik előnézettel; annak eredményeit elvetettem, a lépéseket megismételtem.

### A szerző által ki nem próbáltnak jelzett részek

| Rész | Eredmény |
|---|---|
| `rev` élő cseréje | A kép a teljes újrarajzolással azonos. A nyitott ablak bezárul; a közben leadott koppintás vagy nem megy ki, vagy a régi `rev` értékkel, amelyet az integráció kódja elutasít. |
| Megjelenésváltás | A csempe jó, visszaváltás után képpontra azonos. Nyitott ablaknál hiba: P2-1. |
| Értékek élő cseréje | A részleges és a teljes újrarajzolás képe azonos, maradvány nincs. |
| „Kapcsolás” | Pontosan egy művelet, helyes `rev` és index; az ablak bezárul. |
| 10 másodperces jelzés | Megjelenik, elfér, magától eltűnik. |
| Magyar szövegek | Minden megnézett üzenet elfér a teljes méretű csempén. |

## Ellenőrzőlista

| Pont | Eredmény | Megjegyzés |
|---|---|---|
| A személyes adat, MI-jelölés, licenc | ✅ | Nincs tiltott e-mail, link, IP vagy belső útvonal; az MI-jelölés megvan. A Tessera forrásával soronként összevetve csak szokásos API-hívások egyeznek. Commit még nincs, az üzenet nem volt ellenőrizhető. |
| B biztonság | ✅ | Csak koppintásra küld műveletet, saját `rev` értékkel. Rontott bemenet nem okozott hibát. |
| C működés | ⚠️ | P2-1, P2-2, P2-3, P3-1 |
| D szakmai helyesség | ✅ | A jelek jelentése következetes. |
| E megjelenés | ⚠️ | Mind a 13 jel alakban is különbözik mindkét megjelenésben. P3-2, P3-3 |
| F manifest, CI, telepítés | ✅ | A CI-teszt megáll az ellenőrzők hibáján. A README lépései a kóddal egyeznek. |
| G dokumentáció | ⚠️ | P3-4. A `docs/DISPLAY.md` azonos a kártya és az integráció példányával. |

## Talált hibák

| # | Súlyosság | Hely | Leírás | Javaslat |
|---|---|---|---|---|
| P2-1 | ⚠️ | `hvac_display.cpp:656` (`TapPopup`) | Ha nyitott ablak mellett vált a megjelenés, a kérdés halvány szürke marad a fehér lapon, gyakorlatilag olvashatatlan, a „Kapcsolás” viszont működik. A Mégse gomb sötét marad. | `on_theme()` a kérdés és a két gomb színének újraállításával. |
| P2-2 | ⚠️ | `hvac_display.cpp:655`, `:709` | A kérdés („Kapcsolod a megérintett elemet?”) nem mondja meg, melyik elemről van szó, és a rajz sem jelöli. Az érintési terület legalább 7 mm-re nő, átfedésnél a legközelebbi közép nyer, így szomszédos elemnél a megerősítés nem véd a félreérintéstől. | Az ablak nyitása előtt keretezze a kiválasztott területet (a küldés utáni keret erre alkalmas). Később a név is bekerülhet a formátumba. |
| P2-3 | ⚠️ | `hvac_drawer.cpp:600` (`ConfirmPopup`), a mostani kiadásban is | A régi sémacsempe ablakában a „Kapcsolás” gomb a bezáró gomb alsó része alá ér. A 65 képpontos gomb közepe alatt 20, 24 és 28 képponttal koppintva `homeassistant.toggle` ment ki; 0 és 14 képpontnál nem. Aki bezárni akar, kapcsolhat. Nem ez a változtatás okozta. | Az új ablak megoldása: a szöveg magassága legalább `c.key` legyen. Az új ablaknál ugyanez a próba semmit sem küldött. |
| P3-1 | ⚠️ | `hvac_display.cpp:539` (`take_sent_tap`) | Nem nézi a `rev` értéket, ezért csere közben a „várakozás” keret rövid ideig más elemen jelenhet meg. Csak kijelzési hiba; kódolvasásból, nem előidézve. | A `rev` eltárolása és összevetése. |
| P3-2 | ⚠️ | `hvac_display.cpp:579` (`draw_value`) | A kártya valódi rajzán a képbe rajzolt értékdoboz fölött a plugin saját alapja is látszik: „doboz a dobozban”. 1:1 méretben, a vizsgált rajzon feliratot nem takar; kicsinyített képen a feliratokra ráérhet, mert a szöveg nem kicsinyedik. | Nyugalmi állapotban keret nélkül, a doboz színével, vagy a kártya ne rajzoljon dobozt. A közös formátumban érdemes rögzíteni. |
| P3-3 | ⚠️ | `hvac_display.cpp:584` | Az érték melletti kis figyelmeztető háromszögben a felkiáltójel alig olvasható; az alakja így is eltér a hibáétól. | Nagyobb kis jel, vagy ebben a méretben jel nélküli háromszög. |
| P3-4 | ⚠️ | `README.md:20` | Az `f` jelnél „háromszög” áll, a kódban négyzet; a háromszög a `w`. | A szöveg javítása. |

## A régi sémacsempe

A kódja a közös segédek új fájlba helyezésén és az új csempe bejegyzésén kívül nem változott. A szerző régi és új előnézeti képei a csempéről és a kártyáról bájtra azonosak, a teljes oldal képe csak az óránál tér el.

## Az ellenőrző saját javításai

- nincs

## Ami nem volt ellenőrizhető

- Valódi kijelző: a kirajzolás ideje, a tényleges memória- és veremhasználat. Az első próbánál külön nézendő, hogy a rövid koppintás a teljes méretű csempén mindig koppintás marad-e: ha egy újrarajzolás megközelíti a 400 ms-ot, a Tessera tartásnak veszi, és nem történik semmi.
- Valódi Home Assistant és a művelet végrehajtása; az integráció elutasítását a kódja alapján állapítottam meg.
- A legnagyobb üzenet mérete (kb. 2526 B a 2600 B-os keretből) számított érték.
