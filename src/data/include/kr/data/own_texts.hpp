#pragma once

#include <kr/data/json.hpp>
#include <kr/data/libx_file.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace kr::data {

    // The game's own UI strings (assets_src/texts/ui_texts.json), which Remake's libx files do not have.
    // Ids start at kOwnTextBase, above the highest id of every shipped libx (1604).
    //
    // File format: {"<id>": {"eng": "...", "pol": "..."}, ...}. The id is a decimal number at or above
    // kOwnTextBase; the language codes are those of locales.txt. A language may omit a text.
    inline constexpr std::uint32_t kOwnTextBase = 10000;

    inline constexpr std::uint32_t kTextFullscreenBorderless = kOwnTextBase + 1;
    inline constexpr std::uint32_t kTextReimagined = kOwnTextBase + 2;
    inline constexpr std::uint32_t kTextSaveIncompatible = kOwnTextBase + 3;
    inline constexpr std::uint32_t kTextSaveUnreadable = kOwnTextBase + 4;
    inline constexpr std::uint32_t kTextUiScale = kOwnTextBase + 5;
    inline constexpr std::uint32_t kTextAuto = kOwnTextBase + 6;
    inline constexpr std::uint32_t kTextDynamicFog = kOwnTextBase + 7;
    inline constexpr std::uint32_t kTextDeveloperMode = kOwnTextBase + 9;
    inline constexpr std::uint32_t kTextMasterServerOffline = kOwnTextBase + 10;
    inline constexpr std::uint32_t kTextNetworkUnavailable = kOwnTextBase + 11;
    inline constexpr std::uint32_t kTextNoNetwork = kOwnTextBase + 12;
    // "Desync detected at tick %d." the first sentence of the desync overlay; %d is the tick.
    inline constexpr std::uint32_t kTextDesync = kOwnTextBase + 13;
    // "Diagnostic save: %s" the desync overlay's line under it; %s is the file's path.
    inline constexpr std::uint32_t kTextDiagnosticSave = kOwnTextBase + 14;
    // The same line when that file could not be written.
    inline constexpr std::uint32_t kTextDiagnosticSaveFailed = kOwnTextBase + 15;
    // The map editor: the button of the view layers and the problem count.
    inline constexpr std::uint32_t kTextEditorLayers = kOwnTextBase + 16;
    inline constexpr std::uint32_t kTextEditorProblems = kOwnTextBase + 17;
    // The word before the height of the pointer's tile, over the map.
    inline constexpr std::uint32_t kTextEditorHeight = kOwnTextBase + 19;
    // The button that plays the edited map.
    inline constexpr std::uint32_t kTextEditorTry = kOwnTextBase + 20;
    // Saving the edited map: the dialog's title and field, why a name or a save was refused, and the note
    // that it was saved.
    inline constexpr std::uint32_t kTextEditorSaveTitle = kOwnTextBase + 21;
    inline constexpr std::uint32_t kTextEditorMapName = kOwnTextBase + 22;
    inline constexpr std::uint32_t kTextEditorBadName = kOwnTextBase + 23;
    inline constexpr std::uint32_t kTextEditorNameTaken = kOwnTextBase + 24;
    inline constexpr std::uint32_t kTextEditorSaveFailed = kOwnTextBase + 25;
    inline constexpr std::uint32_t kTextEditorSaved = kOwnTextBase + 26;
    // Asked before leaving the editor with unsaved changes.
    inline constexpr std::uint32_t kTextEditorUnsaved = kOwnTextBase + 27;
    inline constexpr std::uint32_t kTextEditorDiscard = kOwnTextBase + 28;
    inline constexpr std::uint32_t kTextEditorEventsLost = kOwnTextBase + 29;
    // The name offered to a map that has none.
    inline constexpr std::uint32_t kTextEditorNewMapName = kOwnTextBase + 30;
    inline constexpr std::uint32_t kTextEditorTryFailed = kOwnTextBase + 31;
    // The editor's left panel: the Town sub-tabs' names, the title of every page that has one, the Terrain
    // sub-tabs' names, the player row's plus and the brush size.
    inline constexpr std::uint32_t kTextEditorTownHouses = kOwnTextBase + 32;
    inline constexpr std::uint32_t kTextEditorTownUnits = kOwnTextBase + 33;
    inline constexpr std::uint32_t kTextEditorTitleGround = kOwnTextBase + 34;
    inline constexpr std::uint32_t kTextEditorTitleHeight = kOwnTextBase + 35;
    inline constexpr std::uint32_t kTextEditorTitleObjects = kOwnTextBase + 38;
    inline constexpr std::uint32_t kTextEditorTitleHouses = kOwnTextBase + 39;
    inline constexpr std::uint32_t kTextEditorTitlePlayer = kOwnTextBase + 41;
    inline constexpr std::uint32_t kTextEditorToolGround = kOwnTextBase + 43;
    inline constexpr std::uint32_t kTextEditorToolObjects = kOwnTextBase + 46;
    inline constexpr std::uint32_t kTextEditorAddPlayer = kOwnTextBase + 47;
    // The Town tab's hint.
    inline constexpr std::uint32_t kTextEditorTownPlanning = kOwnTextBase + 48;
    inline constexpr std::uint32_t kTextEditorBrush = kOwnTextBase + 50;
    // The height brush's controls.
    inline constexpr std::uint32_t kTextEditorSlope = kOwnTextBase + 60;
    inline constexpr std::uint32_t kTextEditorRaiseLower = kOwnTextBase + 61;
    inline constexpr std::uint32_t kTextEditorFlatten = kOwnTextBase + 62;
    inline constexpr std::uint32_t kTextEditorSmooth = kOwnTextBase + 63;
    inline constexpr std::uint32_t kTextEditorFixedHeight = kOwnTextBase + 64;
    inline constexpr std::uint32_t kTextEditorLevel = kOwnTextBase + 65;
    // The names of the terrain kinds the editor paints: the text of kind n is this id + n. Kinds it does not
    // offer have no text.
    inline constexpr std::uint32_t kTextEditorKindBase = kOwnTextBase + 169;

    // The editor's Players page. The start button takes %d for x, then y; the removal button %d for the
    // player's number; "also removed" %s for the counted houses and people. A form list is "one;few;many".
    inline constexpr std::uint32_t kTextEditorHuman = kOwnTextBase + 200;
    inline constexpr std::uint32_t kTextEditorComputer = kOwnTextBase + 201;
    inline constexpr std::uint32_t kTextEditorTeam = kOwnTextBase + 202;
    inline constexpr std::uint32_t kTextEditorColor = kOwnTextBase + 203;
    inline constexpr std::uint32_t kTextEditorRemovePlayer = kOwnTextBase + 206;
    inline constexpr std::uint32_t kTextEditorAlsoRemoved = kOwnTextBase + 207;
    inline constexpr std::uint32_t kTextEditorHouseForms = kOwnTextBase + 208;
    inline constexpr std::uint32_t kTextEditorPeopleForms = kOwnTextBase + 209;
    inline constexpr std::uint32_t kTextEditorSaveMap = kOwnTextBase + 211;

    // What the hint of the editor's field and vineyard buttons adds after the name: %d the growth stage
    // sown, from 1, then %d how many stages there are.
    inline constexpr std::uint32_t kTextEditorGrowthStage = kOwnTextBase + 267;
    // The editor's Units page: the caption of the animals, the numbers a unit is placed with and erasing.
    inline constexpr std::uint32_t kTextEditorAnimals = kOwnTextBase + 262;
    inline constexpr std::uint32_t kTextEditorCount = kOwnTextBase + 263;
    inline constexpr std::uint32_t kTextEditorColumns = kOwnTextBase + 264;
    inline constexpr std::uint32_t kTextEditorFish = kOwnTextBase + 265;
    inline constexpr std::uint32_t kTextEditorEraseUnits = kOwnTextBase + 266;
    // The controls of a selected thing: back to the placing condition, and the barracks' flag point.
    inline constexpr std::uint32_t kTextEditorDefault = kOwnTextBase + 268;
    inline constexpr std::uint32_t kTextEditorFlagPoint = kOwnTextBase + 269;
    // What the hint of the editor's ore ground buttons adds after the name: %d the amount laid in the
    // middle of the brush, then %d the largest amount.
    inline constexpr std::uint32_t kTextEditorDepositAmount = kOwnTextBase + 270;
    // The hint of the ore brush's slope bar, and the ground brush's mask checkbox with its hint.
    inline constexpr std::uint32_t kTextEditorDepositSlopeHint = kOwnTextBase + 280;
    inline constexpr std::uint32_t kTextEditorMask = kOwnTextBase + 281;
    inline constexpr std::uint32_t kTextEditorMaskHint = kOwnTextBase + 282;
    // The ground brush's checkboxes for picture variants and for the rotation of the tiles, with hints.
    inline constexpr std::uint32_t kTextEditorVariants = kOwnTextBase + 290;
    inline constexpr std::uint32_t kTextEditorVariantsHint = kOwnTextBase + 291;
    inline constexpr std::uint32_t kTextEditorRandomTurn = kOwnTextBase + 292;
    inline constexpr std::uint32_t kTextEditorRandomTurnHint = kOwnTextBase + 293;
    // The map editor's object page: the categories, what the chosen category's hint adds (%d its density),
    // the replace checkbox, the tree ages, and the ground page's checkbox that scatters objects.
    inline constexpr std::uint32_t kTextEditorTrees = kOwnTextBase + 300;
    inline constexpr std::uint32_t kTextEditorMixed = kOwnTextBase + 301;
    inline constexpr std::uint32_t kTextEditorFlowers = kOwnTextBase + 302;
    inline constexpr std::uint32_t kTextEditorMushrooms = kOwnTextBase + 303;
    inline constexpr std::uint32_t kTextEditorStumps = kOwnTextBase + 304;
    inline constexpr std::uint32_t kTextEditorDeadwood = kOwnTextBase + 305;
    inline constexpr std::uint32_t kTextEditorStones = kOwnTextBase + 306;
    inline constexpr std::uint32_t kTextEditorBushes = kOwnTextBase + 307;
    inline constexpr std::uint32_t kTextEditorCactus = kOwnTextBase + 308;
    inline constexpr std::uint32_t kTextEditorRuins = kOwnTextBase + 309;
    inline constexpr std::uint32_t kTextEditorDensity = kOwnTextBase + 310;
    inline constexpr std::uint32_t kTextEditorReplaceObjects = kOwnTextBase + 311;
    inline constexpr std::uint32_t kTextEditorTreeAge = kOwnTextBase + 312;
    inline constexpr std::uint32_t kTextEditorAgeYoung = kOwnTextBase + 313;
    inline constexpr std::uint32_t kTextEditorAgeMedium = kOwnTextBase + 314;
    inline constexpr std::uint32_t kTextEditorAgeBig = kOwnTextBase + 315;
    inline constexpr std::uint32_t kTextEditorAgeFull = kOwnTextBase + 316;
    inline constexpr std::uint32_t kTextEditorAgeMixed = kOwnTextBase + 317;
    inline constexpr std::uint32_t kTextEditorAddObjects = kOwnTextBase + 318;

    // The map editor's menu page: the question before deleting a map and why renaming or deleting one
    // failed. %s is the map's name in the question, the reason in the others.
    inline constexpr std::uint32_t kTextMapDeleteQuestion = kOwnTextBase + 212;
    inline constexpr std::uint32_t kTextMapRenameFailed = kOwnTextBase + 213;
    inline constexpr std::uint32_t kTextMapDeleteFailed = kOwnTextBase + 214;

    // The names of the player colours a list offers: the text of colour i, counted from 0 in the order of
    // the multiplayer colour list, is this id + i.
    inline constexpr std::uint32_t kTextColorNameBase = kOwnTextBase + 220;
    // The editor's lock pages: their titles, the states a hint names after a house, unit or ware, and the
    // captions over the warriors.
    inline constexpr std::uint32_t kTextEditorTitleHouseLocks = kOwnTextBase + 250;
    inline constexpr std::uint32_t kTextEditorTitleUnitLocks = kOwnTextBase + 251;
    inline constexpr std::uint32_t kTextEditorTitleTradeLocks = kOwnTextBase + 252;
    inline constexpr std::uint32_t kTextEditorLocked = kOwnTextBase + 253;
    inline constexpr std::uint32_t kTextEditorFromStart = kOwnTextBase + 254;
    inline constexpr std::uint32_t kTextEditorAfterRequired = kOwnTextBase + 255;
    inline constexpr std::uint32_t kTextEditorAllowed = kOwnTextBase + 256;
    inline constexpr std::uint32_t kTextEditorInBarracks = kOwnTextBase + 257;
    inline constexpr std::uint32_t kTextEditorInTownHall = kOwnTextBase + 258;
    // Shown by the editor for a map opened without its mission.
    // The map editor's Generator page.
    inline constexpr std::uint32_t kTextEditorTitleGenerator = kOwnTextBase + 450;
    inline constexpr std::uint32_t kTextEditorGenPlayers = kOwnTextBase + 451;
    inline constexpr std::uint32_t kTextEditorGenTeams = kOwnTextBase + 452;
    inline constexpr std::uint32_t kTextEditorGenFreeForAll = kOwnTextBase + 453;
    inline constexpr std::uint32_t kTextEditorGenSeed = kOwnTextBase + 454;
    inline constexpr std::uint32_t kTextEditorGenPin = kOwnTextBase + 455;
    inline constexpr std::uint32_t kTextEditorGenRun = kOwnTextBase + 456;
    inline constexpr std::uint32_t kTextEditorGenRunning = kOwnTextBase + 457;
    inline constexpr std::uint32_t kTextEditorGenAsk = kOwnTextBase + 458;
    inline constexpr std::uint32_t kTextEditorGenDone = kOwnTextBase + 459;
    inline constexpr std::uint32_t kTextEditorGenFlawed = kOwnTextBase + 460;
    inline constexpr std::uint32_t kTextEditorGenNone = kOwnTextBase + 461;
    inline constexpr std::uint32_t kTextEditorGenPlayer = kOwnTextBase + 462;
    inline constexpr std::uint32_t kTextEditorGenLeak = kOwnTextBase + 463;
    inline constexpr std::uint32_t kTextEditorGenCutOff = kOwnTextBase + 464;
    inline constexpr std::uint32_t kTextEditorGenNoRoom = kOwnTextBase + 465;
    inline constexpr std::uint32_t kTextEditorGenSoil = kOwnTextBase + 466;
    inline constexpr std::uint32_t kTextEditorGenTimber = kOwnTextBase + 467;
    inline constexpr std::uint32_t kTextEditorGenIronMines = kOwnTextBase + 468;
    inline constexpr std::uint32_t kTextEditorGenGoldMines = kOwnTextBase + 469;
    inline constexpr std::uint32_t kTextEditorGenStone = kOwnTextBase + 470;
    inline constexpr std::uint32_t kTextEditorGenCoal = kOwnTextBase + 471;
    inline constexpr std::uint32_t kTextEditorGenIron = kOwnTextBase + 472;
    inline constexpr std::uint32_t kTextEditorGenGold = kOwnTextBase + 473;

    inline constexpr std::uint32_t kTextEditorMissionLost = kOwnTextBase + 420;
    // The ground uncovered for a player from the start: the button's hint.
    inline constexpr std::uint32_t kTextEditorRevealedArea = kOwnTextBase + 390;

    // The list of the map's problems: its text when there are none, then the name of each kind of problem
    // at kTextEditorProblemBase + the kind's number.
    inline constexpr std::uint32_t kTextEditorNoProblems = kOwnTextBase + 330;
    inline constexpr std::uint32_t kTextEditorProblemBase = kOwnTextBase + 331;

    // The map editor's map settings page: its title, which the menu's button to it shows too, then the fog of
    // war's section: its caption, its checkboxes and their hints.
    inline constexpr std::uint32_t kTextEditorMapSettings = kOwnTextBase + 410;
    inline constexpr std::uint32_t kTextEditorFogLocked = kOwnTextBase + 411;
    inline constexpr std::uint32_t kTextEditorFog = kOwnTextBase + 412;
    inline constexpr std::uint32_t kTextEditorFogDynamic = kOwnTextBase + 413;
    inline constexpr std::uint32_t kTextEditorFogDynamicHint = kOwnTextBase + 414;
    inline constexpr std::uint32_t kTextEditorFogLockedHint = kOwnTextBase + 415;

    // The box of the map's debug layers: group titles, layer names, then the words of their legends.
    inline constexpr std::uint32_t kTextGizmoMovement = kOwnTextBase + 100;
    inline constexpr std::uint32_t kTextGizmoTiles = kOwnTextBase + 101;
    inline constexpr std::uint32_t kTextGizmoTerrain = kOwnTextBase + 102;
    inline constexpr std::uint32_t kTextGizmoPassability = kOwnTextBase + 103;
    inline constexpr std::uint32_t kTextGizmoWolves = kOwnTextBase + 104;
    inline constexpr std::uint32_t kTextGizmoFish = kOwnTextBase + 105;
    inline constexpr std::uint32_t kTextGizmoCrabs = kOwnTextBase + 106;
    inline constexpr std::uint32_t kTextGizmoRoadsOnly = kOwnTextBase + 107;
    inline constexpr std::uint32_t kTextGizmoCorners = kOwnTextBase + 109;
    inline constexpr std::uint32_t kTextGizmoReserved = kOwnTextBase + 110;
    inline constexpr std::uint32_t kTextGizmoRoadWorks = kOwnTextBase + 111;
    inline constexpr std::uint32_t kTextGizmoFixedLook = kOwnTextBase + 112;
    inline constexpr std::uint32_t kTextGizmoDeposits = kOwnTextBase + 113;
    inline constexpr std::uint32_t kTextGizmoGrid = kOwnTextBase + 115;
    inline constexpr std::uint32_t kTextGizmoHeight = kOwnTextBase + 116;
    inline constexpr std::uint32_t kTextGizmoGround = kOwnTextBase + 117;
    inline constexpr std::uint32_t kTextGizmoHouse = kOwnTextBase + 119;
    inline constexpr std::uint32_t kTextGizmoFence = kOwnTextBase + 120;
    inline constexpr std::uint32_t kTextGizmoDigging = kOwnTextBase + 121;
    inline constexpr std::uint32_t kTextGizmoRoad = kOwnTextBase + 122;
    inline constexpr std::uint32_t kTextGizmoField = kOwnTextBase + 123;
    inline constexpr std::uint32_t kTextGizmoVineyard = kOwnTextBase + 124;
    inline constexpr std::uint32_t kTextGizmoPlainTile = kOwnTextBase + 125;
    inline constexpr std::uint32_t kTextGizmoBlendedTile = kOwnTextBase + 126;
    inline constexpr std::uint32_t kTextGizmoStone = kOwnTextBase + 127;
    inline constexpr std::uint32_t kTextGizmoCoal = kOwnTextBase + 128;
    inline constexpr std::uint32_t kTextGizmoIron = kOwnTextBase + 129;
    inline constexpr std::uint32_t kTextGizmoGold = kOwnTextBase + 130;
    inline constexpr std::uint32_t kTextGizmoSpent = kOwnTextBase + 131;
    inline constexpr std::uint32_t kTextGizmoLow = kOwnTextBase + 133;
    inline constexpr std::uint32_t kTextGizmoHigh = kOwnTextBase + 134;
    inline constexpr std::uint32_t kTextGizmoNoWalk = kOwnTextBase + 136;
    inline constexpr std::uint32_t kTextGizmoGrass = kOwnTextBase + 137;
    inline constexpr std::uint32_t kTextGizmoSand = kOwnTextBase + 138;
    inline constexpr std::uint32_t kTextGizmoDirt = kOwnTextBase + 139;
    inline constexpr std::uint32_t kTextGizmoRock = kOwnTextBase + 140;
    inline constexpr std::uint32_t kTextGizmoSnow = kOwnTextBase + 141;
    inline constexpr std::uint32_t kTextGizmoWater = kOwnTextBase + 142;
    inline constexpr std::uint32_t kTextGizmoSwamp = kOwnTextBase + 143;
    inline constexpr std::uint32_t kTextGizmoLava = kOwnTextBase + 144;
    inline constexpr std::uint32_t kTextGizmoOres = kOwnTextBase + 145;

    // The map editor's page that changes the size of the map. The texts with %s take a number or a range.
    inline constexpr std::uint32_t kTextEditorResize = kOwnTextBase + 360;
    inline constexpr std::uint32_t kTextEditorResizeLeft = kOwnTextBase + 361;
    inline constexpr std::uint32_t kTextEditorResizeTop = kOwnTextBase + 362;
    inline constexpr std::uint32_t kTextEditorResizeRight = kOwnTextBase + 363;
    inline constexpr std::uint32_t kTextEditorResizeBottom = kOwnTextBase + 364;
    inline constexpr std::uint32_t kTextEditorResizeSize = kOwnTextBase + 365;
    inline constexpr std::uint32_t kTextEditorResizeLimits = kOwnTextBase + 366;
    inline constexpr std::uint32_t kTextEditorResizeRemoves = kOwnTextBase + 367;
    inline constexpr std::uint32_t kTextEditorResizeHouses = kOwnTextBase + 368;
    inline constexpr std::uint32_t kTextEditorResizeUnits = kOwnTextBase + 369;
    inline constexpr std::uint32_t kTextEditorResizeStarts = kOwnTextBase + 370;
    inline constexpr std::uint32_t kTextEditorResizeApply = kOwnTextBase + 371;
    inline constexpr std::uint32_t kTextEditorResizeHint = kOwnTextBase + 372;
    inline constexpr std::uint32_t kTextEditorResizeFields = kOwnTextBase + 373;
    inline constexpr std::uint32_t kTextEditorResizeReveals = kOwnTextBase + 374;
    inline constexpr std::uint32_t kTextEditorResizeOrders = kOwnTextBase + 375;
    inline constexpr std::uint32_t kTextEditorResizeDefence = kOwnTextBase + 376;
    inline constexpr std::uint32_t kTextEditorResizeFlags = kOwnTextBase + 377;
    inline constexpr std::uint32_t kTextEditorResizeMoved = kOwnTextBase + 378;

    struct OwnTextsResult {
        // One library per code of the requested chain, in that order; meaningful only when ok().
        std::vector<TextLibrary> libraries;
        JsonError error;

        [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    };

    // `minId` is the lowest id accepted: kOwnTextBase for our own file, 0 for the game texts the importer
    // converts from the libx files (texts/game_texts.<code>.json, one language per file).
    [[nodiscard]] OwnTextsResult parseOwnTexts(std::string_view json, const std::vector<std::string>& chain,
                                               std::uint32_t minId = kOwnTextBase);

    // Reads `path` from disk and parses it; the error's `file` is set to the path.
    [[nodiscard]] OwnTextsResult readOwnTexts(const std::filesystem::path& path,
                                              const std::vector<std::string>& chain,
                                              std::uint32_t minId = kOwnTextBase);

    // The file text for one language in the shape above: ids ascending, absent texts left out.
    [[nodiscard]] std::string writeOwnTexts(std::string_view code, const TextLibrary& library);

}
