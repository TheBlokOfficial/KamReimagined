# Szturm po marszu: tylny „wpada” na przedniego (S1b)

Wynik: **zgodne z Remake'iem r16397, bez zmiany logiki.** Zderzenia tylnego z przednim biegnącym w tę samą stronę nie ma; test `[storm-repro]` liczył złą jednostkę.

## Log (scenariusz z `tests/sim/group_order_test.cpp`, 3 rzędy po 4, marsz na `{21,40}`)

Na obecnym `main` zawodzą tylko offsety 116, 117, 118, 121 (171–174 już przechodzą). Offset 117:

| Tick | Zatrzymany | Kierunek | Faktyczny posiadacz kafla | Co pokazywał test |
|---|---|---|---|---|
| 10 | m5 (rząd 1, w kroku przy rozkazie, przyjął t5), 0/13 | NW | m4 (rząd 1, N, rezerwuje kafel od t6) | m1 (NW), który już z kafla wyszedł |
| 12 | m10 (rząd 2), 0/13 | N | m6 stoi w opóźnieniu rzędu (przyjął t10, po kroku) | nie liczone |
| 25 | m8 (rząd 2), 2/13 | N | m6 (NW, przecina kolumnę) | m4 (N), który już z kafla wyszedł |

Przyczyna (Internal): `Unit::tile` kroczącej jednostki to kafel źródłowy, a zajętość przechodzi na `next` w `startStep`; warunek `other.tile == ahead` wskazywał poprzednika, który już wyszedł.

## Rzeczywiste przyczyny (Observable) i Remake

| Przyczyna | Nasz kod | Remake |
|---|---|---|
| Członek w kroku lub przed obrotem do slotu biegnie w kierunku marszu (po przekątnej) i przecina tor kolumny | `storm.cpp:32,40` (`unit.direction`), obrót co 7 ticków w `group_order.cpp:905-938` | `KM_UnitActionStormAttack.pas:171` (`Direction`), obrót tylko w `CheckOrderDone` co 7 ticków (`KM_UnitGroup.pas:1017-1021`, `2273`) |
| Opóźnienie rzędu liczone od przyjęcia rozkazu; członek w kroku przyjmuje po węźle, więc przedni rząd rusza później | `group_order.cpp:686-698`, `combat_policy.cpp:75-76` | `KM_UnitWarrior.pas:966-977`, `fDelay` w konstruktorze akcji (`KM_UnitActionStormAttack.pas:48`), `KM_UnitActionAbandonWalk.pas:127` |
| Stop przy zajętym kaflu bez czekania | `storm.cpp:35-38` | `KM_UnitActionStormAttack.pas:174` |

## Zmiana

Test odkryty i przemianowany: posiadacz kafla to członek z `next == ahead`. Liczy tylko biegnącego w tę samą stronę; przecięcia po przekątnej i stojących (zgodne z Remake'iem) pomija. Bez zmiany stanu, bez nowego hasha.

## Propozycje odstępstw (nie w kodzie, D3)

1. Kierunek biegu = `group.direction` dla członków, którzy w chwili rozkazu idą do slotu albo jeszcze się nie obrócili.
2. Opóźnienie rzędu liczone od ticku rozkazu: `delayLeft` pomniejszone o ticki czekania na przyjęcie.

## Różnica portu poza tym błędem

Remake dla szturmu porzuca też marsz pchniętego (`KM_UnitWarrior.pas:966-968` sprawdza tylko `DoingExchange`). Nasz `abandonWalk` odrzuca `Pushed` (`abandon_walk.cpp:18`) dla obu rozkazów, więc pchnięty członek przyjmuje szturm dopiero po końcu marszu. W logu nie wystąpiło.
