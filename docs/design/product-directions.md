# Kierunki produktu

Decyzje właściciela projektu o kierunku produktu.

- **AI przeciwnika:** przebudowa ([#10](deviations.md)), własny ADR przed implementacją.
- **Edytor map:** generatory plus ręczne wykończenie ([#11](deviations.md)), wymaga własnego formatu mapy.
- **Grunt pod kamieniem** (sesja 84): nowe mapy, z własnego formatu, edytora i generatora, pamiętają wysokość i
  rodzaj terenu pod złożem kamienia. Góra kamienia nadpisuje wysokości tego gruntu, a nie dodaje się do nich, więc
  wykopanie jej do końca odsłania zaprojektowaną równinę zamiast nienaturalnej, często niezabudowywalnej dziury. Tylko
kamień: węgiel nie zmienia przechodniości i po prostu zanika, a złoto i żelazo leżą w górach o stałej wysokości. Stare
  mapy tej warstwy nie mają i zostają przy mechanice z Remake (spłaszczanie przy każdym kopnięciu). Odstępstwo do
  wpisania w deviations.md razem z formatem mapy; wpływ na kolejkę G3 opisuje
  [notatka sesji 84](../sessions/2026-11-11-economy-g3-impl-2.md).
- **Mgła wojny** ([#12](deviations.md)): już teraz widoczność per gracz i kafel w dwóch stanach (odkryty,
  widoczny), czytana przez widok tylko do odczytu, bez flagi w encjach.
- **Miękkie reguły rozgrywki:** jak w oryginale, ale każda to jedna wymienna funkcja lub parametr danych.
- **Ruch:** najpierw szukać błędu portu lub researchu; bez nowych mechanik (pasy, mapy kosztów).
- **Funkcje spoza oryginału z G1** (tryby drwala, „zabierz”, flagi magazynu itp.): decyzja użytkownika później.
- **Funkcje tylko z Remake pominięte w G3** (przełączniki przyjmowania drewna i skóry w warsztacie zbroi, suwaki
  rozdziału towarów per dom): czekają na decyzję właściciela ([notatka G3](economy-g3-production.md)).
- **Zwalnianie z Remake'a** (dismiss): cywil idzie do najbliższej szkoły i znika, z dymkiem `thDismiss`. Nie ma go w
  KaM ani w G4 ([notatka G4](economy-g4-people.md) §11); kandydat, decyzja właściciela później.
