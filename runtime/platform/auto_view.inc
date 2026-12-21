extern "C" int Vitanum_AutoSuiteView(enum AutoProbe probe)
{
    const VitanumWideMenu *menu = Vitanum_WideMenu();
    switch (probe) {
    case QA_OVERWORLD: return sFieldCamera.load() != nullptr;
    case QA_CATCH:
    case QA_DOUBLES: {
        if (sNamingScreenActive.load()) return 40;
        if (sMenuScreens.load() & (1u << 2)) return 30;
        if (Vitanum_BattleSubmenu()->active) return 20 + Vitanum_BattleSubmenu()->active;
        const auto *battle = Vitanum_BattleControls();
        if (sBattleActive.load() && battle->lifetime) return 1 + battle->mode;
        return 0;
    }
    case QA_BAG: return sBagScreenActive.load() ? Vitanum_BagControls()->current + 1 : 0;
    case QA_PARTY: return Vitanum_FieldUIKind() == 1;
    case QA_SUMMARY:
        if (menu->kind != 1) return 0;
        if (menu->battleMoves && menu->moveDetailWidth == 136) return AUTO_VIEW_SUMMARY_MOVE_DETAILS;
        return 1 + menu->page;
    case QA_DEX: return menu->kind == 2 ? (menu->custom ? 1 : 2 + menu->page) : 0;
    case QA_POKETCH: return sPoketchOverlay.open ? 1 + sPoketchOverlay.transparent : 0;
    case QA_MART: return sShopScreenActive.load();
    case QA_PC: return Vitanum_PCStorageMode();
    case QA_MINING: return Vitanum_MiningLayoutActive();
    case QA_COOK:
        if (PoffinLayoutActive()) return 2 + Vitanum_PoffinPromptActive();
        return sBattleSubmenuScreenActive.load() ? 1 : 0;
    case QA_FEED: return Vitanum_PoffinCaseView();
    case QA_SCRATCH: return Vitanum_ScratchMode();
    case QA_SEALS:
        if (Vitanum_CapsuleMode()) return 1 + Vitanum_CapsuleMode();
        return sBattleSubmenuScreenActive.load() ? 1 : 0;
    case QA_DRESS:
    case QA_VISUAL: return Vitanum_DressMode();
    case QA_DANCE: return Vitanum_DanceActive() ? 1 + Vitanum_DanceControls() : 0;
    case QA_ACTING: return Vitanum_ActingActive() ? 1 + Vitanum_ActingMenu() : 0;
    case QA_MAP:
    case QA_FLY: return Vitanum_TownMapMode();
    case QA_CARD: return Vitanum_TrainerCaseActive() ? 1 + sTrainerCaseOpen : 0;
    case QA_RADAR: return sUndergroundRadarReady.load() ? 1 + sUndergroundRadar.open : 0;
    case QA_TRAP_TOUCH: return Vitanum_FocusedMode() == VITANUM_FOCUS_TRAP;
    case QA_TRAP_BLOW: return Vitanum_FocusedMode() == VITANUM_FOCUS_BLOW_TRAP;
    case QA_ARCADE: return Vitanum_ArcadeStopReady();
    case QA_NAMING: return sNamingScreenActive.load();
    case QA_BERRY: return Vitanum_FocusedMode() == VITANUM_FOCUS_BERRY;
    case QA_SIGNATURE: return Vitanum_FocusedMode() == VITANUM_FOCUS_SIGNATURE;
    case QA_CHAT: return Vitanum_FocusedMode() == VITANUM_FOCUS_CHAT;
    case QA_KEYPAD: return Vitanum_FocusedMode() == VITANUM_FOCUS_TOUCH_WITH_DETAIL;
    case QA_MAIL: return Vitanum_FocusedMode() == VITANUM_FOCUS_MAIL;
    case QA_FRONTIER:
    case QA_CASTLE: return Vitanum_FocusedMode() == VITANUM_FOCUS_MAIN;
    case QA_FACTORY:
    case QA_FACTORY_SWAP: return Vitanum_FocusedMode() == VITANUM_FOCUS_FACTORY;
    case QA_HALL: return Vitanum_FocusedMode() == VITANUM_FOCUS_HALL;
    case QA_RECORDER: return Vitanum_FocusedMode() == VITANUM_FOCUS_MAIN_WITH_DETAIL;
    case QA_GEONET: return Vitanum_FocusedMode() == VITANUM_FOCUS_GEONET || Vitanum_FocusedMode() == VITANUM_FOCUS_TOUCH_WITH_DETAIL;
    case QA_EVOLUTION: return sFieldCamera.load() == nullptr ? 1 : 0;
    case QA_SUMMARY_EDGE:
        if (menu->kind != 1) return 0;
        if (menu->battleMoves && menu->moveDetailWidth == 136) return AUTO_VIEW_SUMMARY_MOVE_DETAILS;
        return 1 + menu->page;
    case QA_CHAMPION: {
        if (Vitanum_BattleSubmenu()->active) return 20 + Vitanum_BattleSubmenu()->active;
        const auto *battle = Vitanum_BattleControls();
        if (sBattleActive.load() && battle->lifetime) return 1 + battle->mode;
        return sFieldCamera.load() == nullptr ? 1 : 0;
    }
    case QA_HM_SURF: return sFieldCamera.load() != nullptr ? 1 : 0;
    case QA_STRESS: return 1;
    case QA_HALL_OF_FAME: return sFieldCamera.load() == nullptr ? 1 : 0;
    default: return 0;
    }
}

extern "C" int Vitanum_AutoSuiteUndergroundReady(void)
{
    return sUndergroundRadarReady.load();
}
