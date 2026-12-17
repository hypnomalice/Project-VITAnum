// Included by the Town Map overlay. Keep destination validation and movement in the game.
static BOOL TownVitaActive(void)
{
    return Vitanum_TownMapMode() != 0;
}

static int TownVitaClamp(int value, int low, int high)
{
    if (value < low) return low;
    return value > high ? high : value;
}

static void TownVitaPublish(TownMapAppData *appData)
{
    if (!Vitanum_FieldUIAllowed()) return;
    TownMapGraphicsManager *graphics = appData->graphicsMan;
    const TownMapBlock *block = graphics->hoveredBlock;
    const BOOL fly = appData->mode == TOWN_MAP_MODE_FLY;
    const BOOL wall = appData->mode == TOWN_MAP_MODE_WALL_MAP;
    const BOOL zoom = graphics->showingZoomedInMap;
    if (zoom) Vitanum_SetTownMapCursor(
        graphics->cursorX*16+8 - TownVitaClamp(graphics->zoomedInMapCoords.x, 8, 248),
        graphics->cursorZ*16+8 - TownVitaClamp(graphics->zoomedInMapCoords.y, 80, 304));
    const TownMapAppFlyLocation *destination = NULL;
    if (block && (fly || appData->context->flyMonSlot != PARTY_SLOT_NONE)) {
        destination = TownMap_GetFlyLocationAtPos(graphics->flyLocations, graphics->hoveredLocationMapHeader,
            graphics->cursorX, graphics->cursorZ);
    }
    const BOOL eligible = destination && destination->isUnlocked;
    const unsigned state = TOWN_VITA_ACTIVE | (fly ? TOWN_VITA_FLY : 0) | (wall ? TOWN_VITA_WALL : 0)
        | (zoom ? TOWN_VITA_ZOOM : 0) | (eligible ? TOWN_VITA_ELIGIBLE : 0)
        | (fly && destination && !eligible ? TOWN_VITA_LOCKED : 0)
        | (graphics->vitaFlyConfirm ? TOWN_VITA_CONFIRM : 0)
        | (graphics->zoomedInMapTransitionStage ? TOWN_VITA_TRANSITION : 0);
    if (graphics->vitaState == state && graphics->vitaBlock == block
        && graphics->vitaMapHeader == graphics->hoveredLocationMapHeader
        && graphics->vitaPaintedButtonFrame == graphics->vitaButtonFrame) return;
    graphics->vitaState = state;
    graphics->vitaBlock = block;
    graphics->vitaMapHeader = graphics->hoveredLocationMapHeader;
    graphics->vitaPaintedButtonFrame = graphics->vitaButtonFrame;

    String *header = MessageLoader_GetNewString(appData->townMapStrings, fly ? 0 : 1);
    String *description = NULL;
    if (block && !graphics->vitaFlyConfirm) {
        const TownMapLocationDescCheckResults *check = &appData->context->descCheckResults[block->index];
        const BOOL areaVisible = block->areaDescString != 0xFFFF && (!check->areaDescHasCheck || check->areaDescCheckResult);
        const BOOL placeVisible = block->landmarkDescString != 0xFFFF && (!check->landmarkDescHasCheck || check->landmarkCheckResult);
        if (zoom && placeVisible) description = MessageLoader_GetNewString(appData->townMapStrings, block->landmarkDescString);
        else if (areaVisible) description = MessageLoader_GetNewString(appData->townMapStrings, block->areaDescString);
        else if (placeVisible) description = MessageLoader_GetNewString(appData->townMapStrings, block->landmarkDescString);
    }
    Vitanum_PaintTownMap(state, appData->zoomButtonStates, graphics->vitaButtonFrame, header,
        block ? appData->hoveredMapName : NULL, description, appData->heapID);
    if (description) String_Free(description);
    String_Free(header);
}

static BOOL TownVitaIn(int x, int y, int left, int top, int width, int height)
{
    return x >= left && x < left + width && y >= top && y < top + height;
}

static void TownVitaPick(TownMapAppData *appData, int sx, int sy)
{
    TownMapGraphicsManager *graphics = appData->graphicsMan;
    int x, z;
    if (graphics->showingZoomedInMap) {
        const int scrollX = TownVitaClamp(graphics->zoomedInMapCoords.x, 8, 248);
        const int scrollY = TownVitaClamp(graphics->zoomedInMapCoords.y, 80, 304);
        x = (sx + scrollX) / 16;
        z = (sy + scrollY) / 16;
    } else {
        x = (sx - TOWN_MAP_GRID_X_OFFSET + TOWN_MAP_GRID_SPACING/2) / TOWN_MAP_GRID_SPACING;
        z = (sy - TOWN_MAP_GRID_Y_OFFSET + TOWN_MAP_GRID_SPACING/2) / TOWN_MAP_GRID_SPACING;
    }
    if (x < 1 || x > 28 || z < 6 || z > 28 || (x == graphics->cursorX && z == graphics->cursorZ)) return;
    graphics->cursorX = x;
    graphics->cursorZ = z;
    graphics->zoomedInMapCoords.x = x * 16 + 8 - 112;
    graphics->zoomedInMapCoords.y = z * 16 - 96;
    MoveZoomedInMap(appData, graphics->zoomedInMapCoords.x, graphics->zoomedInMapCoords.y);
    Sprite_SetPositionXY(graphics->cursorSprite, TOWN_MAP_GRID_X(x), TOWN_MAP_GRID_Y(z));
    UpdateHoveredLocation(appData);
    UpdateBottomScreenText(appData);
    Sound_PlayEffect(SEQ_SE_DP_DECIDE_sseq);
}

static int TownVitaInput(TownMapAppData *appData)
{
    TownMapGraphicsManager *graphics = appData->graphicsMan;
    if (graphics->zoomedInMapTransitionStage) return 0;
    const unsigned state = graphics->vitaState;
    const BOOL fly = (state & TOWN_VITA_FLY) != 0;
    int x = -1, y = -1;
    const BOOL tap = TouchScreen_Tapped() && Vitanum_TownMapContact(&x, &y);
    const BOOL back = JOY_NEW(PAD_BUTTON_B) || (tap && x >= 824 && y >= TOWN_MAP_FOOTER_Y)
        || (appData->mode == TOWN_MAP_MODE_ITEM && GameShortcuts_TakeMapCloseRequest());
    if (graphics->vitaFlyConfirm) {
        if (back || (tap && TownVitaIn(x, y, TOWN_MAP_NO_X, TOWN_MAP_CONFIRM_Y, TOWN_MAP_CONFIRM_W, TOWN_MAP_CONFIRM_H))) {
            graphics->vitaFlyConfirm = FALSE;
            TownVitaPublish(appData);
            Sound_PlayEffect(SEQ_SE_DP_DECIDE_sseq);
        } else if (JOY_NEW(PAD_BUTTON_A) || (tap && TownVitaIn(x, y, TOWN_MAP_CONFIRM_X,
            TOWN_MAP_CONFIRM_Y, TOWN_MAP_CONFIRM_W, TOWN_MAP_CONFIRM_H))) {
            if (CanFlyToHoveredLocation(appData)) {
                Sound_PlayEffect(SEQ_SE_DP_DECIDE_sseq);
                return 1;
            }
        }
        return 0;
    }
    if (back) {
        Sound_PlayEffect(SEQ_SE_DP_DECIDE_sseq);
        return 1;
    }
    // Keep the cursor and destination fixed until the prompt is resolved.
    if (graphics->queuedMovement || graphics->zoomedMapMvtStage) {
        HandleInput(appData, gSystem.heldKeys);
        return 0;
    }
    if ((state & TOWN_VITA_ELIGIBLE) && (JOY_NEW(PAD_BUTTON_A)
        || (tap && x >= TOWN_MAP_PANEL_X && (fly ? y >= TOWN_MAP_ACTION_Y && y < 491 : y >= 345 && y < 392)))) {
        graphics->vitaFlyConfirm = TRUE;
        TownVitaPublish(appData);
        Sound_PlayEffect(SEQ_SE_DP_DECIDE_sseq);
        return 0;
    }
    if (!(state & TOWN_VITA_WALL) && (JOY_NEW(PAD_BUTTON_Y)
        || (!fly && tap && x >= TOWN_MAP_PANEL_X && y >= TOWN_MAP_ACTION_Y && y < 491))) {
        SwitchBottomScreen(appData, graphics->showingZoomedInMap);
        // This tap has already been captured on the press edge.
        graphics->zoomedInMapTransitionStage = 2;
        TownVitaPublish(appData);
        return 0;
    }
    if (tap && TownVitaIn(x, y, TOWN_MAP_X, TOWN_MAP_Y, TOWN_MAP_SRC_W*TOWN_MAP_SCALE, TOWN_MAP_SRC_H*TOWN_MAP_SCALE)) {
        TownVitaPick(appData, TOWN_MAP_SRC_X + (x - TOWN_MAP_X)/TOWN_MAP_SCALE,
            TOWN_MAP_SRC_Y + (y - TOWN_MAP_Y)/TOWN_MAP_SCALE);
    } else {
        HandleInput(appData, gSystem.heldKeys);
    }
    return 0;
}
