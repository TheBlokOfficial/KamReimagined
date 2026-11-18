# G5 leftovers: barracks TakeOut rules, armor workshop toggle, panel states

Remake r16397 source in the reference copy (`src/` paths). Session 110. Changelog entries after r16397 not checked.

**Warfare into a store (Observable).** A store refuses a warfare ware only while the owner has a barracks whose
delivery mode is Delivery and which accepts that ware (not-accept flag clear). A barracks in TakeOut or with the ware
flagged not-accept does not block; with no such barracks a store takes warfare. The source is not looked at, so a store
in TakeOut is blocked the same way (`hands/KM_HandLogistics.pas:1239-1259`). Store to store needs the source store in
TakeOut with its no-take-out flag clear, or an incomplete target store (`:1264-1270`); a serf in flight abandons on the
same rule (`houses/KM_HouseStore.pas:267-277`, `units/tasks/KM_UnitTaskDelivery.pas:188, 377`).

**Barracks as source (Observable).** Only warfare leaves; the target must be a market (any mode), or a store or barracks
while the barracks is in TakeOut and the ware's no-take-out flag is clear (`houses/KM_HouseBarracks.pas:305-322`,
`KM_HandLogistics.pas:1272-1282`).

**Bid extras by house type (Internal).** `TryCalculateBidBasic` (`KM_HandLogistics.pas:1587-1590`, not for the accurate
kind): +1000 when the demand is "any ware" (a store) or when the source is a store and the demand is not a warfare
demand. A barracks source has no extra of its own; to a store it pays the +1000 of the "any ware" demand. Other terms in
`TryCalculateBid` (`:1594-1653`): `+20 × CheckWareIn` for ordinary houses, town hall +5000 above 500 gold else +2,
barracks demand from a store holding more than 50 of the ware +10000.

**Barracks page no-take-out flag (Observable).** Same as the store: orange triangle sprite 676, 12 × 12 at the ware
cell's top-left (the red not-accept triangle 49 at +16), not clickable itself, hint 1260 "Supply of %s is prohibited"
with the ware name. LMB toggles accept, Shift+LMB accept for all; RMB toggles no-take-out, Shift+RMB the all form; the
recruit cell has no RMB (`gui/pages_game/KM_GUIGameHouse.pas:482-489, 1258, 1500-1536`; store `:356, 1543-1571`).

**Armor workshop ware toggle (Observable).** Per-input flags for timber and leather, default accepted, saved; a click on
a ware row sends a house command applied when it executes (no extra delay found). Off: the demand stays queued but no
new pairing (completed house only) and a serf in flight abandons, exactly like a house not in Delivery mode (the two are
ORed); stock inside stays and is consumed. No link to the distribution caps. GUI: a "House needs" label and two ware
rows (icon, ware name as caption and hint, stock count) at panel (0, 76); the red triangle 49, 12 × 12 at
(TB_WIDTH − 12, 2 + i × LINE_HEIGHT) shows while the ware is refused; plain click only, no RMB or Shift
(`houses/KM_HouseArmorWorkshop.pas:12-79`, `KM_GUIGameHouse.pas:546-557, 955-965, 1475-1488`, `KM_Houses.pas:1001-1004`).

**Worker button states (Observable).** Hungry worker: button disabled, icon the inn's GUI icon; hungry means condition
below `UNIT_MIN_CONDITION` = 360 (`KM_GUIGameHouse.pas:657-666`, `KM_Houses.pas:1454-1457`, `units/KM_Units.pas:2050-2053`,
`common/KM_Defaults.pas:372`). No worker: icon greyed at once, no delay (`:1059`). Closed for worker: greyed plus red
triangle 49 at (78, 42).

**Demolish page (Observable).** Text 143 at (0, 130), centred, grey, wrapped; Destroy (142, hint 144) at (0, 185) and
Cancel (135) at (0, 220), both TB_WIDTH × 30; shown with name, flag, logo, worker image and HP bar; worker button hidden
(`KM_GUIGameHouse.pas:219-226, 618-632`).

**Under construction page (Observable).** Text 141 at (0, 110), centred, grey; wood 655 at (40, 170) and stone 654 at
(100, 170), 40 × 40; labels `delivered / cost` at (60, 210) and (120, 210); worker image only if the house can have a
worker; delivery-mode, repair and worker buttons hidden (`:210-217, 635-654`). Shared: panel (TB_PAD, 44) TB_WIDTH × 332,
flag (0, 17) sprite 1159, name (0, 14), HP bar (120, 50) 55 × 15.
