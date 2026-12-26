# ADR-0064: The generator is a row of separate elements

- **Status:** Accepted
- **Date:** 2026-12-26
- **Decided by:** user (separate elements, one page, their order, equal calm ground) and orchestrator (the rest; see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context

The first generator planned a whole map before its terrain; five designs of its core were written within days and none gave maps the
owner wanted. It was removed. The new one is built one element at a time, each judged by eye beside hand-made maps, mostly by agents
that start without knowing the rest.

## Decision

- An element (meadow, grove, rock) is one function in one file of `mapgen`. It gets the map's size, the starts, its numbers and its
  own random stream, and writes through `mapdoc::Stroke`.
- `generate()` places the starts, then calls the elements in a fixed order. Each has a fixed number, the `nonce` of the `MapGen` random
  domain, so a new element changes no draw of another.
- The relief is computed in `double` with only `+ - * /` and `sqrt`: the map reaches other players as a file and is not
  simulation state.
- Calm ground is an equal number of tiles for every player, spread from the start in a random shape.
- `src/mapgen/CLAUDE.md`, at most 60 lines, says how to add an element.

The design is in [generator-structure.md](../design/generator-structure.md).

## Alternatives considered

- Steps with declared inputs and outputs, run by a small engine: a core built ahead of its use, with three known elements.
- A plan of the whole map first (ADR-0061, ADR-0062, ADR-0063): remains a hypothesis; asked again after the rock.
- Every element first as an editor brush: suits local shapes such as the grove, not the meadow.

## Consequences

An element can be added, checked and redone alone. A main idea of the whole map does not arise this way and may still need a plan.
ADR-0061, ADR-0062 and ADR-0063 no longer hold.
