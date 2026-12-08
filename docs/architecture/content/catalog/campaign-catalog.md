# Campaign catalogue

Part of the [content architecture](../README.md). Code: `campaign_catalog.hpp/.cpp` (module `content`);
`campaign_info.hpp/.cpp` and `campaign_progress.hpp/.cpp` (module `data`, namespace `kr::data`). The campaign map
screen, briefing and progress writes after a win are D7 (menu and UI screens); `shell.cpp` calls the scan at startup.

## State

- `CampaignCatalog::scan(campaignsDir, languageChain)` returns an immutable vector of `CampaignEntry`: `id` (three
  characters), `title`, `description`, `folder`, and one `CampaignMission` per mission: `name`, `briefing`, `flag`,
  `nodes` (path dots to the flag), `briefingCorner`, `briefingAudio` (empty when none) and `datPath`.
- `data::CampaignInfo` is the parsed `info.cmp`: id, then per mission the flag point, the node points and a briefing
  corner (bottom right or bottom left). At most `kMaxCampaignMissions` (64).
- `data::CampaignProgress` is `unlocked` (highest open mission, 0-based; mission 0 is always open) and `completedMask`
  (bit i = mission i won). It lives outside the catalogue and outside saves.

## Mechanisms

- **Which campaigns ship** is decided at build time by `campaigns.json` and `kr_copy_campaigns`, which only CMake reads
  ([data-files.md](../data-files.md)).
- **Scan.** Each subdirectory with a readable `info.cmp` (at least one mission) becomes an entry. The whole campaign is
  skipped when any mission's `<ID><nn>/<ID><nn>.dat` is not a regular file (`nn` = index + 1, two digits). A missing
  directory gives an empty catalogue.
- **Order and ids.** Sorted by folder name. A later folder that reuses an id is dropped with a stderr line, because one id
  is one progress file and one save lookup.
- **Texts.** Campaign texts come from `text.<code>.libx` along `languageChain` (first file with the id wins): 0 title,
  2 description, `10 + index` briefing. A mission name is text 200 of the mission's own `<ID><nn>.<code>.libx`; the
  shipped campaigns have none, so it falls back to the campaign's template (text 3, else the legacy text 1), whose `%d`
  becomes `index + 1`. `|` in a name is replaced by a space. Missing texts stay empty.
- **Briefing audio**: the first existing `<ID><nn>.<code>.mp3` along the chain; none leaves the path empty.
- **`info.cmp` parse** (`parseCampaignInfo`): little-endian, length-prefixed id, mission count, per mission a flag, a
  node count, nodes and a corner byte. It fails (nullopt) on truncation, an id that is not exactly three ASCII letters
  or digits (`isValidCampaignId`), a count above 64, an unknown corner, or trailing bytes. The id becomes a file and
  folder name, hence the strict check.
- **Progress** (`campaign_progress`): one text file per campaign, `<savesDir>/Campaigns/<ID>.txt`, two lines
  `unlocked N` and `completed MASK`. `campaignProgressPath` returns an empty path for an invalid id so the path can
  never leave the folder. `recordMissionWin` sets the bit and opens the next mission, never lowering `unlocked`; a loss
  has no function. `isMissionUnlocked` is true for `mission <= unlocked` or when `unlockAll` is set (the shell's
  `unlockCampaigns` option). `loadCampaignProgress` gives initial progress for a missing file and nullopt for a
  malformed one, so a caller about to overwrite can keep a copy; `readCampaignProgress` turns both into initial
  progress. `writeCampaignProgress` writes through a temp file and rename, creates the folder, and refuses an empty
  path, a non-`.txt` path or one containing `..`.

## Invariants

- A catalogue entry always has every mission's `.dat` present and `missions` non-empty.
- Entry order and the id-collision winner depend on folder names only, never on directory iteration order.
- Progress never lowers: `unlocked` only rises, completion bits are only set.
- The progress path is always `Campaigns/<three characters>.txt` under the saves directory.

## Deviations from Remake

- Progress is a small text file (`unlocked`, `completed` mask) kept outside the save list; layout notes are in
  `docs/research/kam-remake/campaign-data.md` section 2. No number in `deviations.md` covers it.
- Remake's ids are `CAMPAIGN_ID_LENGTH` = 3 letters; ours also accepts digits.
- Only the campaigns copied from `campaigns.json` exist; mission scripts are the declarative events of
  [deviations.md](../../../design/deviations.md) #48, so unlisted or fan campaigns are unsupported.

## Gaps

- A campaign with one missing mission `.dat` disappears whole with no log line (a duplicate id does log).
- Progress files are not versioned and carry no checksum.
- Mission count in progress is bounded by 64 through the mask; `unlocked >= 64` in a file is treated as malformed.
- No test covers the text fallbacks (template, legacy template) or briefing audio lookup beyond the shipped data.

## Tests

`tests/content/campaign_catalog_test.cpp`: malformed, incomplete and duplicate-id campaigns are skipped.
`tests/content/campaign_kam_remake_test.cpp`: the installed TSK and TPR parse with their mission counts.
`tests/data/campaign_test.cpp`: `info.cmp` parsing, rejections, the 64-mission limit, invalid ids; progress unlock rules,
malformed files, path refusal, round trip. No dedicated test for sorting by folder name or the `unlockAll` shell
option.
