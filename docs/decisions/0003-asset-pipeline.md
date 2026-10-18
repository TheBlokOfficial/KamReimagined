# ADR-0003: Pozyskanie i przechowywanie zasobów gry

- **Status:** Proposed
- **Data:** 2026-10-18
- **Poziom decyzji:** D2

## Kontekst
KaM Remake ma opcję „export data”, która eksportuje grafikę (domy, drzewa, jednostki, GUI, tilesety) w jednej z trzech form:
- `.rxx`
- `.rxa`
- tysiące pojedynczych plików PNG

Dane domów i jednostek da się też wyeksportować do CSV. Formaty opisuje
[data-formats.md](../research/kam-remake/data-formats.md). Zasobów nie musimy trzymać poza repo, bo to projekt prywatny.

## Porównanie form eksportu grafiki

| Forma | Zawartość | Plusy | Minusy |
|---|---|---|---|
| `.rxx` | RGBA, pivoty, maska koloru drużyny, hitboxy jednostek | Komplet danych w 1 pliku na typ; format znany; prosty loader (zlib) | Binarny, nieedytowalny w zwykłym programie graficznym |
| `.rxa` | Jak `.rxx`, ale z gotowymi atlasami w układzie Remake'a i klatkami interpolowanymi | Klatki interpolowane (płynniejsza animacja) | Układ atlasów jest Remake'a; atlasy i tak budujemy sami |
| PNG | Pojedyncze sprite'y; pivoty i maski w osobnych plikach | Łatwe oglądanie, edycja, mody | Tysiące plików; dane jednego sprite'a rozbite na kilka plików; wolne ładowanie |
| CSV (dane) | Statystyki domów i jednostek | Czytelne, łatwe do porównania | Nie zastępuje binarnych `.dat` (animacje) |

## Decyzja (proponowana)
1. **Główne źródło grafiki: `.rxx`** dla wszystkich typów RX (Trees, Houses, Units, GUI, GUIMain, Tileset), także warianty `_a` z alfa-cieniami, jeśli eksport je oferuje.
   Na start gra ładuje `.rxx` bezpośrednio (moduł `data`), co najszybciej daje obraz na ekranie.
2. **Własny format runtime dopiero, gdy będzie potrzebny** (nowe grafiki, mody, czas ładowania). Konwerter `tools/asset_import` przerobi wtedy `.rxx` i PNG na nasz format.
3. **PNG:** tylko do podglądu i weryfikacji loadera (eksport próbki), nie jako źródło.
4. **CSV:** jako punkt startowy naszych plików definicji i do kontroli poprawności parsowania `houses.dat`/`unit.dat`.
5. **Kopiujemy też z instalacji KaM Remake:**
   - `data\defines\*` (houses.dat, unit.dat, mapelem.dat, tiles.json, interp.dat)
   - dźwięki: `data\sfx\` (sounds.dat, speech)
   - `Music\`
   - czcionki: `data\gfx\fonts\*.fntx`
   - teksty: `data\text\*.libx`
   - przykładowe mapy z `Maps\`
6. **Przechowywanie:** katalog `assets/` w repo, pliki binarne przez **Git LFS** (przed pierwszym pushem trzeba sprawdzić rozmiar paczki i limit LFS na GitHubie).
   Do tego czasu `assets/` zostaje w `.gitignore`.

## Konsekwencje
- Pierwszy loader do napisania to `.rxx` (+ zlib), a do testów potrzebna jest próbka plików.
- Struktura `assets/` odzwierciedla pochodzenie: `assets/kam/{sprites,defines,sfx,music,fonts,text,maps}/`.
