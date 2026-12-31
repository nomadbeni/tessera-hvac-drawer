# Ellenőrzőlista az első valódi kijelzős próbához

A plugin eddig csak egységtesztekben, a hivatalos plugin-ellenőrzőben, firmware-fordításban és PC-s előnézetben futott. Ez a lista az első valódi ESP32/Tessera próbához készült (#16). Minden pontnál: mit kell csinálni, mi a várt eredmény, és hova kerül, ami történt. Az eredmény oszlopba elég az „OK”, vagy röviden, mi történt helyette (képernyőkép, naplósor).

## Előkészítés

| | |
|---|---|
| Kijelző (tábla, kijelzőméret) | |
| Tessera változat (app és core) | |
| Plugin változat | |
| HVAC Drawer integráció és kártya változata | |
| Dátum, próbát végezte | |

- A kijelzőn legyen egy **Gépészeti rajz (kép)** csempe kiválasztott képentitással, legalább egy kapcsolható (`T`) elemmel megerősítés nélkül és eggyel megerősítéssel, valamint egy **Gépészeti séma (régebbi módszer)** csempe `confirm` bekapcsolva.
- Legyen nyitva az ESPHome napló (`esphome logs`), hogy a kiküldött műveletek és a hibák látszódjanak.
- A Home Assistantban az ESPHome integrációban engedélyezve van, hogy az eszköz Home Assistant műveleteket hajtson végre.

## 1. Rövid koppintás és hosszú nyomás a teljes méretű csempén

A Tessera a 400 ms-nál hosszabb érintést tartásnak veszi. Ha egy újrarajzolás közel ennyi ideig tart, a rövid koppintás is tartásnak számíthat, és nem történik semmi.

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 1.1 | Állítsd a képes csempét teljes oldalméretre (`full`). Koppints röviden (kb. 100 ms) egy kapcsolható elemre, tízszer egymás után, néhány másodperc szünettel. | Mind a tíz koppintás kapcsol: keret jelenik meg, a napló mutatja a `hvac_drawer.tap` műveletet, alul „Elküldve…” sor. | |
| 1.2 | Ugyanez akkor, amikor a rajz épp frissül (pl. egy érték változik, vagy közben megjelenést váltasz). | Nincs elveszett koppintás. Ha van, írd fel, hányból hány veszett el. | |
| 1.3 | Nyomd hosszan (legalább 1 s) ugyanazt az elemet. | A Tessera saját tartási viselkedése történik; a plugin **nem** kapcsol. | |
| 1.4 | Kisebb csempén koppints a rajz üres részére. | Megnyílik a teljes képernyős nézet. Teljes méretű csempén nem nyílik semmi. | |

## 2. Témaváltás nyitott ablakkal

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 2.1 | A képes csempén koppints egy megerősítést kérő elemre. Nyitott kérdés mellett válts sötétről világosra (és vissza). | A kérdés, a **Mégse** és a **Kapcsolás** gomb mindkét megjelenésben olvasható. A kérdéses elem keretben marad. | |
| 2.2 | A régi sémacsempén (`confirm` be) nyisd meg a „Kapcsolod: …?” ablakot (`ConfirmPopup`), és válts megjelenést. | Írd fel, olvasható-e a kérdés. A korábbi átnézés szerint ennek az ablaknak nincs `on_theme()`-je, így olvashatatlanná válhat (ismert, régi hiba). | |
| 2.3 | Témaváltás nyitott ablak nélkül, a képes csempén. | A kép a másik megjelenés képére vált; rövid ideig „Kép betöltése…” lehet, hibaüzenet nem villan fel. Az állapotjelek színe a témát követi. | |

## 3. Kép nélküli mód

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 3.1 | Olyan kijelzőn vagy beállítással, ahol a Tessera nem mutat képet (`ui::pictures()` hamis). | Alul: „Ez a kijelző nem mutat képet: csak az élő értékek látszanak.” Az élő elemek a csempe színén látszanak. Sarokjel nincs. | |
| 3.2 | Hibás kép: töröld vagy rontsd el a képet a Home Assistantban (vagy adj meg nem létező entitást a világos képnek), majd frissítsd az oldalt. | 10 másodpercig „Kép betöltése…”, utána „A kép nem érkezett meg.”, a jobb felső sarokban **üreges négyzet áthúzott képpel**. Az értékek közben is frissülnek. | |
| 3.3 | Állítsd vissza a képet. | A kép megjelenik, a sarokjel és az alsó sor eltűnik. | |

## 4. Wi-Fi megszakadás és visszatérés

A Tessera a kapcsolat elvesztéséről nem szól a pluginnak, ezért a plugin ezt magától nem jelzi. Ez a pont azt nézi, mit lát ilyenkor a felhasználó.

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 4.1 | Kapcsold ki a Wi-Fi hozzáférési pontot (vagy vidd el a kijelzőt a hatótávon kívülre) 1–2 percre. | Írd fel, mit mutat a Tessera (saját jelzés a kapcsolatról?), és a csempe értékei állva maradnak-e. | |
| 4.2 | Kapcsolat nélkül koppints egy kapcsolható elemre. | „Nem ment el: nincs kapcsolat a Home Assistanttal.” vagy 10 s után „Nem látszik változás…”. A kijelző nem fagy le. | |
| 4.3 | Kapcsold vissza a Wi-Fit. | Az értékek és állapotok magukra frissülnek, a kép visszajön, hibaüzenet nem marad kint. Írd fel, mennyi idő alatt. | |
| 4.4 | Indítsd újra a Home Assistantot, amíg a kijelző fut. | Közben „A kiválasztott entitás nem érhető el…” vagy „Várakozás a Home Assistantra...” lehet; utána magától helyreáll. | |

## 5. Memória- és veremcsúcs

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 5.1 | Indítás után, a képes csempével kint, olvasd ki a szabad belső és PSRAM memóriát (ESPHome `debug` komponens, vagy a Tessera saját kiírása). | Mért érték: | |
| 5.2 | Lapozz oda-vissza 20-szor a csempe oldala és egy másik oldal között, nyisd meg és zárd be 20-szor a teljes képernyős nézetet. | A szabad memória nem fogy folyamatosan (legfeljebb néhány száz bájt eltérés). | |
| 5.3 | 120 élő elemes, 40 érintési területes rajz (a legnagyobb megengedett). | Kirajzol, nincs újraindulás. A manifest becslése 12800 B; írd fel a tényleges csúcsot. | |
| 5.4 | A veremcsúcs (a Tessera feladatának legkisebb szabad verme, `uxTaskGetStackHighWaterMark`) a fenti próbák után. A régi sémacsempe harangjánál 13 vagy több egyidejű riasztással is. | Mért érték, és hogy maradt-e tartalék: | |

## 6. A 0.6.1 javításai

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 6.1 | Megerősítő ablakban koppints gyorsan kétszer a **Kapcsolás** gombra. | A napló egyetlen `hvac_drawer.tap` műveletet mutat, az elem egyszer kapcsol. | |
| 6.2 | Küldd el újra a rajzot úgy, hogy az elemek máshová kerüljenek, miközben egy elem keretben van. | A keret eltűnik, nem marad egy másik elem helyén. | |
| 6.3 | Lassú hálózaton (vagy nagy képpel) kapcsolj egy gépet, hogy a kép újraszíneződjön. | Hibaüzenet nem villan fel, és amíg a régi kép kint van, „Kép betöltése…” és áthúzott kép jelvény sem; a régi kép az újig kint marad, 10 másodperc után legfeljebb az óramutatós jelvény látszik. | |

## 7. A 0.6.2 sarokjele (nem friss kép)

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 7.1 | Rendes üzemben kapcsolgass egy gépet, hogy a kép többször újraszíneződjön. | Sarokjel **nem** jelenik meg, nem villan. | |
| 7.2 | Kapcsolj egy gépet, és közben akadályozd meg, hogy az új kép megérkezzen (pl. az integráció leállítása a kép előállítása után, vagy a képkérés tiltása). | 10 másodperc után a jobb felső sarokban **üreges kör óramutatókkal**, alul „Régi színek: az új kép nem érkezett meg.” Az állapotjelek és értékek közben a friss állapotot mutatják. | |
| 7.3 | Engedd meg ismét a képet. | Az új kép megjelenik, a jel és a sor eltűnik. | |
| 7.4 | Nézd meg a jelet mindkét megjelenésben és a teljes képernyős nézetben is. | Olvasható, kicsi, nem takar el értéket; alakjáról is felismerhető. | |

## 8. Számérték-állítás (`NumberPopup`, #57)

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 8.1 | Koppints egy `number` vagy `input_number` alapjelre (alapértelmezett `tap_action`). | Megnyílik a `NumberPopup` az elem nevével, aktuális értékével, mértékegységével, `min .. max` tartománnyal és a `−`, `+`, **Mégse**, **Beállítás** gombokkal. | |
| 8.2 | Léptess `−` és `+` gombbal a tartomány széléig, majd válts sötét/világos témát nyitott ablakkal. | Az érték `step` lépésközzel változik, nem lépi túl a `min`/`max` határt, a „−” jel és minden gomb olvasható marad témaváltás után is. | |
| 8.3 | Koppints a **Beállítás** gombra (majd egy másik próbán a **Mégse** gombra). | **Beállítás:** elindul a `hvac_drawer.set_number` művelet, az entitás értéke frissül a HA-ban, az ablak bezárul. **Mégse:** nem történik szolgáltatáshívás. | |
| 8.4 | Nem elérhető entitás: koppints egy `unavailable` (vagy eltávolított) `number` / `input_number` alapjelre. | Megnyílik az ablak, a betöltés helyén „Az érték nem érhető el.” üzenet jelenik meg, léptetőgombok nem rajzolódnak ki, nincs összeomlás. | |
| 8.5 | Régi `rev`: nyisd meg a `NumberPopup` ablakot, közben küldd el újra a rajzot a szerkesztőből (új `rev`). Ugyanez az opcióválasztóval, és úgy is, hogy a rajz entitása közben elérhetetlenné válik. | Az ablak magától bezárul, nem megy ki érték vagy opció, a kijelző nem fagy le. | |
| 8.6 | Nagyon kis lépésköz: próbálj ki kis lépésközű (`step = 0.0001`, illetve `< 1e-6`, pl. `1e-7`) entitást, léptess `+` és `−` gombbal, majd mentsd el. | A kijelzett érték megfelelő tizedesjegyszámmal látszik, a léptetés elmozdítja az értéket (nem kerekíti vissza egészre), a **Beállítás** a léptetett értéket küldi el. | |
| 8.7 | Hosszú név, nagy tartomány és ékezetes UTF-8 mértékegység: próbálj ki hosszú, ékezetes nevű, több-bájtos UTF-8 mértékegységű (pl. `°C`, `m³/h`, `kWh/m²`, hosszú egyedi egység) és/vagy nagy tartományú (`max >= 1e11`) entitást. | A név, az érték és a `min .. max` tartomány olvasható, túllógásnál „…” zárja, nem jelenik meg félbevágott vagy törött UTF-8 karakter. | |
| 8.8 | Rácson kívüli kezdőérték: állíts be HA-ban `step` rácsán kívüli értéket (pl. `min = 15`, `step = 0.5`, érték `21.3`), nyisd meg az ablakot, léptetés nélkül koppints a **Beállítás** gombra; majd nyisd meg újra és léptess `+` / `−` gombbal. | Megnyitáskor `21.3` látszik (nem ugrik `21.5`-re), a léptetés nélküli **Beállítás** nem küld `hvac_drawer.set_number` hívást és nem változtatja meg az értéket; `+` gombbal `21.5`-re, `−` gombbal `21.0`-ra lép. | |
| 8.9 | Tartományon kívüli élő érték: ha a HA-beli élő érték a `min .. max` tartományon kívül esik (pl. `< min` vagy `> max`), nyisd meg az ablakot, és léptetés nélkül koppints a **Beállítás** gombra. | Megnyitáskor szándékosan a tartomány határára vágott (`min` vagy `max`) érték látszik, a léptetés nélküli **Beállítás** pedig nem küld `hvac_drawer.set_number` hívást (nincs nem kért írás). | |
| 8.10 | Koppints a `+` gombra tízszer, kb. 0,3 másodpercenként (pl. 21,5-ről 0,5-ös lépéssel), majd ugyanígy a `−` gombra. | Mind a tíz lépés megérkezik (26,5, majd újra 21,5). A **Mégse** és a **Beállítás** gyors dupla koppintásra is csak egyszer hat. | |
| 8.11 | Állíts be új értéket, majd egy másik próbán válassz új opciót. Ugyanez kapcsolat nélkül is. | Az ablak alatt az érintett terület keretben van, küldés után alul „Elküldve, várakozás a változásra...” látszik, és az új érték megjelenésekor eltűnik. Kapcsolat nélkül: „Nem ment el: nincs kapcsolat a Home Assistanttal.” | |
| 8.12 | Állíts `number` entitással vezérelt szelepet 40%-ról 60%-ra, majd olyan elemet, amelynek az értéke nem látszik a rajzon, és várj 15 másodpercet. | A szelep alatti sáv elmozdulásakor az „Elküldve…” sor eltűnik. A másik elemnél 10 másodperc után tűnik el, „Nem látszik változás” egyiknél sem jelenik meg. | |
| 8.13 | 0,1-es lépésközű `number` entitást (pl. 21,3) állíts egy lépéssel feljebb, és nézd meg az értékét a Home Assistantban. | Az ablakban `21,3`, majd `21,4` látszik (a tartomány is egy tizedessel), a Home Assistantban pontosan 21,4 lesz. | |

## 9. Az `fmt` 3 funkciói és ablakai

| # | Teendő | Várt eredmény | Eredmény |
|---|---|---|---|
| 9.1 | `fmt` 3: koppints egy megerősítést kérő `T` elemre, amelynek van neve. | A kérdésben megjelenik az elem neve („`<név>`: kapcsolod?”). | |
| 9.2 | `fmt` 3: figyeld a trendjeles `V` értéket 10 perc változás után, majd koppints rá. | Megjelenik a `↑`/`↓` (vagy `^`/`v`) jel; koppintásra megnyílik a trend-ablak (`1ó` / `24ó` / `7n`) a grafikonnal. | |
| 9.3 | `fmt` 3: aktív riasztásnál koppints az `A` harangra. | A felugró ablakban megjelennek az aktív riasztások nevei. | |
| 9.4 | `fmt` 3: riasztás nélkül megnyitott csempén kelts egy riasztást, koppints a harangra, zárd be az ablakot, majd kelts egy másikat is, és koppints újra. A rajzot közben ne küldd újra. | Az ablak mindkétszer az éppen aktív riasztások nevét mutatja, a darabszám egyezik a harangéval. | |
| 9.5 | `fmt` 3: várd meg, hogy egy emelkedő érték trendje kiegyenlítődjön úgy, hogy a kiírt szám nem változik. Nézd meg a csempe jobb széléhez közeli értéken is. | A `↑` jel eltűnik, nyoma nem marad; a nyíl a csempe szélén is teljes egészében látszik. | |
| 9.6 | Nyisd meg az opcióválasztót (2 és 12 opcióval is) és a trend-ablakot, majd koppints a jobb felső bezáró gombra. | A bezáró gomb teljes egészében látszik, és bezárja az ablakot; opció nem megy ki, időtáv nem vált. 12 opciónál a gombok felirata kis kijelzőn is olvasható. | |
| 9.7 | Kelts 12 egyidejű riasztást egy harangon, és koppints rá. 3,5″-os, 480×320-as kijelzőn fekvő helyzetben is. | Mind a 12 név teljes sorral látszik; a szöveg nem ér a bezáró gomb alá. A 480×320-as, 165 dpi-s kijelzőn a nevek két hasábban állnak. Csupa nagybetűs, 24 bájtos nevekből ott csak 10 fér ki, ezt „…” jelzi. | |
| 9.8 | Nyisd meg az opcióválasztót és az értékállítót, közben figyeld a naplót, majd nyomj le és tarts nyomva egy gombot. | Nincs `ui::takes_taps outside a call…` sor. A lenyomott gomb kiemelődik, koppintásra egyszer küld. | |
| 9.9 | Nyisd meg a trend-ablakot, és 2 másodpercen belül válts az „1ó”, majd a „7n” gombra. Zárd be, és azonnal nyisd meg újra. | Legfeljebb kb. 2,5 másodperc „Előzmények betöltése...” után az utoljára választott időtáv görbéje látszik, „Nincs elérhető előzményadat.” nem villan fel. A korábbi görbe addig kint marad. | |
| 9.10 | Küldj két harangot, egyenként 12 hosszú (24 bájtos) névvel, kelts mindkettőn riasztást, és koppints rájuk. Aztán olyan harangra koppints, amelynek nincs kiírható neve. | Mindkét ablak a saját neveit sorolja fel. Név nélkül az ablak a riasztások számát írja („3 aktív riasztás”). Riasztás nélkül nem nyílik ablak. | |
| 9.11 | Vesszős rajzon nyisd meg egy kis értékű (pl. 0,042–0,049) és egy hőmérséklet-érték trend-ablakát. A friss integrációval és a régivel is. | A szélsőértékek annyi tizedessel látszanak, amennyi kell, vesszővel; a régi integrációval ponttal, legfeljebb egy tizedessel. | |

## Összegzés

| | |
|---|---|
| Talált hibák (issue számmal) | |
| Ami nem volt kipróbálható | |
