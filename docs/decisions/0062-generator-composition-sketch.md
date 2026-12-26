# ADR-0062: A composition sketch before the generator's plan

- **Status:** Superseded by [ADR-0064](0064-generator-elements.md)
- **Date:** 2026-12-23
- **Decided by:** user (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context

The plan of [ADR-0061](0061-map-generator.md) starts from the homes, so nothing composes the map as a whole: maps lack a
dominant feature and scenes that relate to their neighbours. Detail: [generator-sketch.md](../design/generator-sketch.md).

## Decision

**A sketch is drawn before the plan by homes.** It scatters places over the map with a minimum distance, links those
whose areas touch and gives each blended values. The large element is chosen and sized first, then the homes are sought
on all free ground, then the other places take their character from their neighbours and their own draw.

**The element shapes the partition.** An area (sea, lake, massif, edge belt) cannot be entered by it; a line (crossing
belt, river) is a forced border drawn only by the chains.

**No grid may be recognisable on a map**, whether of places, of noise or of anything else the generator divides the map
by. A test on the masks catches lattices fixed to the map; contact sheets judge the rest.

The first version has at most one element per map, without secondary elements or a showpiece. At 10-12 players it may
be small or missing.

## Alternatives considered

- A grid of roles, blended → the grid survives unless heavily warped.
- Large elements grown first and the rest filled → the filler has no relations between neighbours, and a large shape may
  leave no room for homes.
- Homes at place centres only → they rarely meet the home spacing with many players.
- Dearer steps and cheaper borders along an element → it does not reliably appear on the map.

## Consequences

- Maps get a dominant feature where there is room for one, and calm and wild country, with one set of rules for any
  number of players.
- Homes may stand anywhere, the middle included, once the Exposure and Solitude measures exist, so these are built with
  the free home search.
- The sketch proposes and the conditions of play win; the report counts what was asked for and built.
- The element replaces the separate sea and edge mountain draw planned in
  [rivers-ridges](../recon/generator-recon/rivers-ridges.md), slice 4.
- Every map changes for a given seed. The work is sliced in the design note.
