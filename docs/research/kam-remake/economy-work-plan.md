# Ekonomia: plan pracy obywatela w domu produkcyjnym (E3)

Repo Remake'a `c24539f`, ścieżki względem `src/`. Podstawa notatki pierwszej pętli (drwal, tartak, magazyn). Nie
dublujemy górnika z `simulation.md:93-102`. Kroki i brak pracy wymagały też `units/tasks/KM_UnitTaskMining.pas` (E4)
i `units/KM_Units.pas:625-753`. Tick = 100 ms (`common/KM_Defaults.pas:319`), 10 ticków = 1 s. „Dane" = binarne
`houses.dat`/`unit.dat`, poza kopią (do E1). Changelog po r16397 nie sprawdzany.

## 1. Cykl pracy per dom

### 1.1 Model

| Ustalenie | Znacznik | Źródło |
|---|---|---|
| Fazy zadania: 0 wyjście z domu, 1 marsz, 2 kontrola celu, 3-5 praca na miejscu, 6 efekt na terenie, 7 marsz do domu, 8 wejście, 9-(10+n) praca w domu, ostatnia: produkt do wyjścia + odpoczynek | Internal (kolejność Observable) | `KM_UnitTaskMining.pas:246-426` |
| Dom bez terenu (tartak, młyn, piekarnia, kuźnie) pomija fazy 0-8 | Observable | `KM_UnitTaskMining.pas:257-263` |
| Warunek startu (wejścia) sprawdzany przy tworzeniu zadania; wejścia zdejmowane dopiero **po powrocie** (faza 9) | Observable | `KM_Units.pas:746-747`, `KM_UnitTaskMining.pas:345-351` |
| Produkt trafia do wyjścia na końcu cyklu i tylko gdy zasób zdobyty; inaczej cykl bez towaru | Observable | `KM_UnitTaskMining.pas:399-421` |
| Sztuk produktu = `ResProductionX` (dane; ryba wymuszona 1) | Observable | `KM_UnitWorkPlan.pas:128`, `res/KM_ResHouses.pas:801` |
| Podkrok domu trwa `Round(klatki animacji domu × mnożnik)` ticków (faktyczne czekanie o 1 mniej, ostatni o 2) | Observable | `KM_UnitWorkPlan.pas:116-121`, `KM_UnitTaskMining.pas:359,377-379` |
| Po cyklu dom `hstIdle`, odpoczynek `WorkerRest×10` ticków (dane) | Observable | `KM_UnitWorkPlan.pas:250`, `KM_UnitTaskMining.pas:423-424` |

### 1.2 Drwal (`htWoodcutters`)

Środek poszukiwań: punkt cięcia (`FlagPoint`), jeśli ustawiony, inaczej wejście domu (`KM_UnitWorkPlan.pas:256-260`).
Tryb domu: `wmChop` tylko ścina, `wmPlant` tylko sadzi, `wmChopAndPlant` (domyślny, `houses/KM_HouseWoodcutters.pas:43`)
wybiera sam, ale przy ≥5 pniach w wyjściu sadzi (`KM_UnitTaskMining.pas:95-101`).

| Krok | Ścięcie | Sadzenie | Źródło |
|---|---|---|---|
| Wejścia | brak | brak | `KM_UnitWorkPlan.pas:267,270` |
| Wyjście, marsz | animacja `uaWalkBooty`; z domu zdjęta flaga (`haFlagpole`) | `uaWalkTool`, kierunek zawsze N | `:268,271,218-220`, `KM_UnitTaskMining.pas:254-255` |
| Praca | `uaWork`: 15 cykli × klatki animacji (dane) | `uaWork`: 12 cykli × klatki | `:268,271`, `KM_UnitTaskMining.pas:296-297` |
| Po pracy | 10 ticków czekania na przewrót | brak | `KM_UnitTaskMining.pas:301` |
| Efekt na terenie | `FallTree`, potem 20 ticków stania (`AfterWorkDelay`); pień powstaje później w aktualizacji terenu | `SetObject` sadzonki, 0 ticków; nie sadzi, jeśli w międzyczasie gracz położył plan domu | `:268,271`, `KM_UnitTaskMining.pas:317-332` |
| Powrót | `uaWalkTool2` (niesie kłodę) jeśli ścięte, inaczej animacja marszu tam | `uaWalk` | `:268,271`, `KM_UnitTaskMining.pas:240-243` |
| Praca w domu | brak (`ActCount=0`) | brak | `KM_UnitWorkPlan.pas:263-274` |
| Wyjście | `+ResProductionX` pni (`wtTrunk`) tylko gdy `FallTree` się udał | brak | `:267`, `KM_UnitTaskMining.pas:404,415` |

Marsz: przed pracą (faza 2) pracownik sprawdza, czy cel istnieje, nie jest zajęty i `CanWorkAt`; jeśli nie, szuka innego
celu (z pominięciem poprzedniego) i idzie od nowa, a przy braku zamiennika wraca bez towaru
(`KM_UnitTaskMining.pas:141-159,268-273`). W drodze do domu myśl `thHome` (`:334`), zdjęta po wejściu (`:340`).

### 1.3 Tartak (`htSawmill`, `utCarpenter`)

| Krok | Wartość | Źródło |
|---|---|---|
| Teren | brak, pracownik nie wychodzi | `KM_UnitWorkPlan.pas:376-383` |
| Wejście | 1 pień, zdejmowany na początku pracy | `:378`, `KM_UnitTaskMining.pas:345-346` |
| Praca domu | `haWork1`×1, `haWork2`×25, `haWork5`×1; dom `hstWork` + dym `haSmoke` | `:379-381`, `KM_UnitTaskMining.pas:342,353` |
| Wyjście | deski (`wtTimber`) × `ResProductionX` (dane) | `:378,128` |
| Odpoczynek | `WorkerRest×10` (dane) | `:250` |

## 2. Brak pracy i co widzi gracz

Bramka przed cyklem (`KM_Units.pas:704-753`): zadanie odrzucone, gdy plan nie powstał, brak wejścia
(`CheckWareIn < Count`) albo wyjście produktu pełne (`CheckWareOut >= MAX_WARES_IN_HOUSE = 5`, `KM_Defaults.pas:299`).
Plan terenowy powstaje przed tą kontrolą (wyjątek: rybak, kamieniarz, winnica odpadają od razu przy pełnym wyjściu,
`KM_Units.pas:726-728`). Warsztaty broni/zbroi: dodatkowo suma wyjścia <5 (`:662-663`).

| Sytuacja | Zachowanie | Gracz widzi | Źródło |
|---|---|---|---|
| Brak pnia (tartak), pełne wyjście (5 desek; 5 pni w `wmChop`) | pracownik czeka `max(WorkerRest,1)×10` ticków (min. 10) i pyta znów | dom bezczynny, bez animacji, bez komunikatu | `KM_Units.pas:666-667,746-749` |
| `wmChopAndPlant`, 5 pni w wyjściu | wybór sadzenia (nie daje towaru) | drwal sadzi zamiast ścinać | `KM_UnitTaskMining.pas:98-99` |
| Brak drzew w zasięgu przy cięciu | `ResourceDepleted`, jednorazowy komunikat `TX_MSG_WOODCUTTER_DEPLETED` | wiadomość; dom bezczynny | `KM_UnitWorkPlan.pas:278-279`, `KM_Units.pas:733-737`, `KM_Houses.pas:986-989` |
| `wmPlant`, brak miejsca do sadzenia | komunikat `TX_MSG_WOODCUTTER_PLANT_DEPLETED` | j.w. | `KM_UnitWorkPlan.pas:280-281` |
| `wmChopAndPlant`, brak miejsc do sadzenia | bez komunikatu, drwal ścina | ścina | `KM_UnitWorkPlan.pas:203` |
| Zasób wrócił, zmiana trybu lub punktu | flaga komunikatu zerowana, komunikat możliwy znowu | nowa wiadomość po kolejnym wyczerpaniu | `KM_Units.pas:741`, `KM_HouseWoodcutters.pas:78-91` |
| Cel zniknął w drodze, brak zamiennika | powrót bez towaru, bez komunikatu | pracownik wraca z pustymi rękami | `KM_UnitTaskMining.pas:141-159` |
| Myśli | w domu brak (pracownik niewidoczny); `thQuest` tylko bez przydzielonego domu | brak ikony | `KM_Units.pas:645-651` |

Tartak nie ma komunikatu „wyczerpano" (`KM_Houses.pas:994-995`). Brak pracownika i głód: E5, E20.

## 3. Wybór miejsca pracy

| Aspekt | Ustalenie | Znacznik | Źródło |
|---|---|---|---|
| Zasięg (`MiningRange`, kafle) | drwal 10, rolnik 10, kamieniarz 16, rybak 14; od wejścia domu (drwal: od punktu cięcia) | Observable | `res/KM_ResUnits.pas:423-433` |
| Punkt cięcia | ustawia gracz, max 5 kafli od domu | Observable | `KM_Defaults.pas:306`, `KM_HouseWoodcutters.pas:65-68` |
| Cięcie czy sadzenie (`taAny`) | tnie, gdy drzew >8, lub brak miejsc do sadzenia, lub losowo z p = `drzewa / (drzewa + miejsca/15)` (miejsca = pnie + puste); inaczej sadzi | Observable | `KM_UnitWorkPlan.pas:201-205` |
| Cięcie: wybór | losowanie ważone z listy drzew w zasięgu (waga: E17) | Internal | `:208` |
| Sadzenie: wybór | najpierw pola z pniami, potem puste; losowanie ważone; odrzucane pola z planem własnego/sojuszniczego domu (`CanWorkAt`) | Observable | `:213-231` |
| RNG | wybór cięcie/sadzenie używa `KaMRandom` (deterministyczny); utrata celu: nowy wybór pomija stary (`:170-171`) | Internal | `:204` |
| Teren (E17) | tylko nazwy: `FindTree`, `CanFindTree`, `CanCutTreeAtVertex`, `TileGoodToPlantTree` | do E17 | `:198,278` |

## 4. Pozostałe domy (skrót)

Odpoczynek zawsze `WorkerRest×10`. W1-W5 = `haWork1..5`, „(a,b)×n" = powtórzenie pary n razy, każdy podkrok × klatki
(dane). Linie w `KM_UnitWorkPlan.pas`.

| Dom | Wejścia → wyjście | Teren | Podkroki domu | Linie |
|---|---|---|---|---|
| Kopalnia węgla / żelaza / złota | — → węgiel / ruda | `FindOre` | W1, W2×23 (węgiel) lub ×24, W5 | 284-325 |
| Chlewnia | zboże 1 → świnia + skóra | brak | (W2,W3)×4, W2 | 326-336 |
| Stajnia | zboże 1 → koń | brak | W1-W5 po ×1 | 339-349 |
| Farma | — → zboże | pole: żniwo 6 cykli lub siew 10 cykli (`uaWork1`) | brak | 350-361 |
| Winnica | — → wino | pole, kierunek N, 5 cykli | W1, W2×11, W5 | 364-375 |
| Młyn / piekarnia | zboże 1 → mąka / mąka 1 → chleb | brak | W2×47 / (W2,W3)×7 | 452-468 |
| Garbarnia / rzeźnia | skóra 1 → skóra wyprawiona / świnia 1 → kiełbasa | brak | W1, W2×29 / W1, (W2,W4,W3)×6 | 469-488 |
| Rybak | — → ryba | woda z rybami, 10 cykli; 13 ticków rzutu przed, 15 po | brak | 489-499, `KM_UnitTaskMining.pas:276-279,302` |
| Kamieniarz | — → kamień | złoże, 8 cykli | W1, W2×9, W5 | 500-513 |
| Warsztat zbroi / broni | skóra lub deska 1 / deski 2 → zbroja, tarcza / broń | brak | (W2,W3,W4)×4, W2×0,25 / W1, (W2,W3,W4)×3, W5 | 385-451 |
| Kuźnia zbroi / broni | żelazo 1 + węgiel 1 → wyrób | brak | (W2,W3,W4)×4, W2, W5 / W1, (W2,W3,W4)×3, W5 | 514-582 |
| Huta żelaza / złota | ruda 1 + węgiel 1 → żelazo / złoto | brak | (W2,W3)×4, W2, W3×0,25 / (W2,W3,W4)×4, W2, W3×0,1 | 583-607 |

Warsztaty wybierają wyrób przez `PickOrder` wg zamówień gracza (`KM_Units.pas:717-721`).

## Attention

- Do planu pierwszej pętli: tartak działa w całości w domu, teren dotyczy tylko drwala. Z danych (E1): `ResProductionX`,
  `WorkerRest`, klatki `haWork1/2/5` tartaku i `uaWork` drwala.
- Nie zweryfikowano: gdzie wraca flaga drwala po powrocie, wywołanie `WalkShouldAbandon` (:77-85), waga
  `GetWeightedRandom` (E17), sens parametrów `SetActionLockedStay(10,...,True,5,5)` (przyjęto: czekanie ze stałą klatką 5).
- Brief powinien nazwać `units/tasks/KM_UnitTaskMining.pas` i `KM_Units.pas:625-753`.
- Czas cyklu tartaku = klatki W1 + 25×W2 + W5 minus ok. 3 ticki kompensacji, plus odpoczynek (wnioskowane z `:116-121`).
