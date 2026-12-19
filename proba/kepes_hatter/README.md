# HVAC képháttér próba (eldobható plugin)

**English:** a throwaway test plugin for Tessera. It shows a fixed picture behind a live LVGL layer, with calibration crosses, about 60 invented values, flow dashes and a strip of measurements, to find out on a real display whether this way of drawing is good enough. It controls nothing and reads no entity (except the optional picture of an `image` entity). Setup steps below are in Hungarian. The code and this text were made entirely by AI; an independent AI reviewed the code before the first upload, and no real display has run it yet.

Ez **nem** a HVAC Drawer plugin új változata, csak egy próba. Azt méri meg egy valódi kijelzőn, hogy használható-e a következő módszer: a háttér egy kész kép, és a plugin csak az értékeket, az állapotokat és az áramlást rajzolja fölé. Minden név és érték kitalált, a plugin semmit nem kapcsol. A meglévő `hvac_drawer` plugin mellé telepíthető, azt nem érinti.

> **MI-jelölés:** a kódot, a képet és a leírást teljes egészében MI készítette. Az első feltöltés előtt egy független MI átnézte a kódot; valódi kijelzőn még nem futott. Nem hivatalos termék, nem áll kapcsolatban a Tessera projekttel.

## Set up

### Telepítés

1. Nyisd meg a Tessera appban a **Pluginok** oldalt, és válaszd a **Hozzáadás hivatkozással** lehetőséget.
2. Válts a **Branch tesztelése** fülre. (A „Kiadás” fül a tároló legújabb kiadását venné, abban ez a mappa nincs benne.)
3. **GitHub-hivatkozás:**
   `https://github.com/nomadbeni/tessera-hvac-drawer/tree/proba-kepes-hatter/proba/kepes_hatter`
4. **Branch:** `proba-kepes-hatter`. Az alapértelmezett `main` értéket írd át.
5. **Kijelzőn:** válaszd ki a kijelzőt, majd nyomd meg a hozzáadás gombot. Az app ekkor új firmware-t fordít és telepít, ez eltarthat egy ideig.
6. A szerkesztőben tegyél egy **új, üres oldalra** egy „Képháttér próba” csempét, lehetőleg **teljes oldalas** méretben (ha ez nem választható, 5x5). Entitás és beállítás nem kell hozzá.
7. Nem kötelező: tehetsz ki egy „Képentitás próba” csempét is, és választhatsz hozzá egy `image` entitást. **Egyszerre csak az egyik próbacsempe legyen kint:** közös mérőt használnak, és elrontják egymás számait.

Tudnivalók:

- **Kiadások:** ha a tárolónak van kiadása, a „Kiadás” fül mindig azt használja. A „Branch tesztelése” fül a megadott ágat veszi, a kiadásoktól függetlenül.
- **Perjel az ág nevében:** a hivatkozásban az ág neve csak egyetlen szakasz lehet. Egy `proba/valami` nevű ágnál az app rossz mappát keresne, ezért a próbaág neve kötőjeles.
- **Új változat:** az app egy adott commitot telepít. Ha az ágra újabb commit kerül, azt frissítésként ajánlja fel.

### Próba

Egy érintés a következő módra vált. A mód neve a bal felső mérősáv első sorában áll.

| Mód | Mi látszik |
|---|---|
| 1/5 Minden | kép, értékek, jelek, áramlás, keresztek |
| 2/5 Csak a kép | csak a háttérkép |
| 3/5 Kép és keresztek | a kép, rajta az élő lila keresztek |
| 4/5 Csak az élő réteg | minden, ami élő, kép nélkül |
| 5/5 Áramlás nélkül | mint az első, de az áramlás áll és nem látszik |

Minden módban várj **legalább 15 másodpercet**, hogy a mérősáv számai beálljanak.

### Mit nézz meg

- **Illeszkedés:** a négy sarokban és középen a képen egy 1 képpontos kereszt van, az élő réteg egy rövidebb lila keresztet rajzol pontosan a közepére. Ha a lila vonal a kép vonala *mellett* fut, a két réteg elcsúszott. Ez csak akkor igaz, ha a mérősáv `100.0 %` nagyítást ír. Más nagyításnál kb. 1 képpont eltérés kerekítés, nem hiba.
- **Élesség:** a bal alsó keretben 1 és 2 képpontos vonalak vannak fehér (világos témában fekete), piros és kék színben. A 14-es méretű szövegsor alatt ugyanaz a sor élő szövegként is ott áll. Hasonlítsd össze a kettőt. A Tessera a képet JPEG formátumra alakítja (85-ös minőség, 4:2:0 színfelbontás), ezért az 1 képpontos piros és kék vonalak kisebb elmosódása várható. Éppen ezt az átalakítást értékeljük: elég jó-e így a kép normál nézési távolságból.
- **Áramlás:** a fehér szaggatás másodpercenként lép egyet a nyilak irányába. Nézd meg, hogy villan-e közben a kép, és egyszerre lép-e minden cső.
- **Érintés és lapozás:** akad-e a módváltás és az oldalak közti lapozás.

### Milyen képeket küldj vissza

1. Az egész kijelző az 1/5 módban, szemből, úgy, hogy a mérősáv olvasható legyen.
2. A mérősáv a 2/5, a 4/5 és az 5/5 módban (elég a bal felső sarok).
3. Közeli kép a 3/5 módban egy bal és egy jobb oldali sarok keresztjéről.
4. Közeli kép a bal alsó élességi keretről.
5. Ha van sötét és világos téma is: az 1/5 mód a másik témában.

Ha lehet, küldj egy 5 másodperces videót is az 1/5 módról.

### A mérősáv sorai

| Sor | Jelentés |
|---|---|
| `Csempe 1228×685 · kép 1228×685 · 100.0 %` | A csempe belső mérete, a kép megjelenített kerete, és a kép nagyítása az eredetihez képest. A számok itt csak példák. |
| `Kép: látszik, 1234 ms` | A kép állapota, és a kéréstől a megjelenésig eltelt idő. Ebben benne van az app letöltése és átalakítása is. Ha az oldal már korábban elkészült a háttérben, az óra az oldal megjelenése utáni első másodpercben indul, így legfeljebb 1 másodperccel kevesebbet mutathat. `< 1000 ms`: a kép még ez előtt megjött. Újabb megnyitáskor gyorsabb lehet, mert az app megőrzi a képet. |
| `Rajzolás 20 ms · max 35 ms · 2×` | Az utolsó másodperc leghosszabb rajzolása, a módváltás óta mért leghosszabb, és az utolsó másodperc rajzolásainak száma. Az LVGL rajzolásának kezdetétől a végéig tart, a panel saját frissítési ideje nincs benne. |
| `Hurok 30 ms · max 60 ms` | A leghosszabb szünet a kijelző fő ciklusának két köre között. Kb. 16 ms a nyugalmi érték; ennyi ideig nem reagál a kijelző. Minden mást is tartalmaz, ami a kijelzőn fut. |
| `RAM 120 + 20000 kB` | Szabad belső memória + szabad PSRAM. |

Ha a csempe egy ideig nem látszott (másik oldal, készenlét), a rajzolás és a hurok mérése újraindul. A `max` értékben módváltás után az első, teljes újrarajzolás is benne van.

Ha a kép nem jön meg, a sáv ezt kiírja, és az élő réteg kép nélkül is megjelenik. Ilyenkor a sávról készült fénykép is hasznos.

### A „Képentitás próba” korlátja

Ez a csempe a Home Assistant `/api/image_proxy/<entitás>` útját próbálja ki. Az app a képet a címe szerint órákig megőrzi, és ez a cím mindig ugyanaz, ezért ha az entitás képe megváltozik, a csempe akár órákig a régit mutatja. A próbához ez elég: azt nézzük, hogy a kép ezen az úton egyáltalán megérkezik-e.

### Eltávolítás

1. Töröld a próbacsempéket (vagy a próbaoldalt) a szerkesztőben.
2. A **Pluginok** oldalon vedd ki a pipát a kijelző mellől ennél a pluginnál, és távolítsd el. Az app ekkor új firmware-t készít a plugin nélkül.
3. Ezután a hivatkozással hozzáadott bejegyzés is törölhető.

## Privacy

A háttérképet a Tessera app a `raw.githubusercontent.com` címről tölti le, ezért a GitHub látja az otthoni hálózat nyilvános címét és a letöltés idejét. A plugin nem küld entitást, értéket vagy más adatot. A „Képentitás próba” csempe a Home Assistant saját képét mutatja, ahhoz nem kell külső szolgáltatás.

(English: the app downloads the picture from GitHub, which sees the public address of your network and the time. The plugin sends no data of your home.)

## Hogyan készült a kép

A `kep/rajzol.py` állítja elő a `kep/sotet.png` és a `kep/vilagos.png` képet (1228x685 képpont), és ugyanabból a leírásból a `components/hvac_picture_test/scene.h` táblázatait. A rajz elemei a HVAC Drawer kártya (MIT) saját szimbólumai és csövei, a felirat betűtípusa Roboto (a képbe rajzolva).

```bash
python3 kep/rajzol.py --card <ha-hvac-drawer.js> --fonts <mappa a Roboto-400.ttf és Roboto-700.ttf fájllal>
```

Playwright és Chromium kell hozzá, hálózat nem. Ha a kép változik, a `.cpp` fájlban növeld a címek végén a `?v=` számot, mert az app a képet a címe szerint órákig megőrzi.

Licenc: MIT (a tároló `LICENSE` fájlja).
