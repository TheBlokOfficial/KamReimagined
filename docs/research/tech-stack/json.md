# Biblioteka JSON dla KaM Reimagined

- **Data researchu:** 2026-10-18. **Poziom decyzji:** D2 (zależność zewnętrzna, wpływa na ADR-0003 i format `assets_src/`).
- **Status:** rekomendacja do przeglądu; ADR dopiero po akceptacji.
- **Limit researchu:** 15 pobrań stron. Wszystko, czego nie zweryfikowano w źródle, jest oznaczone `unverified`.

## 1. Wymagania (z ADR-0003 i CLAUDE.md)

| # | Wymaganie | Waga |
|---|---|---|
| R1 | Liczby całkowite odczytywane dokładnie (int64/uint64) albo jako surowy tekst liczby do własnego parsowania na fixed-point; bez obowiązkowego przejścia przez `double` (determinizm symulacji) | krytyczne |
| R2 | Błędy z linią i kolumną (pliki edytowane ręcznie) | wysoka |
| R3 | Ścieżka błędów bez wyjątków (mile widziane) | średnia |
| R4 | C++20, GCC/MinGW z CLion, ostrzeżenia jako błędy: biblioteka jako SYSTEM albo osobny target bez naszych flag | krytyczne |
| R5 | Budowana z projektem przez FetchContent (przypięta tagiem + hash), bez instalacji u użytkownika | krytyczne |
| R6 | Zapis: czytelny, stabilna kolejność kluczy (diffy w Git) | wysoka |
| R7 | Licencja permisywna, aktywne utrzymanie, mały wpływ na czas kompilacji | wysoka |
| R8 | Wydajność parsowania | niska (tiles.json ~90 KB, ładowanie przy starcie) |

Obecny wzorzec w `cmake/Dependencies.cmake`: źródła przez `FetchContent` + `URL_HASH`, własny target statyczny w stylu `kr_zlib`
(`SOURCE_SUBDIR kr-sources-only`), `target_include_directories(... SYSTEM ...)`, alias `thirdparty::*`. Testy używają Catch2 (nie doctest).
Projekt ma włączony język C (`LANGUAGES CXX C`), więc biblioteka w C99 nie wymaga zmian w `project()`.

## 2. Wersje i utrzymanie (stan na 2026-10-18)

| Biblioteka | Najnowsze wydanie | Data | Zdrowie | Źródło |
|---|---|---|---|---|
| yyjson | 0.13.0 | 2026-09-08 | aktywne, wydania regularne; nadal 0.x (API stabilne w praktyce, `unverified`) | api.github.com/repos/ibireme/yyjson/releases/latest |
| nlohmann/json | 3.12.0 | 2025-04-11 | stabilne, ale 18 miesięcy bez wydania; aktywność gałęzi `develop` `unverified` | api.github.com/repos/nlohmann/json/releases/latest |
| Glaze | 9.0.0 | 2026-09-24 | bardzo aktywne; łamie API między wersjami głównymi (v9 usuwa API) | api.github.com/repos/stephenberry/glaze/releases/latest |
| simdjson | 5.0.5 | 2026-10-14 | bardzo aktywne | api.github.com/repos/simdjson/simdjson/releases/latest |
| jsoncons | 1.10.0 | 2026-10-05 | aktywne | api.github.com/repos/danielaparker/jsoncons/releases/latest |
| RapidJSON | 1.1.0 | 2016-08-25 | ostatni commit 2025-02-05 (poprawki), brak wydania od 10 lat: utrzymanie szczątkowe | api.github.com/repos/Tencent/rapidjson/{releases,commits} |
| Boost.JSON | w Boost 1.92.0 (tag `boost-1.92.0`) | data wydania `unverified` | aktywne w ramach Boost | api.github.com/repos/boostorg/json/tags |

## 3. Porównanie

| | yyjson | nlohmann/json | Glaze | simdjson | jsoncons | RapidJSON | Boost.JSON |
|---|---|---|---|---|---|---|---|
| Licencja | MIT | MIT | MIT (z wyjątkiem dla kodu obiektowego) | Apache-2.0 / MIT do wyboru | Boost (BSL) | MIT | Boost (BSL) |
| Język / standard | C99, bez wymagań C++ | C++11+ | **C++23**, GCC 13+, Clang 18+, MSVC (CI) | C++11+, GCC 7+ | C++11+ (testy też C++20) | C++11 | C++11+ |
| Postać | 2 pliki (`yyjson.c/.h`) | nagłówek (single header) | tylko nagłówki | `simdjson.h/.cpp` (singleheader) | tylko nagłówki | tylko nagłówki | biblioteka + zależności Boost |
| Liczby całkowite dokładnie | tak: domyślnie `uint64_t` / `int64_t`, poza zakresem `double` | tak (int64/uint64, `unverified` szczegóły poza zakresem) | tak (typy docelowe), szczegóły `unverified` | tak (`get_int64/uint64`, `unverified`) | tak | tak (Int64/Uint64) | tak (int64/uint64) |
| Surowy tekst liczby (R1) | **tak, natywnie**: `YYJSON_READ_NUMBER_AS_RAW`, `yyjson_get_raw()` | tylko przez interfejs SAX (`number_float(val, const string_t& s)`, `unverified`); w DOM tekst znika | `unverified` | `raw_json_token` `unverified` | opcja `lossless_number` `unverified` | `kParseNumbersAsStringsFlag` (`unverified`) | brak (`unverified`) |
| Linia/kolumna w błędzie (R2) | pozycja bajtowa + `yyjson_locate_pos()` zwraca linię/kolumnę (zweryfikowane) | **tak**: "parse error at line 1, column 53" (zweryfikowane w FAQ) | **tak**: `glz::format_error` -> `1:17: expected_comma` + wskaźnik (zweryfikowane) | `unverified`, dokumentacja nie wspomina | komunikaty z linią/kolumną `unverified` | tylko offset | tylko `error_code` (`unverified`) |
| Bez wyjątków (R3) | **tak**: C API, zwraca `NULL` + `yyjson_read_err` | częściowo: `parse(..., allow_exceptions=false)`, ale akcesory `get<>`/`at` rzucają | tak (`error_ctx`) | tak (`error_code`, tryb bez wyjątków) | `JSONCONS_NO_EXCEPTIONS` = `std::terminate` | tak | tak (`error_code` przeciążenia) |
| Komentarze / trailing comma | oba jako flagi opt-in (zweryfikowane) | `ignore_comments`, trailing commas `unverified` | JSONC przy odczycie (zweryfikowane) | `unverified` | `unverified` | flagi opt-in (`unverified`) | opcje parsera (`unverified`) |
| Zapis, stabilna kolejność (R6) | `yyjson_mut_*`: klucze w kolejności dodawania, pretty: 4 spacje / 2 spacje / tabulatory (zweryfikowane) | domyślnie `std::map` = klucze alfabetycznie; `ordered_json` = kolejność wstawiania | tak | builder (`unverified` szczegóły) | `ordered_json` `unverified` | tak (kolejność wstawiania) | tak (kolejność wstawiania) |
| Ergonomia C++ | niska (C API, trzeba cienki wrapper) | **najwyższa** (`json["a"]`, `NLOHMANN_DEFINE_TYPE_*`) | wysoka (refleksja struktur) | średnia (on-demand) | wysoka | średnia | wysoka |
| Wpływ na czas kompilacji | minimalny (jedna jednostka C, `unverified` pomiar) | duży (~25 tys. linii w nagłówku, `unverified` pomiar); używać `json_fwd.hpp` i włączać tylko w kilku `.cpp` | duży (szablony C++23) | średni | duży | średni | średni |
| Integracja CMake | oficjalny `CMakeLists.txt`; u nas wzorzec `kr_zlib` (źródła + własny target) | oficjalny FetchContent (`nlohmann_json::nlohmann_json`) | FetchContent (`glaze::glaze`), README używa `main` | singleheader lub CMake | CMake dla testów, FetchContent `unverified` | zła integracja CMake (stary `CMakeLists`) | wymaga drzewa Boost |
| Wsparcie MinGW | C99, powszechne (`unverified` test na naszym toolchainie) | GCC 11+ OK; FAQ wspomina braki `std::to_string` w starym MinGW | brak notatek o MinGW; wymaga GCC 13+ | MinGW niewspomniany | MinGW niewspomniany | tak | tak (`unverified`) |

### Uwagi do wierszy krytycznych

- **Glaze odpada formalnie:** wymaga C++23 i GCC 13+ (README), projekt jest w C++20, a wersja GCC w pakiecie MinGW z CLion jest do sprawdzenia
  (otwarte pytanie). Podnoszenie standardu całego projektu dla parsera JSON byłoby złym kompromisem.
- **nlohmann/json:** w DOM liczba niecałkowita ląduje w `double`, a tekst się gubi. Dla pól fixed-point (np. `0.5`) mamy trzy wyjścia:
  zapisywać je w danych jako liczby całkowite w jednostkach skalowanych (np. tysięczne), jako stringi, albo czytać przez SAX.
  Każde z nich jest obejściem, nie rozwiązaniem. Sam ADR-0003 i tak chce własnego formatu danych, więc skalowane liczby całkowite są realne.
- **simdjson:** szybkość nie jest potrzebna (R8), brak potwierdzenia linii/kolumny w błędach (dokumentacja o nich nie mówi), dodatkowo wymaga paddingu bufora
  i zależności od SIMD/runtime dispatch. Za duży aparat do ~90 KB.
- **RapidJSON:** brak wydania od 2016, ostatnie commity to poprawki (luty 2025). Działa, ale nie wybieramy nowej zależności ze szczątkowym utrzymaniem.
- **Boost.JSON:** ciągnie drzewo Boost (kilka repozytoriów w FetchContent), błędy bez linii/kolumny (`unverified`), brak surowego tekstu liczb (`unverified`).
- **jsoncons:** dobry kandydat funkcjonalnie (aktywny, BSL, 1.10.0 z 2026-10-05), ale ciężki nagłówkowo, a cechy kluczowe dla R1/R2 nie zostały potwierdzone
  w źródle (`unverified`); testowany na GCC 6-12 i MSVC, MinGW niewspomniany.
- **Inne warte wzmianki (nieweryfikowane, poza budżetem):** cJSON (liczby wyłącznie jako `double`, łamie R1); reflect-cpp (nakładka refleksyjna, według
  mojej wiedzy używa yyjson wewnątrz, `unverified`); Daw JSON Link (nagłówkowy, kompilacyjny, `unverified`).

## 4. Rekomendacja

**Wybór: yyjson 0.13.0** (cienki wrapper `kr::data::JsonDoc` w module odpowiedzialnym za dane; osobny target `thirdparty::yyjson`).

**Runner-up: nlohmann/json 3.12.0.**

**Rozstrzygający powód:** yyjson jako jedyny spełnia R1 natywnie i zweryfikowanie: liczby całkowite wprost jako `int64/uint64`, a tryb
`YYJSON_READ_NUMBER_AS_RAW` oddaje każdą liczbę jako tekst, który parsujemy własnym kodem na fixed-point (`std::from_chars` dla całkowitych, własny parser dla ułamków),
więc `double` nie pojawia się nigdzie na ścieżce od pliku do symulacji. Do tego dochodzą: C API bez wyjątków (R3), błąd z pozycją i `yyjson_locate_pos()` do linii/kolumny (R2),
komentarze i końcowe przecinki jako opt-in dla ręcznie edytowanych danych, 2 pliki źródłowe w C99 (prawie zerowy koszt kompilacji, pasuje do wzorca `kr_zlib`)
i aktywne utrzymanie (wydanie 2026-09-08).

**Kiedy zmienić na nlohmann/json:** jeśli zespół ceni ergonomię i makra mapowania struktur wyżej niż brak double w DOM i czas kompilacji, a pola ułamkowe
zapisujemy w danych jako skalowane liczby całkowite. Przy tej decyzji `ordered_json` albo domyślne sortowanie kluczy daje stabilne diffy bez pracy.

### Ryzyka yyjson i ich ograniczenie

| Ryzyko | Ograniczenie |
|---|---|
| Wersja 0.x, API może się zmienić | Wersja przypięta tagiem i hashem; całość za wrapperem `kr::data`, reszta kodu nie zna yyjson |
| Ergonomia C API | Wrapper z `string_view`, `std::optional<int64_t>`, `std::expected`-podobnym wynikiem; błędy typu "pole `x` oczekiwano int" z ścieżką do klucza |
| Wyszukiwanie klucza w obiekcie jest liniowe w niemutowalnym dokumencie (`unverified`) | Obiekty w danych mają kilka-kilkanaście kluczy; dla ~600 obiektów `tiles.json` pomijalne |
| Pretty-print może rozbijać tablice liczb na linię na element (`unverified`), co pogarsza diffy | Sprawdzić na próbce; w razie potrzeby własny mały serializator dla importera (zapis jest prosty, a kolejność kluczy i tak kontrolujemy) |
| Duplikaty kluczy nie są odrzucane (`unverified`) | Walidacja w wrapperze przy wczytaniu danych gry |
| Możliwy BOM w `tiles.json` z Delphi | Test na prawdziwym pliku; ewentualnie pominąć 3 bajty BOM przed `yyjson_read_opts` |
| Brak testu na naszym MinGW z `-static-libgcc` | Test jednostkowy Catch2 na `tiles.json` z `KR_KAM_REMAKE_DIR`; kompilacja jako biblioteka C bez naszych flag ostrzeżeń |

### Sposób dołączenia (FetchContent, w stylu `kr_zlib`)

Tag wydania to `0.13.0` (bez prefiksu `v`, zweryfikowane w API GitHuba). Hash SHA-256 trzeba policzyć przy wprowadzaniu zależności
(`unverified`: nie pobierałem archiwum, więc wartość poniżej jest placeholderem).

```cmake
# yyjson: JSON reader/writer (module data, asset importer). Plain C99, two files; built as our own static
# target so our warning flags and CMake options of the project do not apply to it.
FetchContent_Declare(yyjson
    URL      https://github.com/ibireme/yyjson/archive/refs/tags/0.13.0.tar.gz
    URL_HASH SHA256=<policzyc-przy-dodawaniu>
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR kr-sources-only)
FetchContent_MakeAvailable(yyjson)

add_library(kr_yyjson STATIC ${yyjson_SOURCE_DIR}/src/yyjson.c)
add_library(thirdparty::yyjson ALIAS kr_yyjson)
target_include_directories(kr_yyjson SYSTEM PUBLIC ${yyjson_SOURCE_DIR}/src)
```

Wzorzec odczytu błędu z linią i kolumną (sygnatury `yyjson_read_err` i `yyjson_locate_pos` zweryfikowane na poziomie dokumentacji; dokładne typy sprawdzić w nagłówku):

```cpp
yyjson_read_err err;
yyjson_doc* doc = yyjson_read_opts(buf, len, YYJSON_READ_ALLOW_COMMENTS | YYJSON_READ_ALLOW_TRAILING_COMMAS, nullptr, &err);
if (!doc) {
    size_t line = 0, col = 0, chr = 0;
    yyjson_locate_pos(buf, len, err.pos, &line, &col, &chr);
    // "<file>:<line>:<col>: <err.msg>"
}
```

Dla danych z liczbami ułamkowymi (fixed-point) czytamy z `YYJSON_READ_NUMBER_AS_RAW` i parsujemy `yyjson_get_raw()` własnym kodem. Dla `tiles.json`
wystarczy tryb domyślny (bool, int, stringi, tablice), przy czym wrapper odrzuca wartości `yyjson_is_real()` tam, gdzie oczekiwano liczby całkowitej.

## 5. Plan weryfikacji przed ADR

1. Spike: wczytać prawdziwy `tiles.json` (`KR_KAM_REMAKE_DIR`) przez wrapper, na MinGW, z `KR_WARNINGS_AS_ERRORS`; sprawdzić BOM i kodowanie.
2. Zapisać próbkę `assets_src/` (obiekt z tablicą liczb) i obejrzeć diff; zdecydować, czy wystarczy wbudowany pretty-print.
3. Zmierzyć czas kompilacji i wielkość `.o` (yyjson vs nlohmann `json_fwd.hpp` + 1 jednostka z pełnym nagłówkiem), jeśli decyzja ma być sporna.
4. Policzyć `URL_HASH` archiwum 0.13.0.

## 6. Otwarte pytania

- Jaka wersja GCC jest w MinGW dołączonym do CLion 2026.2.3.1 (wpływa tylko na ewentualny powrót do Glaze: wymaga GCC 13+ i C++23)?
- Czy pola ułamkowe w `assets_src/` mają występować w ogóle, czy cały format danych używa wyłącznie liczb całkowitych (skalowanych)? Jeśli tak, przewaga yyjson w R1 maleje, a nlohmann staje się równorzędny.
- Czy chcemy mapowanie JSON <-> struktury przez refleksję/makra (ergonomia nlohmann/Glaze), czy ręczne czytanie przez wrapper z walidacją i komunikatami ze ścieżką klucza?
- Pozycje oznaczone `unverified` (m.in. data wydania Boost.JSON, funkcje jsoncons, szczegóły SAX nlohmann) nie wpływają na rekomendację, ale warto je potwierdzić, jeśli runner-up wejdzie w grę.

## Źródła (pobrane 2026-10-18)

- yyjson: https://api.github.com/repos/ibireme/yyjson/releases/latest (0.13.0, 2026-09-08); https://github.com/ibireme/yyjson/blob/master/doc/API.md (błędy, raw numbers, flagi)
- nlohmann/json: https://api.github.com/repos/nlohmann/json/releases/latest (v3.12.0, 2025-04-11); https://json.nlohmann.me/home/faq/ (linia/kolumna, uwagi o GCC/MinGW)
- Glaze: https://api.github.com/repos/stephenberry/glaze/releases/latest (v9.0.0, 2026-09-24); https://github.com/stephenberry/glaze (C++23, GCC 13+, `format_error`)
- simdjson: https://api.github.com/repos/simdjson/simdjson/releases/latest (v5.0.5, 2026-10-14); https://github.com/simdjson/simdjson
- jsoncons: https://api.github.com/repos/danielaparker/jsoncons/releases/latest (v1.10.0, 2026-10-05); https://github.com/danielaparker/jsoncons
- RapidJSON: https://api.github.com/repos/Tencent/rapidjson/releases/latest (v1.1.0, 2016-08-25); https://api.github.com/repos/Tencent/rapidjson/commits?per_page=3 (ostatni commit 2025-02-05)
- Boost.JSON: https://api.github.com/repos/boostorg/json/tags?per_page=3 (boost-1.92.0); strona dokumentacji Boost.JSON zwróciła 404, więc cechy Boost.JSON oparte na mojej wiedzy (`unverified`)
- Repo projektu: `CMakeLists.txt`, `cmake/Dependencies.cmake`, `docs/decisions/0003-asset-pipeline.md`
