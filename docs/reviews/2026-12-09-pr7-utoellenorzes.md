# Utóellenőrzés: PR #7 – a 2026-12-09-i ellenőrzés megállapításainak javítása

- Dátum: 2026-12-09
- Ellenőrző: Claude Opus 5.5 (Anthropic), független munkamenet. Ez a munkamenet nem dolgozott az ellenőrzött változtatásokon.
- Vizsgált ág / commit: `v2-olvaso` @ `3c58ca9` (a `c73c390` jelentés-commit óta: `3727c68`, `eeddfbd`, `3c58ca9`)
- Előzmény: `docs/reviews/2026-12-09-pr7.md` („módosítás szükséges”)
- Eredmény: **elfogadva** (nincs P1/P2; a P2 javítva, két régi P3 nyitva, egy új P3)

## Lefuttatott ellenőrzések
- `git diff c73c390..HEAD` kézi átnézése (`hvac_drawer.cpp`, `hvac_schema.h`, `test_schema.cpp`, vektorok, CHANGELOG, `.gitignore`).
- `python tools/gen_vectors.py --check`: „tests/tessera_v2_vectors.h is up to date”.
- `cmp tests/fixtures/tessera-v2-vectors.json` a kártya tároló `fix-tessera-unique-chunks` ágának `test/fixtures/tessera-v2-vectors.json` fájljával: **bájtra azonos**.
- C++ fordítás: helyben nincs fordító; a CI (`g++ -Wall -Wextra -Werror`) a megbízó szerint 1164 ellenőrzést futtatott hiba nélkül. Nem ismételtem meg.
- Commit-higiénia: három commit, szerző és commitoló a noreply cím, magyar üzenet, egyetlen `AI-generated: Claude (Anthropic)` sor; a szűrő üres.

## A korábbi megállapítások
| # | Korábbi súly | Állapot | Megjegyzés |
|---|---|---|---|
| 1 | P2 | ✅ javítva | `scratch_[SCHEMA_BUF_BYTES]` a `SchematicView` tagja (`hvac_drawer.cpp` 386), a `static` puffer megszűnt; minden `sizeof` a tagra mutat. |
| 2 | P2 (kártya) | ✅ javítva | Kártya PR #30: egyedi darabok az exportban; itt `DUPLICATE_CHUNK` (`hvac_schema.h` 255–259), egységteszt és közös vektor (`parse_error_28`, `repetitive_unique_chunks`). |
| 3 | P3 | ➖ nyitva | Hash-alapú változásfigyelés maradt; elhanyagolható. |
| 4 | P3 | ✅ dokumentálva | `too_big` eltérés a CHANGELOG-ban. |
| 5 | P3 | ✅ részben | Frissítési teendő a CHANGELOG-ban; a formátum igazítása a #3-ra marad. |
| 6 | P3 | ✅ javítva | `.pyc` törölve, `.gitignore` (`__pycache__/`, `*.pyc`). |
| 7 | P3 | ➖ nyitva | A `hvac_drawer.cpp` fordítását a CI továbbra sem ellenőrzi; eszközös próba nincs. |
| 8 | P3 | ✅ javítva | `hit_test_symbol()` a `symbol_box_dimensions()` téglalapját használja, ugyanazzal a középre igazítással, mint a rajz (`sx - box_w / 2`), `ui::mm(2)` ujjtűréssel; átfedésnél a legközelebbi középpont nyer. Tesztek a sarkokra, mindkét forgatásra és a tűrésre. |
| 9 | P3 | ➖ elfogadva | Változatlan. |

## Új megállapítás
| # | Súly | Hely | Leírás | Javaslat |
|---|---|---|---|---|
| U1 | P3 | `hvac_schema.h` 250–259 kontra kártya `src/editor/tessera.js` 897–903 | Hibasorrend: a C++ előbb minden elemre `bad_chunk`/`chunk_too_long`-ot vizsgál, és csak utána `duplicate_chunk`-ot; a JS elemenként, egy menetben. Pl. `["a","a",""]`: JS `duplicate_chunk`, C++ `bad_chunk`. Tesseráról nem érkezhet ilyen lista (az ismétlődőt eldobja), és vektor sem fedi. | Az egyik oldalt igazítani (pl. a JS-ben két menet), vagy a `too_big`-hez hasonlóan dokumentálni. |

## Összegzés
A beolvasztást blokkoló P2 (statikus belső RAM puffer) javítva, a `duplicate_chunk` a két oldalon azonos kóddal és közös vektorral megvan, az érintés a rajzzal egyező téglalapot használ, a vektorfájl szinkronban van. A PR beolvasztható a tulajdonos jóváhagyása után; az eszközös próba (7. pont) a kiadás előtt továbbra is kell.
