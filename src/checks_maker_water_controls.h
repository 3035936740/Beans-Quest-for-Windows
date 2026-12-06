#pragma once

// Real course bakes, editor commands, physics contacts and framebuffer comparisons.
int makerWaterChangedPixels(const u8 *before, int lo, int hi) {
    static u8 pixels[512 * 384 * 4];
    glReadPixels(0, 0, 512, 384, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    int count = 0;
    for (int y = lo; y < hi; y++)
        for (int x = 0; x < 512; x++) {
            int i = (y * 512 + x) * 4;
            count += pixels[i] != before[i] || pixels[i + 1] != before[i + 1] ||
                     pixels[i + 2] != before[i + 2];
        }
    return count;
}

void makerWaterRenderChecks() {
    int oldW = clientW, oldH = clientH;
    resizeNativeViewport(1024, 768);
    screenScale = 1;
    viewportW = 512;
    viewportH = 384;
    viewW = 512;
    viewH = 384;
    nativeViewportProjection();
    edOpen(MAKER_SLOTS - 1, true, 4);
    MakerLevel &course = makerEd.level;
    course.tileCount = course.objectCount = 0;
    course.head.startX = 48;
    course.head.startY = 320;
    MakerObject water = {};
    water.klass = 667806108659ULL;
    water.x = 256;
    water.y = 144;
    water.w = 320;
    water.h = 160;
    edBeginGroup();
    edAddObject(water);
    water.x = 464;
    water.w = 64;
    water.h = 32;
    edAddObject(water);
    makerStartRun(course, MAKER_SLOTS - 1, true, false, Vec{0, 0});
    readyTimer = transitionTime = 0;
    camX = camY = 0;
    int waterIndex = -1, waves = 0, bubbles = 0;
    bool order = true;
    for (int i = 0; i < entityCount; i++) {
        Entity &e = entities[i];
        if (e.kind == WATER && waterIndex < 0)
            waterIndex = i;
        if (e.source->klass == 528389847068ULL || e.source->klass == 677112438672ULL) {
            waves += e.source->klass == 528389847068ULL;
            bubbles += e.source->klass == 677112438672ULL;
            order &= e.layer == current.layerCount - 1 && e.z > -10;
        }
    }
    check(waves == 2 && bubbles == 1 && order,
          "Deep and shallow custom pools place native particles in front of the water tint");
    check(waterIndex >= 0 && bodies[waterIndex]->GetFixtureList()->IsSensor() &&
              entities[waterIndex].source->behavior("WaterAreaBehaviour")->num("bean-density") == 15,
          "Custom water retains its original buoyancy sensor while changing only decoration");
    for (int frame = 1; frame <= 240; frame++)
        nativeContinuousAdvanceScene(current, 1, frame / 60.0f, 1 / 60.0f);
    for (int i = 0; i < entityCount; i++) {
        entities[i].state.timer = 4;
        if (entities[i].source->klass == 528389847068ULL ||
            entities[i].source->klass == 677112438672ULL)
            entities[i].state.gone = 1;
    }
    static u8 baseline[512 * 384 * 4];
    makerWeatherCheckClear();
    drawWorld();
    glReadPixels(0, 0, 512, 384, GL_RGBA, GL_UNSIGNED_BYTE, baseline);
    for (int kind = 0; kind < 2; kind++) {
        for (int i = 0; i < entityCount; i++) {
            u64 klass = entities[i].source->klass;
            if (klass == 528389847068ULL || klass == 677112438672ULL)
                entities[i].state.gone = klass != (kind ? 677112438672ULL : 528389847068ULL);
        }
        makerWeatherCheckClear();
        drawWorld();
        check(makerWaterChangedPixels(baseline, kind ? 64 : 215, kind ? 215 : 232) > 10,
              kind ? "Actual custom-course bubbles remain visible after the water fill is drawn"
                   : "Actual custom-course ripples brighten the surface after the water fill is drawn");
    }
    for (int i = 0; i < entityCount; i++)
        if (entities[i].source->base == 5)
            entities[i].state.gone = 0;
    makerWeatherCheckClear();
    drawWorld();
    SwapBuffers(gameDC);
    capture("test-output/maker-water-play.bmp");

    makerRun = MakerRunState{};
    makerPlayLevel = 0;
    edRefreshWater();
    Object *source = &makerEd.water.objects[0];
    for (int frame = 1; frame <= 240; frame++) {
        makerEd.waterAge = frame / 60.0f;
        for (int i = 0; i < makerEd.water.objectCount; i++) {
            Object &o = makerEd.water.objects[i];
            if (o.base != 5)
                continue;
            Vec c = center(o.rect);
            Rect bounds = shifted(nativeParticleEmitterBounds(o.rect, 1), -c.x, -c.y);
            nativeContinuousFor(o, bounds, 1, makerEd.waterAge);
        }
    }
    Rect r = edObjectRect(course.objects[0]);
    makerWeatherCheckClear();
    edDrawWater(r, 1, -1);
    glReadPixels(0, 0, 512, 384, GL_RGBA, GL_UNSIGNED_BYTE, baseline);
    edDrawWater(r, 1, 0);
    check(makerWaterChangedPixels(baseline, 215, 232) > 10 &&
              makerWaterChangedPixels(baseline, 64, 215) > 10,
          "Editor preview renders animated surface ripples and underwater bubbles over its real gradient");
    Rect moved = shifted(r, 32, 48);
    moved.r += 64;
    makerWeatherCheckClear();
    edDrawWater(moved, 1, -1);
    glReadPixels(0, 0, 512, 384, GL_RGBA, GL_UNSIGNED_BYTE, baseline);
    edDrawWater(moved, 1, 0);
    check(source == &makerEd.water.objects[0] &&
              makerWaterChangedPixels(baseline, 263, 280) > 10,
          "Water move/resize preview keeps a stable particle source and follows the preview surface");
    makerWeatherCheckClear();
    edDrawWater(r, 1, 0);
    edDrawWater(edObjectRect(course.objects[1]), 1, 1);
    SwapBuffers(gameDC);
    capture("test-output/maker-water-editor.bmp");
    check(glGetError() == GL_NO_ERROR, "Water course and editor decoration render without GL errors");
    resizeNativeViewport(oldW, oldH);
}

void makerGridChecks() {
    // Select through the actual recent-brush palette path, then paint with the resulting snap.
    makerBuildCatalog();
    const int cases[][3] = {{16, 32, 16}, {64, 16, 16}, {4, 32, 4}, {64, 64, 32},
                            {32, 96, 32}, {2, 32, 2}, {1, 32, 1}, {24, 32, 32},
                            {20, 64, 16}, {12, 32, 16}, {6, 32, 8}, {3, 32, 4}};
    edOpen(MAKER_SLOTS - 1, true, 2);
    MakerLevel &course = makerEd.level;
    course.objectCount = course.tileCount = 0;
    makerEd.opCount = makerEd.opTop = 0;
    bool sizes = true;
    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        MakerBrush b = {};
        b.def = b.piece = -1;
        b.tile.r = (float)cases[i][0];
        b.tile.t = (float)cases[i][1];
        b.tile.group = 2;
        makerEd.recent[0] = b;
        makerEd.recentCount = 1;
        makerEd.palette[0] = MakerPaletteItem{2, 0};
        makerEd.paletteCount = 1;
        makerEd.grid = 32;
        edPickPalette(0);
        sizes &= makerEd.grid == cases[i][2];
    }
    check(sizes, "Brush selection uses the shorter side: 16x32/64x16->16, 4x32->4, 64x64->32, with midpoint sizes rounded upward");
    bool realPieces = false;
    for (int i = 0; i < makerPieceCount; i++)
        if (makerPieces[i].category == PIECE_BLOCK && makerPieces[i].w == 16 && makerPieces[i].h == 16) {
            makerEd.brush.trim = 0;
            edPieceBrush(i);
            realPieces = makerEd.grid == 16;
            break;
        }
    check(realPieces, "Selecting an actual 16x16 catalog block switches the toolbar grid to 16");

    MakerBrush &brush = makerEd.brush;
    brush = MakerBrush{};
    brush.tile.r = 8;
    brush.tile.t = 32;
    brush.tile.group = 2;
    brush.tile.collide = COLLIDE_SOLID;
    edCycleBrushTrim(1);
    check(makerEd.grid == 4, "Selecting a half of an 8x32 brick automatically chooses grid 4");
    edCycleBrushTrim(-1);
    check(makerEd.grid == 8, "Returning to the whole 8x32 brick restores grid 8");
    bool cycle = true;
    const int steps[] = {16, 8, 4, 2, 1, 32};
    makerEd.grid = 32;
    for (int i = 0; i < 6; i++) {
        edCommand(CMD_GRID, 0);
        cycle &= makerEd.grid == steps[i];
    }
    check(cycle, "Grid button cycles through 32/16/8/4/2/1 and back to 32");

    brush.tile.r = 4;
    brush.tile.t = 32;
    edAutoBrushGrid();
    edBeginGroup();
    edPaintTile(18, 144);
    edPaintTile(22, 144);
    check(course.tileCount == 2 && course.tiles[0].r == course.tiles[1].l && makerEd.grid == 4,
          "Consecutive thin bricks paint into adjacent four-pixel cells using the automatically selected grid");
    makerEd.grid = 2;
    edPaintTile(26, 144);
    check(makerEd.grid == 2, "Manual grid overrides remain active while painting the same brush");
    makerEd.grid = 32;
    edEyedropper(18, 144);
    check(makerEd.grid == 4, "Eyedropper picks the existing thin brick and its matching four-pixel grid");
}

void makerControlChecks() {
    makerBuildCatalog();
    bool themes = true;
    for (int theme = 1; theme <= 5; theme++) {
        makerEd.world = 0;
        makerEd.scroll = 20;
        edOpen(MAKER_SLOTS - 1, true, theme);
        themes &= makerEd.world == theme && makerEd.scroll == 0 &&
                  makerEd.level.head.theme == theme;
    }
    check(themes, "Every new-course theme opens its matching world palette instead of All or an old scroll position");
    MakerLevel &course = makerEd.level;
    course.objectCount = course.tileCount = 0;
    makerEd.opCount = makerEd.opTop = 0;
    makerEd.entityCost = edEntityCost();
    edClearSelection();
    makerEd.grid = 32;
    int sw = (int)(makerDefFor(MAKER_CLASS_SWITCH) - makerObjectDefs);
    edDefBrush(sw);
    bool snapped = true;
    for (int row = 0; row < 4; row++)
        for (int col = 0; col < 4; col++) {
            float x = 112 + col * 32.0f, y = 112 + row * 32.0f;
            Vec preview = edObjectBrushCenter(x, y);
            edBeginGroup();
            bool placed = edPlaceObject(x, y);
            const MakerObject &o = course.objects[course.objectCount - 1];
            snapped &= placed && preview.x == x && preview.y == y &&
                       o.x == x && o.y == y && o.w == 32 && o.h == 48;
        }
    check(snapped, "Switch placement and ghost share the 32px solid-core grid across four rows and columns");

    int trampoline = (int)(makerDefFor(MAKER_CLASS_TRAMPOLINE) - makerObjectDefs);
    edDefBrush(trampoline);
    bool jellyGrid = makerEd.grid == 32;
    for (int row = 0; row < 3; row++) {
        const float x = 384, y = 112 + row * 32.0f;
        const Vec ghost = edObjectBrushCenter(x, y);
        const int index = course.objectCount;
        edBeginGroup();
        if (!edPlaceObject(x, y)) {
            jellyGrid = false;
            continue;
        }
        const MakerObject &jelly = course.objects[index];
        jellyGrid &= ghost.x == x && ghost.y == y && jelly.x == ghost.x && jelly.y == ghost.y &&
                     jelly.w == 64 && jelly.h == 48 &&
                     edObjectRect(jelly).b + 8 == edSnapCoord(y, 32);
    }
    check(jellyGrid, "Trampoline ghosts and placements align their collision footprint with the 32px brick rows");

    makerEd.grid = 16;
    const int jellyIndex = course.objectCount;
    edFillRect(Rect{448, 208, 576, 240});
    const MakerObject &wideJelly = course.objects[jellyIndex];
    check(course.objectCount == jellyIndex + 1 && wideJelly.klass == MAKER_CLASS_TRAMPOLINE &&
              wideJelly.y == 224 && wideJelly.w == 128 && wideJelly.h == 48,
          "Shift-fill aligns a wider trampoline to the selected row on a manual grid");

    edOpen(MAKER_SLOTS - 1, true, 1);
    course.objectCount = course.tileCount = 0;
    makerEd.entityCost = edEntityCost();
    int block = (int)(makerDefFor(11234016302369745107ULL) - makerObjectDefs);
    edDefBrush(block);
    edFillRect(Rect{96, 160, 288, 224});
    check(course.objectCount == 12, "Shift-fill places all twelve fixed touch blocks in a six by two rectangle");
    edFillRect(Rect{96, 160, 288, 224});
    check(course.objectCount == 12, "Repeating the same Shift-fill does not duplicate existing objects");
    edUndo();
    check(course.objectCount == 0, "One undo removes the complete object rectangle as one edit");
    edRedo();
    check(course.objectCount == 12, "One redo restores the complete object rectangle");

    makerEd.buttons.clear();
    makerEd.tool = TOOL_SELECT;
    makerEd.zoom = 1;
    makerEd.camX = makerEd.camY = 0;
    makerEd.paletteH = 60;
    makerEd.toolbarH = 22;
    makerEd.propObject = -1;
    edClearSelection();
    BYTE prior[256], modifiers[256];
    GetKeyboardState(prior);
    memset(modifiers, 0, sizeof(modifiers));
    modifiers[VK_SHIFT] = 0x80;
    SetKeyboardState(modifiers); // This test thread's queue only; no user-window input.
    bool selection = mkKeyDown(VK_SHIFT);
    makerEd.lastClickTime = makerEd.age;
    for (int i = 0; i < 3; i++) {
        float x = edScreenX(course.objects[i].x), y = edScreenY(course.objects[i].y);
        // Deliberately trigger the former double-click path with Shift held.
        makerEd.lastClickX = x;
        makerEd.lastClickY = y;
        edMouseDown(x, y, 0);
        edMouseUp(x, y, 0);
        selection &= makerEd.selObjects == i + 1;
    }
    SetKeyboardState(prior);
    edSelectRect(Rect{96, 160, 288, 224}, true);
    check(selection && makerEd.selObjects == 12,
          "Shift-click including rapid clicks and additive box selection retain all earlier objects");
    edCopySelection();
    check(makerEd.clipObjectCount == 12, "Copy includes the whole selected object rectangle");
    edDefBrush((int)(makerDefFor(667806108659ULL) - makerObjectDefs));
    edFillRect(Rect{320, 96, 512, 224});
    check(course.objectCount == 13 && course.objects[12].w == 192 && course.objects[12].h == 128,
          "Shift-fill still creates one sized water area rather than repeated water objects");
}


void makerCheckpointTypeChecks() {
    const float dt = 1 / 120.0f;
    edOpen(MAKER_SLOTS - 1, true, 1);
    MakerLevel &course = makerEd.level;
    course.tileCount = course.objectCount = 0;
    course.head.width = 896;
    course.head.height = 384;
    course.head.startX = 48;
    course.head.startY = 320;
    MakerObject lamp = {};
    lamp.klass = MAKER_CLASS_CHECKPOINT;
    lamp.x = 304;
    lamp.y = 176;
    const MakerObjectDef &def = *makerDefFor(lamp.klass);
    makerDefaultSize(def, &lamp.w, &lamp.h);
    const int type = makerParamByKey(def, "maker-line"), angle = makerParamByKey(def, "maker-angle");
    edAddObject(lamp);
    edSelectSingleObject(0);
    bool defaults = makerParam(lamp, def, type) == 0 && makerEffectiveAngle(lamp, def) == 0;
    edCommand(CMD_PROP_INC, angle);
    Rect rotated = edObjectRect(course.objects[0]);
    bool lampRotates = rotated.r - rotated.l == lamp.h && rotated.t - rotated.b == lamp.w;
    makerStartRun(course, MAKER_SLOTS - 1, true, false, Vec{0, 0});
    for (int i = 0; i < entityCount; i++)
        if (entities[i].kind == CHECKPOINT)
            lampRotates &= entities[i].source->visible && entities[i].state.angle == 90 &&
                           absf(bodies[i]->GetAngle() - 1.5707963f) < .001f;
    bool saved = true, triggered = true, remainedSaved = true, audio = true;
    for (int turn = 0; turn < 4; turn++) {
        course.objects[0] = lamp;
        makerEd.propObject = 0;
        edCommand(CMD_PROP_INC, type);
        for (int step = 0; step < turn; step++)
            edCommand(CMD_PROP_INC, angle);
        const MakerObject &marker = course.objects[0];
        const Rect bounds = edObjectRect(marker);
        const bool horizontal = turn % 2 != 0;
        saved &= makerHiddenCheckpoint(marker, def) && makerEffectiveAngle(marker, def) == turn * 90 &&
                 bounds.r - bounds.l == 32 && bounds.t - bounds.b == 32;
        makerStartRun(course, MAKER_SLOTS - 1, true, false, Vec{0, 0});
        int point = -1;
        for (int i = 0; i < entityCount; i++)
            if (entities[i].kind == CHECKPOINT)
                point = i;
        if (point < 0 || !bodies[point]) {
            triggered = false;
            continue;
        }
        Entity &sensor = entities[point];
        State &bean = entities[playerIndex].state;
        saved &= !sensor.source->visible && bodies[point]->GetFixtureList()->IsSensor() &&
                 (horizontal ? sensor.hit.r - sensor.hit.l == 896 : sensor.hit.t - sensor.hit.b == 384);
        Vec crossing = horizontal ? v(800, lamp.y) : v(lamp.x, 365);
        bean.x = crossing.x;
        bean.y = crossing.y;
        bean.vx = bean.vy = 0;
        restorePhysics();
        const bool oldSound = soundEnabled;
        soundEnabled = true;
        const unsigned before = voiceSerial;
        coins = 3;
        tick(dt, false, false);
        audio &= voiceSerial > before;
        soundEnabled = oldSound;
        tick(dt, false, false);
        triggered &= sensor.state.hp == 2 && checkpoint.coins == 3 &&
                     absf(checkpoint.state[playerIndex].x - crossing.x) < 1 &&
                     absf(checkpoint.state[playerIndex].y - crossing.y) < 1;
        coins = 5;
        tick(dt, false, false);
        remainedSaved &= sensor.state.hp == 2 && checkpoint.coins == 3;
    }
    check(defaults && lampRotates, "The default checkpoint is a visible lamp and rotating it turns both its bounds and sensor");
    check(saved, "All four hidden checkpoint angles create one sensor across the course and a one-tile editor marker");
    check(triggered && audio, "Crossing each invisible checkpoint strip saves at the touching position and plays the save sound");
    check(remainedSaved, "Staying in an invisible checkpoint strip does not keep rearming or saving");
    makerRun = {};
    makerPlayLevel = 0;
}

void makerWizardCheckpointReturnChecks() {
    const float dt = 1 / 120.0f;
    edOpen(MAKER_SLOTS - 2, true, 1);
    MakerLevel &course = makerEd.level;
    course.tileCount = course.objectCount = 0;
    course.head.startX = 48;
    course.head.startY = 240;
    const u64 classesToPlace[] = {MAKER_CLASS_CHECKPOINT, MAKER_CLASS_MALMAGOZ,
                                  MAKER_CLASS_MALMAGOZ_BULLET, MAKER_CLASS_BLUE_BEETLE};
    for (int i = 0; i < 4; i++) {
        MakerObject item = {};
        item.klass = classesToPlace[i];
        item.x = 176 + i * 160.0f;
        item.y = 192;
        const MakerObjectDef &def = *makerDefFor(item.klass);
        makerDefaultSize(def, &item.w, &item.h);
        edAddObject(item);
    }
    makerStartRun(course, MAKER_SLOTS - 2, true, false, Vec{0, 0});
    int wizard = -1, launcher = -1, summon = -1, placed = -1, point = -1;
    for (int i = 0; i < entityCount; i++) {
        Entity &e = entities[i];
        if (e.kind == CHECKPOINT)
            point = i;
        if (e.kind == MAKER_WIZARD)
            wizard = i;
        if (e.kind == MAKER_WIZARD_LAUNCHER)
            launcher = i;
        if (e.makerSummonGroup == WIZARD_SUMMON_BEETLES)
            summon = i;
        else if (!e.makerSummonGroup && e.source->klass == MAKER_CLASS_BLUE_BEETLE)
            placed = i;
    }
    bool loaded = wizard >= 0 && launcher >= 0 && summon >= 0 && placed >= 0 && point >= 0;
    bool savedWithAttacks = false, keyedReturn = false, deathReturn = false, buttonReturn = false;
    if (loaded) {
        Entity &boss = entities[wizard];
        Vec shotOrigin = v(600, 192), aim = v(1, 0);
        placeWizardSummon(summon, v(624, 192));
        launchMakerWizardBullet(boss, shotOrigin, aim, 180, 8);
        launchMakerWizardBullet(entities[launcher], shotOrigin, aim, 180, 8);
        State &bean = entities[playerIndex].state;
        bean.x = entities[point].state.x;
        bean.y = entities[point].state.y;
        bean.vx = bean.vy = 0;
        restorePhysics();
        tick(dt, false, false);
        tick(dt, false, false);
        savedWithAttacks = checkpoint.state[point].hp == 2 && !checkpoint.state[summon].gone &&
                           !entities[summon].state.gone && checkpoint.bullets[0].life > 0 &&
                           bullets[0].life > 0;
        auto returned = [&]() {
            int ticks = 0;
            while (respawnBusy(respawnTransition) && ticks++ < 420)
                tick(dt, false, false);
            return ticks > 0 && ticks < 420 && entities[summon].state.gone &&
                   (!bodies[summon] || !bodies[summon]->IsActive()) &&
                   !entities[placed].state.gone && bullets[0].life <= 0 && !shotBodies[0] &&
                   bullets[1].life > 0 && bullets[1].state.active == launcher + 1;
        };
        keyPressed('S');
        keyedReturn = returned();
        restoreCheckpoint(); // Opening a saved course retains the snapshot.
        die();
        deathReturn = returned();
        restoreCheckpoint();
        openPause();
        tickInterface(pauseTransitionNativeSeconds);
        for (int i = 0; i < hudScene.level.objectCount; i++)
            if (hudScene.nodes[i].object->has("PauseRestartBehaviour")) {
                activate(hudScene, i);
                buttonReturn = returned();
                break;
            }
    }
    check(loaded && savedWithAttacks, "Passing a Maker checkpoint saves while the Wizard's summoned enemy and shots remain active");
    check(keyedReturn && deathReturn && buttonReturn,
          "Checkpoint button, shortcut and death clear only the Maker Wizard's own summoned enemies and shots");
    makerRun = {};
    makerPlayLevel = 0;
}

void makerPotionFormChecks() {
    edOpen(MAKER_SLOTS - 1, true, 1);
    MakerLevel &course = makerEd.level;
    MakerTile ground = course.tiles[0];
    ground.l = 0;
    ground.r = 512;
    ground.b = 64;
    ground.t = 96;
    course.tiles[0] = ground;
    course.tileCount = 1;
    course.objectCount = 0;
    course.head.startX = 48;
    course.head.startY = 300;
    const MakerObjectDef *d = makerDefFor(MAKER_CLASS_POTION);
    check(d && makerParamUsable(*d, 0) && d->params[0].max == POTION_MARIA,
          "Potion options expose Emilio, Bean and Maria as transformation targets");
    MakerObject potion = {};
    potion.klass = MAKER_CLASS_POTION;
    potion.w = 32;
    potion.h = 40;
    potion.y = 192;
    // Reverse spatial order to catch checkpoint code incorrectly choosing the last array entry.
    for (int i = 0; i < 3; i++) {
        potion.x = 160 + i * 96.0f;
        potion.setMask = i == 0 ? 0 : 1;
        potion.param[0] = (float)i;
        edBeginGroup();
        edAddObject(potion);
    }
    edSelectSingleObject(1);
    edCommand(CMD_PROP_DEC, 0);
    edCommand(CMD_PROP_INC, 0);
    edSelectSingleObject(2);
    edCommand(CMD_PROP_DEC, 0);
    edCommand(CMD_PROP_INC, 0);
    check(makerParam(course.objects[1], *d, 0) == POTION_BEAN &&
              makerParam(course.objects[2], *d, 0) == POTION_MARIA,
          "Bean and Maria are selectable through the real potion property-panel commands");
    bool saved = makerSaveLevel(MAKER_SLOTS - 1, course);
    MakerLevel loaded = {};
    makerAllocate(loaded);
    saved &= makerLoadLevel(MAKER_SLOTS - 1, loaded) &&
             makerParam(loaded.objects[1], *d, 0) == POTION_BEAN &&
             makerParam(loaded.objects[2], *d, 0) == POTION_MARIA;
    check(saved, "Bean and Maria potions survive course save and reload without a format migration");
    makerStartRun(loaded, MAKER_SLOTS - 1, true, false, Vec{0, 0});
    readyTimer = transitionTime = 0;
    int bottles[3], count = 0;
    for (int i = 0; i < entityCount; i++)
        if (entities[i].kind == POTION && count < 3)
            bottles[count++] = i;
    check(count == 3, "All three potion targets bake into independently collectible bottle sensors");
    bool forms = count == 3, checkpointForms = count == 3, disk = count == 3, bounce = false;
    float walkDistance[2] = {};
    const int route[] = {2, 1, 0};
    for (int step = 0; step < count; step++) {
        Entity &bottle = entities[bottles[route[step]]];
        State &bean = entities[playerIndex].state;
        bean.x = bottle.state.x;
        bean.y = bottle.state.y;
        bean.vx = bean.vy = 0;
        deathTimer = 0;
        restorePhysics();
        tick(1 / 120.0f, false, false);
        bool walk = step != 1, maria = step == 0;
        forms &= bottle.state.gone && !bodies[bottles[route[step]]]->IsActive() &&
                 playerWalkMode == walk && playerIsMaria == maria;
        for (b2Fixture *f = bodies[playerIndex]->GetFixtureList(); f; f = f->GetNext())
            if (!f->IsSensor())
                forms &= f->GetFilterData().categoryBits == (walk ? 4 : 2);
        captureCheckpoint(false);
        playerWalkMode = !walk;
        playerIsMaria = !maria;
        restoreCheckpoint();
        checkpointForms &= playerWalkMode == walk && playerIsMaria == maria;
        if (step < 2) {
            const char *path = "test-output/maker-potion-checkpoint.dat";
            bool read = atomicWrite(path, &checkpoint, sizeof(checkpoint)) && readCheckpoint(path);
            if (read) {
                playerWalkMode = !walk;
                playerIsMaria = !maria;
                restoreCheckpoint();
                read &= playerWalkMode == walk && playerIsMaria == maria && checkpoint.version == 28;
            }
            disk &= read;
        }
        if (walk) {
            bean.x = 96;
            bean.y = 106;
            bean.vx = bean.vy = 0;
            restorePhysics();
            const int before = jumps;
            for (int frame = 0; frame < 24; frame++)
                tick(1 / 120.0f, false, true);
            walkDistance[maria ? 1 : 0] = bean.x - 96;
            forms &= jumps == before;
        } else {
            bean.x = 128;
            bean.y = 140;
            bean.vx = bean.vy = 0;
            restorePhysics();
            int before = jumps;
            for (int frame = 0; frame < 120; frame++)
                tick(1 / 120.0f, false, false);
            bounce = jumps > before && !playerWalkMode;
        }
    }
    check(forms, "Real bottle contacts select Maria, Bean and Emilio, with unchanged walking collisions");
    check(absf(walkDistance[0] - walkDistance[1]) < .01f && walkDistance[0] > 4,
          "Maria and Emilio travel the same distance under identical walking inputs");
    check(checkpointForms, "Checkpoints restore the latest collected potion target rather than object-array order");
    check(disk, "Disk checkpoints retain Maria or Bean with the existing version28 snapshot format");
    check(bounce, "Returning from Maria to Bean restores automatic jumps on actual terrain contact");
    check(!*makerClass(MAKER_CLASS_POTION)->props.get("maker-potion-form"),
          "Custom potion targets leave the original campaign potion unchanged");
    makerRun = MakerRunState{};
    makerPlayLevel = 0;
    mkFree(loaded.tiles);
    mkFree(loaded.objects);
}
