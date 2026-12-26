# Common part of every implementer brief

The brief names the working directory, the branch, the goal, the scope and when the slice is done. The rest is here and holds
unless the brief says otherwise.

**Place.** In a slot use absolute paths under the slot for every read, edit and command; relative ones land in the main
checkout. In the main checkout start with `git checkout -b <branch> main`. Commit on the branch; do not merge or push. Outside the
working directory write only to the picture folder the brief names, in the main checkout's git-ignored `screenshots/`.

**Neighbours.** When the brief names another implementer's files, leave them alone; in shared files (`own_texts.hpp`,
`ui_texts.json`, `tools/README.md`, `command_line.cpp`, `tests/CMakeLists.txt`) keep edits small, and take text ids that leave a
gap of 10 after the highest one in use.

**Code.** [CLAUDE.md](../../CLAUDE.md), sections Conventions and Never. Module dependencies: only the entries of the touched modules in
[overview.md](../../docs/architecture/overview.md). Texts in Polish and English; no new graphics.

**Size.** When the change needs about half as much again as the brief's estimate, stop and return with what you found.

**Tests.** Only critical ones (CLAUDE.md, Tests), named in the brief or found on the way.

**Checks.** Finish the code before the first build. `tools/kr.ps1 format`, then `tools/check.ps1 -Filter "^<module>\."`, one run per
touched module, in the foreground with a timeout of 600000 ms. No full suite and no slow run.

**Pictures.** For a visible change take screenshots of the running game or editor (`tools/README.md`, `--screenshot` and
`--editor-show`) and look at them yourself. Say in words what they show and what looks wrong.

**Commit.** Conventional Commits in English, ending with the attribution line the brief gives.

**Return**, at most 15 lines: branch and commit; result of each check and the number of builds; your own decisions; what was left out
or looks doubtful; what only a person can check in the game; picture paths. No list of changed files and no retelling of the
brief.
