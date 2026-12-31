# Changelog

## 0.8.0

- **Valódi kijelzőn még nincs kipróbálva.**
- **Kiadatlan, a 0.8.0 után – Élő riasztáslista (#32):** a harang ablaka a menet közben érkező, megszűnő vagy cserélődő riasztásokat is a friss nevekkel mutatja. Eddig új rajz (`rev`) érkezéséig a régi lista maradt, vagy az ablak meg sem nyílt.
- **Kiadatlan, a 0.8.0 után – Trendnyíl (#35):** a nyíl akkor is frissül vagy eltűnik, ha csak a trend változik, az érték nem. A nyíl helye beleszámít az érték újrarajzolt és koppintható területébe, így a csempe jobb szélén sem lóg ki; az érték szövege a nyíl megjelenésekor nem mozdul el, ha van mellette hely.
- **Kiadatlan, a 0.8.0 után – Bezáró gomb (#33):** az opcióválasztó és a trend-ablak gombjai a cím és a bezáró gomb alatt kezdődnek, így nem takarják el, és a bezáró gomb helyére koppintva nem választanak opciót vagy időtávot.
- **Kiadatlan, a 0.8.0 után – Riasztáslista magassága (#41):** az ablak a nevek számához igazodik, így 12 név is teljes sorokkal látszik. Alacsony kijelzőn (3,5″-os, fekvő helyzetben) a hosszú lista két hasábba kerül. Ha így sem fér el, például csupa nagybetűs, hosszú neveknél, egész sorral, „…” jellel ér véget.
- **Kiadatlan, a 0.8.0 után – Ablakgombok (#42):** az opcióválasztó és az értékállító gombjai az ablak nyitásakor készülnek el rejtve, ezért nem írnak többé figyelmeztetést a naplóba.
- **Kiadatlan, a 0.8.0 után – Visszajelzés érték- és opcióküldésnél (#37):** az opcióválasztó és az értékállító után is megjelenik az „Elküldve…”, a „Nem ment el” és a „Nem látszik változás” sor, és keret jelzi az érintett területet. A szelep alatti állássáv elmozdulása is válasznak számít; ha a rajz a beállított értéket nem mutatja, vagy a kerekítés miatt nem változna, az „Elküldve…” figyelmeztetés nélkül tűnik el. Mindkét ablak bezárul, ha új rajz érkezik, vagy a rajz entitása elérhetetlenné válik.
- **Kiadatlan, a 0.8.0 után – Trend-ablak időtávváltása (#38):** gyors váltásnál a plugin megvárja az integráció 2 másodperces korlátját, és csak az utoljára választott időtávot kéri le. A korábbi görbe addig kint marad, hamis „nincs adat” üzenet nem jelenik meg.
- **Kiadatlan, a 0.8.0 után – Gyors léptetés (#39):** az értékállító `−` és `+` gombján minden gyors koppintás számít.
- **Kiadatlan, a 0.8.0 után – Szövegek (#43):** a régi v1 séma üzenete v3 exportot kér; a kijelzős próbalista memóriaadata és sorszámozása javítva.
- **Kiadatlan, a 0.8.0 után – Értékállító szélső esetei (PR #31, #29, #30):** az `1e-6` alatti lépésköz és a nagy értékek léptetése pontos, a lépésrácson kívüli kezdőérték változatlanul látszik, és léptetés nélkül a **Beállítás** nem küld műveletet. A hosszú név, tartomány és mértékegység nem vágódik el UTF-8 karakter közepén.
- **Kiadatlan, a 0.8.0 után – Hosszú riasztáslisták (#36):** a plugin minden névlistát megőriz, amely a szerződés 2400 bájtos keretébe belefér; eddig 511 bájt fölött egyik harang ablaka sem nyílt meg. Ha egy harang riaszt, de neve nem írható ki, az ablak a riasztások számát mutatja. A képes csempe memóriabecslése 12800 B.
- **Kiadatlan, a 0.8.0 után – Számok az ablakokban (#40):** a trend-ablak annyi tizedest ír, amennyi az értékekhez kell (`0,042`, nem `0.0`). A trend-ablak és az értékállító a rajz tizedesjelét használja, ha az integráció a `decimal` mezőben elküldi; enélkül pontot ír.
- **Kiadatlan, a 0.8.0 után – Pontatlan alapjel (#40):** 0,1-es lépésköznél az értékállító `21.300001144`-et írt, és `21.40000024`-et küldött. Most `21.3` látszik, és `21.4` megy ki.
- **Kiadatlan, a 0.8.0 után – Opciók hossza (tessera-hvac-drawer #34):** a 0.7.0-nál írt 64 bájtos opciókeret nem igaz, mert a Tessera a válasz szövegeit 48 bájtnál levágja. A közös szerződés (`docs/DISPLAY.md`) szerint az integráció a 48 bájtnál hosszabb opciót kihagyja; ehhez az integrációt kell frissíteni.
- **Alapjel és számérték állítása a kijelzőről (`NumberPopup`, #57):** a `hvac-display` 3 `d` rekord `"3"` jelzője (`number` / `input_number` érintési terület) koppintásra felugró értékállító ablakot nyit (`hvac_drawer/number` WS lekéréssel, `−`/`+` léptetéssel a `min`–`max` tartományban `step` lépésközzel, akár 6 tizedesjegyig, UTF-8-biztos szövegvágással, **Mégse** / **Beállítás** gombbal a `hvac_drawer.set_number` művelethez).
- Új jogosultságok a `tessera-plugin.yaml`-ban (`hvac_drawer.set_number`, `hvac_drawer/number`), magyar és angol fordítások, C++ egységtesztek és kijelzős próbalista 8. szakasz (`docs/KIJELZOS-PROBA.md`).
- Közös szerződés (`docs/DISPLAY.md`): `tap_kinds` az info válaszban, frissítési sorrend (plugin → integráció → kártya), automatikus `select`/`number` érintés pontos feltétele és `set_number` hibakódok.

## 0.7.0

- **Valódi kijelzőn még nincs kipróbálva.**
- **Közös formátum `hvac-display` 3:** elemnév (`tn`) a kapcsolási megerősítésnél, trendjel (`t`) a `V` értékeknél, riasztáslista (`an`/`a`) az `A` harangnál, `fmt` 3 `p` nélkül is elfogadható.
- **Trend felugró ablak:** `PopupWidth::WIDE`, a rajzterület magassága a `PopupContext::height`-hez igazodik, folytonos `Pen::line()` grafikon (`hvac_drawer/history` WS).
- **`select` / `input_select` opcióválasztó (#52):** `T` rekord `"2"` jelző, `SelectPopup` (2 oszlop, 64 B UTF-8 opciókeret, `hvac_drawer/options` WS és `hvac_drawer.select` művelet).
- **Színváltós ikonok (#55):** színezett képen csak a kézi/hiba/figyelmeztetés/nem elérhető (`m`/`f`/`w`/`u`) jelek jelennek meg külön.

## 0.6.2

- **Valódi kijelzőn még nincs kipróbálva.**
- **Nem friss kép jelzése** a képes csempén és a teljes képernyős nézetben (#16): ha a gépek színe egy régebbi képről látszik, mert az új kép (`p`) 10 másodperc alatt sem érkezett meg, a jobb felső sarokban kis üreges kör jelenik meg óramutatókkal, alul pedig a „Régi színek: az új kép nem érkezett meg.” sor. Ha a kép egyáltalán nem jött meg, üreges négyzet áthúzott képpel (a „A kép nem érkezett meg.” sor mellett, amely egy koppintás üzenete mögé kerülhet). A jelek alakban is különböznek, témaszerepekkel rajzolódnak, és nem takarják el a rajzot. A rendes, időben megérkező képcsere nem villant jelet: a 10 másodperc a régi kép első lemaradásától számít, nem minden újabb színezéstől. Új `rev` esetén a régi kép eddig is azonnal eltűnt, nem entitás esetén pedig üzenet áll a rajz helyén, ezért ezekhez nem kell jel. A kapcsolat megszakadását a plugin nem látja (a Tessera erről nem szól a pluginnak); ezt a kijelzős próba ellenőrzi.
- Új ellenőrzőlista az első valódi kijelzős próbához: `docs/KIJELZOS-PROBA.md` (rövid koppintás és hosszú nyomás, témaváltás nyitott ablakkal, kép nélküli mód, Wi-Fi megszakadás, memória- és veremcsúcs, a 0.6.1 javításai és az új jelek).
- Új egységtesztek a jel döntési szabályára, alakjára és helyére.

## 0.6.1

- **Valódi kijelzőn még nincs kipróbálva.**
- Biztonsági javítások a képes csempében (#15):
  - A megerősítő ablak **Kapcsolás** gombja egyszer küld: ha a Tessera az ablakot csak később zárja be, egy gyors második koppintás nem küldi el újra a `hvac_drawer.tap` kérést.
  - Ha a rajz elemei vagy érintési területei máshová kerülnek, a kiemelő keret akkor is eltűnik, ha a `rev` (hibásan) nem változott.
  - Ha az új kép címére a Tessera először azt feleli, hogy nincs kép (lassú gép, vagy az előző kép késve érkező válasza), a csempe 10 másodpercig még „Kép betöltése…” üzenetet mutat, és csak utána írja ki, hogy a kép nem érkezett meg. Eddig ez rövid ideig hibaüzenetként felvillanhatott.
  - A „más méretre készült” sor `x` jelet ír, ahol a kijelző betűkészletében nincs `×` (mint a csempe saját méretkiírása).
  - A szelepállás-sáv a kép jobb szélén kezdődő elemnél sem lóg ki a képből.
  - Védelmi javítások a beolvasásban: a szöveg másolásakor a karakterhossz vizsgálata is csak a saját szövegén belül olvas (eddig a következő jelnél állt meg), és az újra használt leírás nem őrzi meg az előző rajz világos képét.
- Új egységtesztek ezekre.

## 0.6.0

- **Valódi kijelzőn még nincs kipróbálva.**
- **A gépek az állapotuk színét veszik fel a képen**, mint a kártyán (pl. járó szivattyú, égő láng). A színezett képet a HVAC Drawer integráció 0.2.0 készíti; a plugin a kép új verzióját (`p`) kéri le, és a régi képet az új megérkezéséig kint hagyja. Az állapotjelek megmaradnak, így nem csak a szín mutatja az állapotot.
- Adatformátum: `hvac-display` 2 (`docs/DISPLAY.md`). A színezés nélküli, régebbi küldeményt (`fmt` 1) továbbra is megjeleníti.

## 0.5.0

- **Valódi kijelzőn még nincs kipróbálva**: az egységtesztek, a hivatalos plugin-ellenőrző és a firmware-fordítás futott le.
- Új csempe és teljes képernyős kártya: **Gépészeti rajz (kép)**. A HVAC Drawer kártya kész képet küld a Home Assistantnak, a kijelző ezt mutatja 1:1 méretben, és csak az élő elemeket rajzolja fölé: értékek három szövegméretben, állapotjelek (alakban is különböznek), szelepállás-sáv, álló áramlásnyíl, harang a riasztások számával. A HVAC Drawer Home Assistant integrációja kell hozzá; a közös adatformátum: `docs/DISPLAY.md`.
- Egyetlen entitást (a rajz képentitását) kell kiválasztani, entitáslistát és sémasorokat nem kell bemásolni. Legfeljebb 120 élő elem és 40 érintési terület.
- Entitás nélkül a csempe kiírja a pontos belső méretét: ezt kell a kártya küldésablakában megadni.
- Érintés: `hvac_drawer.tap` művelet (új engedély a manifestben). Csak a rajzzal együtt közzétett, kapcsolhatónak jelölt elemek kapcsolhatók; ahol a rajz kéri, megerősítő ablakkal. A kijelző jelzi az elküldést, és azt is, ha nem látszik változás.
- Érthető üzenet, ha az entitás nem elérhető, nem a HVAC Drawer rajza, újabb formátumú, hiányos vagy túl nagy, ha a kép nem jön meg, ha a kijelző nem mutat képet, vagy ha a kép más méretű csempéhez készült.
- A megerősítő ablak mellett keret mutatja, melyik elemről szól a kérdés.
- Javítás a korábbi sémacsempében (a már kiadott változatokat is érintette): a megerősítő ablakban a **Kapcsolás** gomb a bezáró gomb alsó része alá ért, ezért a bezáró gomb alsó részére koppintva a plugin kapcsolhatott. A gombok mostantól a bezáró gomb alatt vannak.
- A korábbi sémacsempe egyébként változatlanul működik; a neve mostantól jelzi, hogy ez a régebbi módszer.
- Új egységtesztek (`tests/test_display.cpp`), véletlenszerűen rontott bemenettel is.

## 0.4.0
- Állapot: fejlesztői változat. A 0.3.1 egy valódi kijelzőn már rajzolt; ez a változat az ott látott megjelenési hibákat javítja, a kijelzős próbája még hátravan.
- Új: **`hvac-tessera-v3` séma** (a HVAC Drawer kártya következő kiadásától exportálja). A szimbólumrekord a forgatás után a rajz szerinti méretet is hordozza (`S<kind><xy><rot><w><h>…`), az entitásindex `0`–`h`. A `v2` séma továbbra is olvasható (egyforma, névleges szimbólumméret, `e1`–`e12`).
- Új: **Szimbólumonkénti méret:** a szimbólum a rajz szerinti méretben jelenik meg, így a csövek a széléhez érnek. A túl kicsi szimbólum arányosan nagyobb lesz (érinthetőnél legalább 7 mm, kártyán 8 mm; egyébként 4 mm, kártyán 5 mm), az érintésvizsgálat ugyanezt a dobozt használja. A doboz egyik oldala sem nőhet a rajzterületnél nagyobbra (egy kézzel írt, szélsőségesen elnyújtott méret sem takarhatja el a csempét). A csak vonalakból és téglalapokból álló rajzok (tartály, kazán, radiátor…) a dobozt tengelyenként kitöltik, a kört vagy ívet tartalmazók (szivattyú, ventilátor, mérő…) arányosak maradnak.
- Javítás: **Kontraszt:** a szimbólum doboza eddig az állapot tónusával telt ki (pl. bekapcsolt `binary_sensor` → világos „jó” tónus), és elnyelte a mindig `INK` színű rajzot. Mostantól a doboz semleges (`KEY`), a rajz és a szelepállás-sáv az állapot tónusát kapja, és működés, fűtés, hűtés és hiba közben 2 px-es keret is jelzi az állapotot, így nem csak a szín mutatja.
- Új: **18 entitás:** `e13`–`e18` opció (összesen 21 opció a 24-ből), HU/EN felirattal; a harang legfeljebb 18 entitást fog össze.
- Változás: `memory` 13 312 B helyett 14 336 B (becslés 13 798 B: 6 entitásállapot és a szimbólumméret).
- Új: Egységtesztek a v3 nyelvtanra, a szimbólumdobozra, az érintésvizsgálatra és a rajzok arányára; a közös v3 vektorok mellett a befagyasztott v2 vektorok is futnak.

## 0.3.1
- Állapot: fejlesztői változat; valódi Tessera kijelzőn még nem próbálták.
- Javítás: **A csempe mindig az „Illessz be HVAC sémát” üzenetet mutatta**, akkor is, ha a `schema` lista ki volt töltve. A plugin az opciókat (`schema`, `animate`, `confirm`, `e1`–`e12`) az `on_state` adataiban (`data["options"]`) kereste, de a Tessera ezeket csak a `Tile::create()` kapja meg (`TileContext.options`, a létrehozás után már nem érhetők el). Az `on_state` adataiban csak az entitások állapota jön (`entities.<opció>`). Mostantól a csempe a `create()`-ben tölti be az opciókat, az `on_state` csak az állapotokat frissíti.
- Javítás: Az érintéskezelő (`act_on_hit`) maga is ellenőrzi, hogy a szimbólum entitásindexe érvényes-e. A `hit()` eddig is csak kötött szimbólumot adott vissza, így ez csak védőfeltétel.
- Javítás: A teljes képernyős kártya (`CardContext`) nem kap saját opciókat. A csempe ezért a létrehozáskor elteszi az opcióit a pluginban (JSON, csempeindexenként), és a kártya onnan olvassa vissza. Minden élő csempének egy bejegyzése van, amelyet a csempe megszűnésekor töröl, így a csempék száma nincs korlátozva, és egy képernyőn lévő csempe opciói nem vesznek el. A 2048 B-nál nagyobb opció-JSON nem kerül eltárolásra (a Tessera legfeljebb 1280 B-ot küld), az olvashatatlan bejegyzés pedig törlődik; mindkét esetben a kártya az üres séma üzenetét mutatja. A kapcsolás, a megerősítés és a riasztáslista az entitásazonosítókat már nem az állapotadatokból veszi (ott nincsenek), hanem a csempe opcióiból.

## 0.3.0
- Állapot: fejlesztői változat (#6); valódi Tessera kijelzőn még nem próbálták, a valós kijelzős próba (#6 utolsó pontja) nyitott. A CI csak a fordítást, a hivatalos plugin-ellenőrzőt és az egységteszteket futtatja.
- Új: **#6, szimbólumrajzok:** a 19 kategória (és a `cu`/ismeretlen) saját rajzot kap vonalakból, keretes téglalapokból, körökből és félívekből, a `rot` szerint elforgatva, témaszerepben (`theme::INK`, a kitöltés továbbra is az állapot tónusa). A rajzot a szimbólum saját blokkjának rajz-visszahívása (`LV_EVENT_DRAW_MAIN_END`) készíti állandó táblákból, így egy rajz nem kerül külön LVGL objektumba. A rövidítéses feliratok („BO”, „P”, „RAD”…) és a `sym_*` fordítások megszűntek. Hiba és ismeretlen állapot: halványított rajz és „!”/„?” jel (nem csak szín).
- Új: **#6, áramlásanimáció:** új `animate` kapcsoló-opció (alapból ki). Bekapcsolva az áramló cső szaggatása az `on_tick`-ben másodpercenként lép; a nem áramló cső áll. Az LVGL a szaggatás mintáját a képernyőhöz rögzíti, ezért a minta nem csúszik a cső mentén, hanem két minta között vált; a visszatérő közegek minden fázisban szaggatottak maradnak.
- Új: **#6, szelepállás:** a `v2`, `v3` és `dm` szimbólum alsó szélén sáv mutatja a nyitást (0–100 %): az állapot-entitás `current_position` attribútumából (a leíró most kéri), vagy `%` mértékegységű számállapotból. Külön állásentitást a `hvac-tessera-v2` formátum nem hordoz (az exportáló `position_omitted`, ha-hvac-drawer#22/#24/#25).
- Új: **#6, érinthető harang:** a harang 7 mm-es kulcs rajzolt haranggal; tétlenül nincs rajta szám („0” sem), riasztáskor a darabszám. Koppintásra felugró ablak (`show_popup`) sorolja fel az aktív riasztásokat névvel és állapottal; a cím a meglévő `ok` / `alarm_one` / `alarm_many` fordítás, a lista élőben frissül (`Popup::on_state`).
- Új: **#6, megerősítés:** új `confirm` kapcsoló-opció (alapból ki). Bekapcsolva a kapcsolás előtt felugró ablak kérdez rá („Kapcsolod: {name}?”, Mégse / Kapcsolás). A kártya `confirmation: true` beállítását a v2 formátum nem hordozza (az exportáló `confirmation_dropped`), ezért a megerősítés csempénként állítható; szimbólumonkénti megerősítéshez formátumbővítés kell (ha-hvac-drawer#22/#24/#25).
- Új: **#6, kártyanézet:** a teljes képernyős kártyán a rajz mellett (széles kártyán jobbra, magason alatta) lista mutatja a csempe entitásait névvel és értékkel; amelyet a séma kapcsol, annak sora nagy kapcsolót kap (állása tónussal és a gomb helyzetével), és az egész sor érintésre kapcsol. A ki nem férő sorok rejtve maradnak.
- Változás: `memory` 15 360 B helyett 13 312 B (becslés 12 828 B): a szimbólumok és harangok felirat-objektumai megszűntek, a rajz-visszahívás darabonként 32 B-tal számol. A kártya listája és a felugró ablakok nem a csempe memóriája.
- Új: Egységtesztek a rajztáblákra (19 + tartalék kategória, rács, forgatás), a szelepállásra, a szaggatásfázisokra, a harang riasztáslistájára, a `{n}`/`{name}` kitöltésre, a harang érintésvizsgálatára és a kártya listájára/felosztására.

## 0.2.0
- Állapot: előzetes kiadás (GitHub pre-release `v0.2.0`, 2026-12-09); valódi kijelzőn még nem próbálták, ezért nincs kiadási dátuma. Végleges kiadás csak valódi kijelzős próba után.
- Változás: **Formátum: `hvac-tessera-v2`** (a kártya `docs/TESSERA.md` 4. pontja): `v2;r=<képarány>` fejléc, kétjegyű 36-os számrendszerű koordináták (0–1295), `P`/`S`/`L`/`B` rekordok. Az értelmező hibakódjai megegyeznek a kártya referencia-értelmezőjéével (`edParseTessera()`); a kapacitás-túllépés (`too_many_*`) hiba, nem csendes elhagyás.
- Változás: **#2:** a `schema` opció szöveglista (`kind: text`, `multiple: 16`); a plugin az elemeket sorrendben összefűzi. Üres vagy nem szöveges elem `bad_chunk`, 64 karakternél hosszabb `chunk_too_long`, 16-nál több `too_many_chunks`, két azonos elem `duplicate_chunk` (a Tessera az ismétlődő értékű listát eldobja, ezért a kártya exportálója egyedi darabokat ad).
- Változás: **Frissítés után a `schema` listát újra ki kell tölteni** a kártya v2 exportjából: a régi, egyetlen szöveges értéket a Tessera eldobja (nem lista), ezért a csempe a frissítés után üres ("Illessz be HVAC sémát") marad.
- Változás: A séma-összefűzéshez használt 1280 bájtos puffer a nézet tagja (PSRAM), nem statikus belső RAM.
- Változás: Az érintésvizsgálat a rajzolt szimbólum téglalapját (kis ujjtoleranciával) használja kör helyett.
- Változás: Ismert, szándékos eltérés a referencia-értelmezőtől: a `too_big` (1280 bájt feletti összefűzött séma) a Tesseráról el nem érkező, kézzel gyártott bemenetnél más kódot adhat, mint a JS (pl. `bad_label`).
- Változás: **#4:** egységes, középre igazított lépték a fejléc képarányából (letterbox); a csövek, szimbólumok, feliratok, harangok és az érintésvizsgálat ugyanazt a leképezést használják. A szimbólumméret a léptéket követi, érintésbarát alsó korláttal (csempén `ui::mm(7)`).
- Változás: Hibás sémánál a kijelző a hibakódot is kiírja.
- Új: `u` jelző: a szimbólum riasztó entitásának, illetve `,u` esetén a harang entitásainak `unavailable`/`unknown` állapota is riasztás.
- Új: Közös tesztvektorok (`tests/fixtures/tessera-v2-vectors.json`, a kártya tárolójából másolva) és a `tools/gen_vectors.py` generátor; a CI ellenőrzi, hogy a generált fejléc naprakész.
- Eltávolítva: A `hvac-tessera-v1` megjelenítése: a régi séma `legacy_v1` hibát ad („exportáld újra v2 formátumban”). A v1 nem hordozott képarányt, és a 64 karakteres szövegopción át nem juthatott el a kijelzőre.
- Javítás: **#3, Tessera kódszabályok:** a színek témaszerepből és `Tone`-ból jönnek (`lv_color_hex` nélkül, `ui::tone_color`, `theme::OFF`); a közegeket a tónus mellett szaggatás is megkülönbözteti (visszatérő, cirkulációs és elszívott levegő szaggatott). A nem létező `tessera::theme` névtér helyett `theme::` (fordítási hiba).
- Javítás: Minden LVGL objektum a `create()`/`open()`-ben jön létre a v2 teljes kapacitására (24 cső, 24 szimbólum, 16 felirat, 6 harang); az `on_state` csak elhelyez, elrejt/megjelenít és újrafest, a séma változását továbbra is az FNV-ujjlenyomat jelzi.
- Javítás: Őszinte `memory`: 1400 B helyett 15 360 B, a `estimated_view_bytes()` becslés (14 968 B) alapján; a teszt ellenőrzi, hogy a manifest értéke ≥ becslés és ≤ 16 384 B, a chipre fordításkor `static_assert` tartja a nézet méretét a becslésen belül. A kapacitások nem csökkentek (a kártya exportálója 24/24/16/6-ra számol); helyette az áramlást a cső vastagsága és fedettsége jelzi (nincs külön szaggatott áramlásvonal), a szimbólum iránya a keret egyik oldala (nincs külön jelölőobjektum), és az 1280 B-os összefűző puffer csak az értelmezés idejére foglalt PSRAM-lista, nem a nézet tagja.
- Javítás: `ui::takes_taps` a `create()`/`open()`-ben minden szimbólumdobozon; csak az interaktív szimbólum marad kattintható.
- Javítás: A szimbólumok rövidítései („BO”, „RAD”, „FAN”…) a `translations/` fájlokba kerültek (`sym_*` kulcsok).

## 0.1.0
- Állapot: kiadásként nem jelent meg (nincs hozzá tag), valódi kijelzőn nem próbálták.
- Új: Initial Tessera Plugin (API `0.31`) implementing the `hvac-tessera-v1` compact schematic format.
- Új: Pure C++17 parser and state evaluator (`components/hvac_drawer/hvac_schema.h`) with standalone unit tests (`tests/test_schema.cpp`).
- Új: Native LVGL grid tile (`schematic`, 2×2 to 5×5) and full-screen card (`detail`, wide) supporting pipes, 19 symbol categories, live value labels, alarm bells, up to 12 Home Assistant entities (`e1`–`e12`), and tap-to-toggle actions (`homeassistant.toggle`).
- Új: English and Hungarian translations (`translations/en.json`, `translations/hu.json`) and Tessera preview fixture (`preview.yaml`).
