# ADR-0036: Version numbering up to 1.0

- **Status:** Accepted (2026-12-08)
- **Date:** 2026-12-08
- **Decided by:** user (owner, session 169)

## Context
- The version is declared in the top-level `CMakeLists.txt` (`project(... VERSION 0.1.0)`) and feeds the package file
  name (`CPACK_PACKAGE_FILE_NAME`). The project is at 0.1.0, the first versioned build.
- [ADR-0033](0033-releases-and-asset-provenance.md) puts releases under SemVer `0.x`; [ADR-0034](0034-roadmap-to-1-0.md)
  defines 1.0 and phases 6-12. Neither says when the minor version moves, so a build number carries no information
  about how far the roadmap has got.

## Decision
- Each closed phase from phase 6 on bumps the minor version. The Nth closed phase counting from phase 6 gives
  `0.(N+1)`. With the phases in the order of ADR-0034:

  | Closed phase | Version |
  |---|---|
  | 6 | 0.2 |
  | 7 | 0.3 |
  | 8 | 0.4 |
  | 9 | 0.5 |
  | 10 | 0.6 |
  | 11 | 0.7 |
  | 12 | 0.8 |

- If the order of phases changes (allowed by ADR-0034), the mapping follows the order of closing: the next minor
  version goes to whichever phase closes next, whatever its number.
- 0.9 is the release candidate: stabilisation only (full risk audit, long determinism runs), no new features.
- 1.0 is the release, as defined in ADR-0034.
- A patch version (`0.x.y`) is a fix between phases.
- Before 1.0, saves may break at any minor version.
- The version is changed in the top-level `CMakeLists.txt`; release notes go to `CHANGELOG.md` as in ADR-0033.

## Alternatives considered
- Version by phase number (phase 6 is 0.6): rejected, it breaks when the order of phases changes and leaves the
  numbers 0.2-0.5 unused.
- Bump per feature or per slice: rejected, too many versions for a private project, and none marks a milestone.

## Consequences
- Version 0.9 is reserved for stabilisation: no phase may close into it, and new features wait for after 1.0.
- Save compatibility is promised only from 1.0; until then a minor bump may drop old saves.
- The phases and their progress stay in [status.md](../status.md); this ADR changes only if the numbering scheme does.
