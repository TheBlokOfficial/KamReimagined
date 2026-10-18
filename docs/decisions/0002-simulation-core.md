# ADR-0002: Fundamenty symulacji

- **Status:** Accepted (2026-10-18)
- **Data:** 2026-10-18
- **Poziom decyzji:** D2

## Kontekst
Gra ma działać 1:1 jak oryginał (czasy, liczby, zachowania), obsługiwać lockstep multiplayer i replaye, a symulację
ma się dać testować headless. Rozpoznanie: [simulation.md](../research/kam-remake/simulation.md),
[architecture.md](../research/kam-remake/architecture.md).

KaM Remake rozwiązał to tak:
- symulacja na floatach, zabezpieczona wymuszaniem słowa sterującego FPU
- globalny RNG
- surowe wskaźniki z ref-countingiem
- render czytający żywe obiekty
- kontrola desynchronizacji tylko przez stan RNG
- zapisy bez wersjonowania

## Decyzja (proponowana)
1. **Tick:** stały, 10 Hz (100 ms). Prędkość gry zmienia tylko tempo ticków w czasie rzeczywistym. Wszystkie czasy w grze liczymy w tickach.
2. **Kolejność ticku:** odwzorowujemy kolejność aktualizacji z Remake'a:
   1. skrypty
   2. teren
   3. ręce w kolejności indeksów, a w każdej: grupy → jednostki → budynki → FOW → konstrukcje i logistyka (rotacyjnie) → AI
   4. zwierzęta
   5. pociski
   6. komendy

   Kolejność jest zapisana jawnie w jednym miejscu (`sim::World::tick`).
3. **Komendy:** jedyna droga zmiany stanu z zewnątrz to `sim::Command` z numerem ticku. Komendy ticku N wykonują się na końcu ticku N. Komendy wydaje gracz, sieć i replay; AI w MVP mutuje stan bezpośrednio, ale deterministycznie.
4. **Arytmetyka:** w stanie symulacji nie ma `float` ani `double`. Używamy typu fixed-point z `core` (format do ustalenia przy implementacji, np. Q16.16) i liczb całkowitych. Wyrażenia z Remake'a przeliczamy na fixed-point i weryfikujemy testami.
5. **RNG:** jawny strumień `core::Rng` przekazywany do symulacji, bez stanu globalnego. Algorytm to Park-Miller (A = 16807, M = 2^31−1) w czystej arytmetyce całkowitej. Pomocnicze funkcje losujące z Remake'a odwzorowujemy w int/fixed-point.
6. **Encje:**
   - Każda encja ma stabilny **UID** (komendy, zapisy, skrypty).
   - W runtime używamy **uchwytów generacyjnych** (indeks + generacja) do pul per typ.
   - Usunięcie unieważnia uchwyt i nie wymaga ref-countingu.
   - Iteracja zawsze po deterministycznej kolejności (indeks w puli), nigdy po kontenerze haszującym.
7. **Zachowanie jednostek:** dwuwarstwowe: **Zadanie** (maszyna faz) → **Akcja** (krok na tick). Typy zadań i akcji są w kodzie, a ich parametry (liczby kroków animacji, czasy pracy, receptury) w danych.
8. **Komunikacja z prezentacją:** symulacja emituje zdarzenia do bufora odczytywanego po ticku, a render, audio i UI czytają widoki tylko do odczytu. Na potrzeby interpolacji symulacja udostępnia snapshot pozycji (poprzedni i bieżący).
9. **Kontrola spójności:** **hash pełnego stanu** liczony co N ticków (MP: wymiana między graczami, replay: weryfikacja, testy: regresja).
10. **Zapis:** jawnie wersjonowany schemat, symetryczne `save`/`load`, markery sekcji w buildach debug.

## Rozważone alternatywy
- **Floaty ze ścisłymi ustawieniami IEEE:** ryzyko różnic między kompilatorami i flagami (FMA, SSE vs x87), trudne do upilnowania. Odrzucone.
- **ECS ogólnego przeznaczenia (EnTT):** niezły, ale kolejność iteracji i usuwanie wymagają dodatkowej dyscypliny. Własne pule per typ są prostsze i jawnie deterministyczne. Wrócimy do tematu, jeśli pule zaczną się mnożyć.
- **Bit-zgodność z replayami i zapisami Remake'a:** niemożliwa (inne floaty, brak wersji). Celem jest zgodność zachowania, a nie bitów.

## Konsekwencje
- Potrzebny `core`: fixed-point, `Rng`, hash stanu, strumień binarny. To pierwsze zadania implementacyjne.
- Każda mechanika z Remake'a przechodzi ścieżkę: research (formuły, liczby) → test z liczbami z oryginału → implementacja.
- Statystyki zahardkodowane w Remake'u (`HOUSE_DAT_X`, towary, `PatchUnitSpec`, koszty wojska) trafiają do naszych plików definicji.
