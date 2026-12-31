// Identificadores dos botões da interface.
#pragma once
enum ButtonId {
	bNone, bMenu, bPause, bFaster, bSlower, bCheatPanel, bArmy, bIdle, bHeroKey, bBox, bCancel, bConfirm, bAdd,
	bMove, bAttack, bStop, bHold, bPatrol, bConvertCmd, bRepair, bEnterCmd, bBuildMenu, bSpellMenu, bBack, bDemolish, bHeroPanel,
	bRally, bEject, bProduce, bBuildItem, bSpell, bSpellChoice, bSchool, bQueue, bOne, bTrade, bAllyTip,
	bFormMenu, bMoodMenu, bForm, bFormTurn, bTogether, bMood, bGuard, bLoop, bMend,
	bClose, bPanel, bSaveSlot, bLoadSlot, bDropSlot, bRestart, bResign, bQuit, bTab, bPage, bToggle, bChoice, bCheat, bSpawnUnit, bSpawnRace, bSpawnCount, bSpend, bKeep, bNext, bSkip, bGoals, bQuickSave, bQuickLoad, bTurn, bRadius, bDeselect,
	bChat, bChatTo, bChatType, bChatSend, bPhrase,
	bGive, bBagFirst, // daqui até bBagLast: Game::pressBag
	bBag = bBagFirst, bShopOpen, bQuestOpen, bDrink, bSlot, bWear, bDrop, bSell, bBuy, bQuestYes, bQuestNo, bBagLast = bQuestNo,
	bSliderBase = 1000,
};
enum SliderId {
	sSharp = bSliderBase, sGlow, sVibrance, sContrast, sGamma, sBrightness, sCrt, sVignette, sWarmth, sZoom, sEffects, sVoices, sMusic, sScale, sScroll,
};
enum ToggleId { tSmooth, tVsync, tWater, tDeband, tFps, tHealth, tEdge, tDragSelect, tRemade, tEffects, tCheats, tCount };
