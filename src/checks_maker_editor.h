#pragma once

// Exercise the editor and custom-course runtime using only the isolated test save directory.
u32 makerEditorIconPixels(int def, float age, int *visible = 0) {
    glViewport(0, 0, 128, 128);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 128, 0, 128, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glClearColor(.04f, .06f, .09f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    makerEd.age = age;
    edDrawDefIcon(def, Rect{8, 8, 120, 120}, age);
    static u8 pixels[128 * 128 * 4];
    glReadPixels(0, 0, 128, 128, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    int count = 0;
    for (int i = 0; i < 128 * 128; i++)
        count += pixels[i * 4] != pixels[0] || pixels[i * 4 + 1] != pixels[1] ||
                 pixels[i * 4 + 2] != pixels[2];
    if (visible)
        *visible = count;
    return hashBytes(pixels, sizeof(pixels));
}

void makerNewCourseBrushChecks() {
    bool matching = true;
    for (int theme = 1; theme <= 5; theme++) {
        makerEd.brush.trim = 2;
        bool opened = edOpen(MAKER_SLOTS - 1, true, theme);
        const MakerBrush &brush = makerEd.brush;
        const MakerLevel &level = makerEd.level;
        matching &= opened && !brush.object && brush.trim == 0 && brush.tile.group == theme &&
                    makerEd.tab == TAB_BLOCKS && level.tileCount > 0 &&
                    brush.tile.texture == level.tiles[0].texture &&
                    makerSameUv(brush.tile.uv, level.tiles[0].uv);
    }
    check(matching, "New courses start with the whole first brick of each theme and match the starting floor");
}

void makerWizardChecks() {
    lstrcpyA(saveRoot, "test-output/maker-wizard-saves");
    CreateDirectoryA(saveRoot, 0);
    soundEnabled = musicEnabled = false;
    resizeWindow(640, 360);
    makerBuildCatalog();
    makerNewCourseBrushChecks();
    edOpen(MAKER_SLOTS - 1, true, 5);
    MakerLevel &level = makerEd.level;
    level.tileCount = level.objectCount = 0;
    level.head.width = 1280;
    level.head.height = 640;
    level.head.startX = 384;
    level.head.startY = 190;

    const MakerObjectDef *bossDef = makerDefFor(MAKER_CLASS_MALMAGOZ);
    const MakerObjectDef *shotDef = makerDefFor(MAKER_CLASS_MALMAGOZ_BULLET);
    check(bossDef && shotDef && bossDef->category == OBJ_ENEMY && shotDef->category == OBJ_ENEMY &&
              eq(shotDef->name, "Final Boss - Bullet"),
          "The Enemies palette exposes Malmagoz and the authored Final Boss - Bullet name");
    if (!bossDef || !shotDef)
        return;
    int iconPixels = 0;
    makerEditorIconPixels((int)(bossDef - makerObjectDefs), 0, &iconPixels);
    int bossPixels = iconPixels;
    makerEditorIconPixels((int)(shotDef - makerObjectDefs), 0, &iconPixels);
    check(bossPixels > 0 && iconPixels > 0 && glGetError() == GL_NO_ERROR,
          "Both enemy entries draw their original artwork in the palette");

    MakerObject boss = {}, bullet = {};
    boss.klass = MAKER_CLASS_MALMAGOZ;
    boss.w = 128;
    boss.h = 160;
    boss.x = 400;
    boss.y = 192;
    const int fire = makerParamByKey(*bossDef, "maker-fire");
    const int invincible = makerParamByKey(*bossDef, "maker-invincible");
    const int mirror = makerParamByKey(*bossDef, "maker-mirror");
    const int summon = makerParamByKey(*bossDef, "maker-summon");
    const int summonGroup = makerParamByKey(*bossDef, "maker-summon-group");
    check(makerParam(boss, *bossDef, fire) == 1 && makerParam(boss, *bossDef, summon) == 1 &&
              makerParam(boss, *bossDef, summonGroup) == WIZARD_SUMMON_RANDOM,
          "Maker Malmagoz defaults to shots and random enemy groups");
    boss.setMask = 1u << fire;
    boss.param[fire] = 0;
    edBeginGroup();
    edAddObject(boss);
    boss.x = 208;
    boss.setMask |= (1u << mirror) | (1u << invincible);
    boss.param[mirror] = boss.param[invincible] = 1;
    edAddObject(boss);

    bullet.klass = MAKER_CLASS_MALMAGOZ_BULLET;
    bullet.w = bullet.h = 32;
    bullet.x = 832;
    bullet.y = 194;
    const char *keys[] = {"maker-range-x", "maker-range-y", "maker-angle",
                          "maker-mirror", "speed", "maker-travel"};
    const float values[] = {64, 48, 30, 1, 200, 96};
    for (int i = 0; i < 6; i++) {
        int param = makerParamByKey(*shotDef, keys[i]);
        bullet.setMask |= 1u << param;
        bullet.param[param] = values[i];
    }
    edAddObject(bullet);

    // Write the previous on-disk layout with two bosses and a launcher to check object strides.
    MakerHeader header = level.head;
    header.version = 2;
    header.tileCount = 0;
    header.objectCount = level.objectCount;
    const u32 legacySize = sizeof(header) + 3 * MAKER_V2_OBJECT_BYTES + sizeof(u32);
    u8 legacy[legacySize];
    memcpy(legacy, &header, sizeof(header));
    for (int i = 0; i < 3; i++)
        memcpy(legacy + sizeof(header) + i * MAKER_V2_OBJECT_BYTES, level.objects + i,
               MAKER_V2_OBJECT_BYTES);
    const u32 checksum = hashBytes(legacy, legacySize - sizeof(u32));
    memcpy(legacy + legacySize - sizeof(u32), &checksum, sizeof(checksum));
    char path[MAX_PATH];
    makerCoursePath(makerEd.slot, path);
    bool migrated = atomicWrite(path, legacy, legacySize) && makerLoadLevel(makerEd.slot, level);
    check(migrated && level.objectCount == 3 && level.objects[0].klass == boss.klass &&
              makerParam(level.objects[0], *bossDef, summonGroup) == WIZARD_SUMMON_RANDOM &&
              makerParam(level.objects[1], *bossDef, mirror) == 1 &&
              level.objects[2].klass == bullet.klass && level.objects[2].setMask == bullet.setMask,
          "Old Maker courses keep their object data and inherit random summoning");
    if (!migrated)
        return;

    level.objects[0].setMask |= 1u << summonGroup;
    level.objects[0].param[summonGroup] = WIZARD_SUMMON_FROGS;
    bool saved = makerSaveLevel(makerEd.slot, level) && makerLoadLevel(makerEd.slot, level);
    check(saved && level.objectCount == 3 && level.objects[2].setMask == bullet.setMask &&
              memcmp(level.objects[2].param, bullet.param, sizeof(bullet.param)) == 0 &&
              makerParam(level.objects[0], *bossDef, summonGroup) == WIZARD_SUMMON_FROGS,
          "The selected summon group and the launcher properties round-trip through the course file");
    if (!saved || level.objectCount != 3)
        return;

    makerStartTest(false);
    int right = -1, left = -1, launcher = -1;
    for (int i = 0; i < entityCount; i++) {
        const Entity &e = entities[i];
        if (e.kind == MAKER_WIZARD) {
            if (e.source->behavior("FinalBossBehaviour")->flag("maker-mirror"))
                left = i;
            else
                right = i;
        }
        if (e.kind == MAKER_WIZARD_LAUNCHER)
            launcher = i;
    }
    check(screen == PLAY && right >= 0 && left >= 0 && launcher >= 0 &&
              bodies[right] && bodies[left] && !bodies[launcher] && !wizardMotion.initialized,
          "Test play builds two independent bosses and a non-solid launcher outside the campaign encounter");
    if (right < 0 || left < 0 || launcher < 0 || !bodies[right] || !bodies[left])
        return;

    const float dt = 1 / 120.0f;
    Entity &r = entities[right], &l = entities[left], &source = entities[launcher];
    camX = camY = 0;
    const Props &rightSummons = *r.source->behavior("FinalBossBehaviour");
    const Props &leftSummons = *l.source->behavior("FinalBossBehaviour");
    int fixedPool = 0, randomPool = 0;
    bool fixedMatches = makerWizardSummonGroup(rightSummons) == WIZARD_SUMMON_FROGS;
    for (int i = 0; i < entityCount; i++) {
        const Entity &enemy = entities[i];
        if (enemy.parent == right) {
            fixedPool++;
            fixedMatches &= enemy.makerSummonGroup == WIZARD_SUMMON_FROGS;
        } else if (enemy.parent == left)
            randomPool++;
    }
    prepareMakerWizardSummon(r, rightSummons, false);
    fixedMatches &= r.makerWizardVisual.summonCount == WIZARD_SUMMON_GROUP_SIZE;
    r.makerWizardVisual.summonCount = 0;
    check(fixedMatches && fixedPool == WIZARD_SUMMON_GROUP_SIZE &&
              randomPool == WIZARD_SUMMON_SPIKES * WIZARD_SUMMON_GROUP_SIZE &&
              makerObjectEntities(level.objects[0], *bossDef) == fixedPool + 1 &&
              makerObjectEntities(level.objects[1], *bossDef) == randomPool + 1,
          "Fixed summons have one group, and random summons budget for all nine");

    bool oneGroup = true;
    u32 seen = 0;
    seedSourceRandom(5489);
    for (int attempt = 0; attempt < 90; attempt++) {
        prepareMakerWizardSummon(l, leftSummons, true);
        const MakerWizardVisual &wave = l.makerWizardVisual;
        oneGroup &= wave.summonCount == WIZARD_SUMMON_GROUP_SIZE;
        if (!wave.summonCount)
            break;
        int group = entities[wave.summonMembers[0]].makerSummonGroup;
        seen |= 1u << group;
        for (int member = 0; member < wave.summonCount; member++) {
            const Entity &enemy = entities[wave.summonMembers[member]];
            oneGroup &= enemy.parent == left && enemy.state.gone && enemy.makerSummonGroup == group &&
                        enemy.source->klass == wizardSummonClass(leftSummons, group);
            if (member > 0)
                oneGroup &= wave.summonPoints[member].x < wave.summonPoints[member - 1].x;
        }
    }
    l.makerWizardVisual.summonCount = 0;
    check(oneGroup && seen == ((1u << (WIZARD_SUMMON_SPIKES + 1)) - 2),
          "Random waves can select all nine original groups, with one group per mirrored wave");

    updateMakerWizard(r, dt);
    updateMakerWizard(l, dt);
    bool approached = r.state.x > r.originX && r.state.x < viewW - 64 &&
                      l.state.x < l.originX && l.state.x > 64;
    for (int i = 0; i < 600; i++)
        updateMakerWizard(l, dt);
    camX = current.size.x - viewW;
    for (int i = 0; i < 900; i++)
        updateMakerWizard(r, dt);
    camX = (current.size.x - viewW) * .5f;
    for (int i = 0; i < 20; i++) {
        updateMakerWizard(r, dt);
        updateMakerWizard(l, dt);
    }
    check(approached && absf(l.state.x - 64) < .02f &&
              absf(r.state.x + 64 - current.size.x) < .02f,
          "Both bosses ease to the chosen edge and stay at the map edge when the camera moves away");

    State &bean = entities[playerIndex].state;
    bean.x = source.state.x - 65;
    bean.y = source.state.y;
    updateMakerWizardLauncher(source, dt);
    bool outsideX = source.state.active == 1;
    bean.x = source.state.x + 12;
    bean.y = source.state.y + 49;
    updateMakerWizardLauncher(source, dt);
    bool outsideY = source.state.active == 1;
    bean.y = source.state.y + 40;
    updateMakerWizardLauncher(source, dt);
    int shot = -1;
    for (int i = 0; i < MAX_PROJECTILES; i++)
        if (shotFlyingNative(bullets[i]) && bullets[i].state.active == launcher + 1)
            shot = i;
    check(outsideX && outsideY && shot >= 0 && source.state.active == 0 &&
              classes[bullets[shot].klass].id == MAKER_CLASS_MALMAGOZ_BULLET &&
              absf(bullets[shot].state.vx + 173.205f) < .1f &&
              absf(bullets[shot].state.vy - 100) < .1f,
          "The standalone shot fires once inside both trigger axes with the mirrored angle and configured speed");
    if (shot >= 0) {
        clearEffects();
        const Props &bossFx = *r.source->behavior("FinalBossBehaviour");
        const Vec point = v(bullets[shot].state.x, bullets[shot].state.y);
        bullets[shot].state.timer = .5f;
        projectilePostStep();
        check(bullets[shot].life <= 0 &&
                  wizardDismissSmokeAt(idnum(bossFx.get("spawn-effect")), point, source.layer, true),
              "The standalone shot leaves mirrored white smoke at its configured travel limit");
    }

    Props &sourceSettings = *makerBehaviorProps(*source.source, "FinalBossBulletBehaviour");
    makerSetInt(sourceSettings, "maker-repeat", 1, levelArena);
    makerSetInt(sourceSettings, "maker-aim", 1, levelArena);
    makerSetInt(sourceSettings, "maker-mirror", 0, levelArena);
    makerSetNumber(sourceSettings, "maker-interval", .2f, levelArena);
    source.state.active = 1;
    bean.x = source.state.x - 24;
    bean.y = source.state.y;
    for (int i = 0; i < 61; i++)
        updateMakerWizardLauncher(source, dt);
    int aimedShots = 0;
    for (int i = 0; i < MAX_PROJECTILES; i++)
        if (shotFlyingNative(bullets[i]) && bullets[i].state.active == launcher + 1 &&
            absf(bullets[i].state.vx + 200) < .1f && absf(bullets[i].state.vy) < .1f) {
            aimedShots++;
            bullets[i].life = 0;
        }
    check(aimedShots >= 3, "The launcher can repeatedly aim at Bean with the configured interval");

    auto stomp = [&](Entity &e) {
        bean.x = e.state.x + (e.hit.l + e.hit.r) * .5f;
        bean.y = e.state.y + e.hit.t - entities[playerIndex].hit.b + 3;
        bean.vx = 0;
        bean.vy = -240;
        for (int i = 0; i < 8 && e.state.active != 2; i++)
            simulateBodies(dt);
        return e.state.active == 2;
    };
    bool hitInvincible = stomp(l);
    updateMakerWizard(l, dt);
    check(hitInvincible && l.state.hp == 1 && l.state.active == 1 && pinballPendingNative.pending &&
              pinballPendingNative.normal.x > 0,
          "A real head stomp on the mirrored invincible boss bounces Bean away without damage");
    bool hitVulnerable = stomp(r);
    updateMakerWizard(r, dt);
    bool died = r.state.active == 4 && !wizardInputLocked() && pinballPendingNative.pending;
    tick(dt, true, false);
    check(hitVulnerable && died && !bodies[right]->IsActive() && !wizardInputLocked(),
          "A real head stomp defeats the vulnerable boss and disables its body without locking movement");
    for (int i = 0; i < 85; i++)
        updateMakerWizard(r, dt);
    check(r.state.gone && !l.state.gone && screen == PLAY,
          "The death presentation finishes independently and leaves the custom course in play");

    Props &attack = *makerBehaviorProps(*l.source, "FinalBossBehaviour");
    makerSetNumber(attack, "maker-interval", 1, levelArena);
    makerSetNumber(attack, "maker-summon-interval", 2, levelArena);
    makerSetInt(attack, "maker-summon-group", WIZARD_SUMMON_BEETLES, levelArena);
    bool independent = true, mirrored = true;
    for (int mode = 0; mode < 4; mode++) {
        camX = camY = 0;
        for (int i = 0; i < entityCount; i++)
            if (entities[i].parent == left)
                entities[i].state = initialState[i];
        memset(bullets, 0, sizeof(bullets));
        l.state = initialState[left];
        l.state.x = 64;
        l.state.timer = 1.2f;
        l.makerWizardVisual = {};
        bean.x = 220;
        bean.y = 160;
        makerSetInt(attack, "maker-fire", mode & 1, levelArena);
        makerSetInt(attack, "maker-summon", (mode >> 1) & 1, levelArena);
        updateMakerWizard(l, .1f);
        independent &= (l.makerWizardVisual.summonCount != 0) == ((mode & 2) != 0);
        updateMakerWizard(l, .21f);
        updateMakerWizard(l, .5f);
        int shots = 0, summons = 0;
        for (int i = 0; i < MAX_PROJECTILES; i++)
            if (bullets[i].life > 0 && bullets[i].state.active == left + 1) {
                shots++;
                mirrored &= makerProjectileMirrored(bullets[i]) && bullets[i].state.vx > 0;
            }
        for (int i = 0; i < entityCount; i++)
            if (entities[i].parent == left && !entities[i].state.gone) {
                summons++;
                mirrored &= entities[i].walkRight && entities[i].state.x > l.state.x;
            }
        independent &= shots == ((mode & 1) != 0) &&
                       summons == ((mode & 2) ? WIZARD_SUMMON_GROUP_SIZE : 0);
        independent &= (l.makerWizardVisual.shotHand != 0) == ((mode & 1) != 0);
    }
    check(independent, "Malmagoz supports all four combinations of shooting and summoning");
    check(mirrored, "Mirrored bosses shoot inward and summon enemies facing into the course");

    bool facing = true;
    for (int side = 0; side < 2; ++side) {
        Bullet shot = {};
        shot.state.active = (side ? left : right) + 1;
        for (int direction = -1; direction <= 1; ++direction) {
            Vec aim = wizardHandAim(v(160, 160), v(160 + direction * 96.0f, 80));
            shot.state.vx = aim.x * 180;
            shot.state.vy = aim.y * 180;
            facing &= makerProjectileMirrored(shot) == (direction ? direction > 0 : side != 0);
        }
    }
    check(facing, "Maker Wizard shots face their flight direction on either side and retain vertical facing");

    makerSetInt(attack, "maker-fire", 0, levelArena);
    makerSetInt(attack, "maker-summon-group", WIZARD_SUMMON_SPIKES, levelArena);
    l.state.timer = 3.2f;
    updateMakerWizard(l, .1f);
    updateMakerWizard(l, .71f);
    int liveSpikes = 0;
    for (int i = 0; i < entityCount; i++)
        if (entities[i].parent == left && entities[i].makerSummonGroup == WIZARD_SUMMON_SPIKES &&
            !entities[i].state.gone) {
            liveSpikes++;
            entities[i].state.timer = WIZARD_SUMMON_SPIKE_LIFE;
        }
    tick(dt, true, false);
    int reusableSpikes = 0;
    for (int i = 0; i < entityCount; i++)
        if (entities[i].parent == left && entities[i].makerSummonGroup == WIZARD_SUMMON_SPIKES &&
            entities[i].state.gone)
            reusableSpikes++;
    check(liveSpikes == WIZARD_SUMMON_GROUP_SIZE && reusableSpikes == liveSpikes,
          "Spike blocks appear together and return to their pool at the 6-1 timeout");

    makerSetInt(attack, "maker-invincible", 0, levelArena);
    l.state.active = 2;
    l.state.aux = 0;
    updateMakerWizard(l, dt);
    int mirroredDeaths = 0;
    for (const EffectParticle &particle : effectParticles)
        if (particle.definition && particle.art &&
            particle.art->id == idnum(attack.get("death-effect")) && particle.mirror)
            mirroredDeaths++;
    check(l.state.active == 4 && mirroredDeaths > 0, "A mirrored boss mirrors its death particles");
    const u64 fx = idnum(attack.get("death-effect"));
    const int emitterCount = burstEmittersNative[0].count;
    for (int i = 0; i < 80; i++) {
        clearEffects();
        emitMakerWizardEffect(fx, v(160, 160), l.layer, -1, 1000 + i, true);
    }
    check(burstEmittersNative[0].count == emitterCount && liveEffects() > 0,
          "Finishing a Maker boss effect frees its emitter for other bosses");

    for (int i = 0; i < entityCount; i++)
        if (i != playerIndex)
            entities[i].state.gone = 1;
    auto shotKills = [&](Entity &owner, bool transformInFlight) {
        memset(bullets, 0, sizeof(bullets));
        readyTimer = deathTimer = 0;
        respawnTransition = {};
        beginPlayerBeanMode();
        bean.x = 400;
        bean.y = 256;
        bean.vx = bean.vy = 0;
        restorePhysics();
        bodies[playerIndex]->SetGravityScale(0);
        if (!transformInFlight)
            beginPlayerWalkMode();
        if (!launchMakerWizardBullet(owner, v(320, 256), v(1, 0), 180, 8))
            return false;
        if (transformInFlight) {
            simulateBodies(dt);
            projectilePostStep();
            beginPlayerWalkMode();
        }
        for (int frame = 0; frame < 75 && bullets[0].life > 0 && deathTimer <= 0; frame++) {
            simulateBodies(dt);
            projectilePostStep();
        }
        return playerWalkMode && deathTimer > 0 && killablePlayerStep.die && shotFlyingNative(bullets[0]);
    };
    check(shotKills(l, false), "A Malmagoz projectile kills Emilio on a solved side contact");
    check(shotKills(source, true), "Already flying boss projectiles can hit Bean after turning into Emilio");

    memset(bullets, 0, sizeof(bullets));
    restorePhysics();
    clearEffects();
    const float sharedViewWidth = viewW;
    viewW = current.size.x + 160;
    const u64 smoke = idnum(attack.get("spawn-effect"));
    const Vec expiry = v(current.size.x * .6f, 192);
    bool lifetime = launchMakerWizardBullet(l, expiry, v(1, 0), 180, 1);
    if (lifetime) {
        ensureShotBodyClass(0);
        bullets[0].state.timer = 7.99f;
        projectilePostStep();
        lifetime &= !launchMakerWizardBullet(l, expiry, v(1, 0), 180, 1) && shotFlyingNative(bullets[0]) &&
                    wizardDismissSmokeCountNative(smoke) == 0;
        bullets[0].state.timer = 8;
        projectilePostStep();
        projectilePostStep();
        lifetime &= !shotFlyingNative(bullets[0]) && !shotBodies[0]->IsActive() &&
                    wizardDismissSmokeCountNative(smoke) == 1 &&
                    wizardDismissSmokeAt(smoke, expiry, l.layer, true);
    }
    check(lifetime, "A wide view keeps shots visible at the pool limit and shows exactly one puff when their lifetime ends");

    clearEffects();
    const Vec edge = v(current.size.x + 40, 192);
    bool boundary = launchMakerWizardBullet(l, edge, v(1, 0), 180, 8);
    if (boundary) {
        ensureShotBodyClass(0);
        shotBodies[0]->SetActive(true);
        bullets[0].state.timer = 1;
        projectilePostStep();
        boundary &= !shotFlyingNative(bullets[0]) && !shotBodies[0]->IsActive() &&
                    wizardDismissSmokeAt(smoke, edge, l.layer, true);
    }
    check(boundary, "A Maker shot leaving the map while still in a wide viewport leaves white smoke");
    viewW = sharedViewWidth;
}

void makerWizardSummonCleanupChecks() {
    edOpen(MAKER_SLOTS - 5, true, 5);
    MakerLevel &course = makerEd.level;
    if (!course.tileCount) {
        check(false, "A fresh Maker course provides summon collision test tiles");
        return;
    }
    MakerTile tile = course.tiles[0];
    course.tileCount = course.objectCount = 0;
    course.head.width = 896;
    course.head.height = 384;
    course.head.startX = 80;
    course.head.startY = 192;
    auto addTile = [&](Rect bounds, int collision) {
        tile.l = bounds.l;
        tile.b = bounds.b;
        tile.r = bounds.r;
        tile.t = bounds.t;
        tile.layer = MAKER_MAIN;
        tile.collide = (u8)collision;
        tile.surface = 0;
        course.tiles[course.tileCount++] = tile;
    };
    addTile(Rect{192, 96, 256, 256}, COLLIDE_SOLID);
    addTile(Rect{384, 96, 448, 256}, COLLIDE_SOLID);
    addTile(Rect{256, 96, 384, 128}, COLLIDE_SOLID);
    addTile(Rect{256, 224, 384, 256}, COLLIDE_SOLID);
    addTile(Rect{480, 248, 544, 264}, COLLIDE_ONEWAY);
    addTile(Rect{640, 96, 704, 160}, COLLIDE_SLOPE_BR);

    const MakerObjectDef &def = *makerDefFor(MAKER_CLASS_MALMAGOZ);
    const int fire = makerParamByKey(def, "maker-fire");
    const int hits = makerParamByKey(def, "maker-hits");
    const int mirror = makerParamByKey(def, "maker-mirror");
    MakerObject boss = {};
    boss.klass = MAKER_CLASS_MALMAGOZ;
    boss.x = 112;
    boss.y = 176;
    boss.w = 128;
    boss.h = 160;
    boss.setMask = (1u << fire) | (1u << hits) | (1u << mirror);
    boss.param[hits] = 2;
    boss.param[mirror] = 1;
    edAddObject(boss);
    boss.x = 768;
    boss.param[mirror] = 0;
    edAddObject(boss);
    MakerObject wall = {};
    wall.klass = 867386300540ULL;
    wall.x = 512;
    wall.y = 160;
    wall.w = wall.h = 64;
    edAddObject(wall);
    wall.klass = 794748294457ULL;
    wall.x = 576;
    edAddObject(wall);

    makerStartTest(false);
    int left = -1, right = -1;
    for (int i = 0; i < entityCount; i++)
        if (entities[i].kind == MAKER_WIZARD) {
            if (entities[i].source->behavior("FinalBossBehaviour")->flag("maker-mirror"))
                left = i;
            else
                right = i;
        }
    int ours[WIZARD_SUMMON_GROUP_SIZE * WIZARD_SUMMON_SPIKES], ourCount = 0;
    int other = -1, beetle = -1;
    for (int i = 0; i < entityCount; i++)
        if (entities[i].makerSummonGroup) {
            if (entities[i].parent == left) {
                ours[ourCount++] = i;
                if (entities[i].makerSummonGroup == WIZARD_SUMMON_BEETLES)
                    beetle = i;
            } else if (entities[i].parent == right)
                other = i;
        }
    if (left < 0 || right < 0 || ourCount < 10 || beetle < 0 || other < 0) {
        check(false, "Two custom bosses and their independent summon pools load");
        return;
    }
    Entity &owner = entities[left];
    Props &p = *makerBehaviorProps(*owner.source, "FinalBossBehaviour");
    const Props &otherProps = *entities[right].source->behavior("FinalBossBehaviour");
    const u64 puff = idnum(p.get("spawn-effect"));
    const u64 prespawn = idnum(p.get("prespawn-effect"));

    auto testBirth = [&](Vec point, bool blocked) {
        clearEffects();
        summonMakerWizardEnemy(p, beetle, point, true);
        return (entities[beetle].state.gone != 0) == blocked &&
               (!blocked || (!bodies[beetle]->IsActive() && wizardDismissSmokeCountNative(puff) == 1));
    };
    float flushX = 192 - entities[beetle].hit.r;
    check(testBirth(v(224, 160), true) && testBirth(v(flushX + 3, 160), true) &&
              testBirth(v(690, 108), true) && testBirth(v(512, 160), true),
          "A summon born in terrain, a slope or an Enemy Wall dies immediately with a puff");
    check(testBirth(v(flushX, 160), false) && testBirth(v(320, 176), false) &&
              testBirth(v(512, 264), false) && testBirth(v(576, 160), false),
          "Touching a wall, standing in its air hole, and overlapping passable fixtures allow a summon");

    const float dt = 1 / 120.0f;
    for (int i = 0; i < ourCount; i++)
        summonMakerWizardEnemy(p, ours[i], v(100 + 26.0f * i, 325), true);
    summonMakerWizardEnemy(otherProps, other, v(812, 280), false);
    launchMakerWizardBullet(owner, v(736, 300), v(1, 0), 180, 8);
    launchMakerWizardBullet(entities[right], v(736, 340), v(-1, 0), 180, 8);
    simulateBodies(dt);
    killEnemy(entities[ours[0]]); // A still-visible, already-dying bat must also disappear.
    const Vec shotPos = v(bullets[0].state.x, bullets[0].state.y);
    Vec positions[WIZARD_SUMMON_GROUP_SIZE * WIZARD_SUMMON_SPIKES];
    for (int i = 0; i < ourCount; i++)
        positions[i] = v(entities[ours[i]].state.x, entities[ours[i]].state.y);

    makerSetInt(p, "maker-invincible", 1, levelArena);
    owner.state.active = 2;
    updateMakerWizard(owner, dt);
    check(owner.state.hp == 2 && !entities[ours[1]].state.gone && shotFlyingNative(bullets[0]),
          "A stomp that deals no damage preserves Malmagoz's active summons and bullets");

    clearEffects();
    owner.makerWizardVisual.summonCount = 1;
    owner.makerWizardVisual.summonMembers[0] = beetle;
    emitMakerWizardEffect(prespawn, v(148, 296), owner.layer, 1, beetle, true);
    emitMakerWizardEffect(prespawn, v(812, 296), entities[right].layer, 1, other, false);
    makerSetInt(p, "maker-invincible", 0, levelArena);
    owner.state.active = 2;
    owner.state.aux = 0;
    updateMakerWizard(owner, dt);

    bool hidden = true, projectilePuff = false;
    int matchedPuffs = 0;
    const int puffCount = wizardDismissSmokeCountNative(puff);
    for (int i = 0; i < ourCount; i++) {
        const int index = ours[i];
        hidden &= entities[index].state.gone == 1 && (!bodies[index] || !bodies[index]->IsActive()) &&
                  (!oscillatorProxies[index] || !oscillatorProxies[index]->IsActive());
        bool atPosition = false;
        for (const EffectParticle &fx : effectParticles)
            if (fx.definition && fx.art && fx.art->id == puff && fx.mirror &&
                fx.layer == entities[index].layer &&
                absf(fx.initialX - nativeParticleRoundedPosition(positions[i].x)) < .05f &&
                absf(fx.initialY - nativeParticleRoundedPosition(positions[i].y)) < .05f) {
                atPosition = true;
                break;
            }
        matchedPuffs += atPosition;
    }
    for (const EffectParticle &fx : effectParticles)
        if (fx.definition && fx.art && fx.art->id == puff && fx.mirror &&
            absf(fx.initialX - nativeParticleRoundedPosition(shotPos.x)) < .05f &&
            absf(fx.initialY - nativeParticleRoundedPosition(shotPos.y)) < .05f)
            projectilePuff = true;
    check(owner.state.hp == 1 && hidden && matchedPuffs == ourCount && puffCount == ourCount + 1,
          "Losing a hit point dismisses the full summon pool with a mirrored puff at every actor");
    check(projectilePuff, "A cleared Maker projectile leaves a mirrored puff at its last position");
    check(owner.makerWizardVisual.summonCount == 0 && wizardDismissSmokeCountNative(prespawn) == 1 &&
              !shotFlyingNative(bullets[0]) && (!shotBodies[0] || !shotBodies[0]->IsActive()) &&
              shotFlyingNative(bullets[1]) && !entities[other].state.gone,
          "A hit cancels only that boss's pending summon smoke and live projectiles");

    clearEffects();
    summonMakerWizardEnemy(p, beetle, v(180, 320), true);
    clearEffects();
    owner.state.active = 2;
    owner.state.aux = 0;
    updateMakerWizard(owner, dt);
    check(owner.state.active == 4 && entities[beetle].state.gone == 1 &&
              wizardDismissSmokeCountNative(puff) == 1 && !entities[other].state.gone,
          "The final hit also dismisses that boss's summons and plays the puff");

    clearEffects();
    camX = 300;
    camY = 0;
    bool expiryVisible = false, expiryOffscreen = false;
    const Vec expiryPositions[] = {v(332, 112), v(48, 112)};
    for (int i = 0; i < 2; i++) {
        if (!launchMakerWizardBullet(entities[right], expiryPositions[i], v(1, 0), 180, 8))
            continue;
        bullets[0].state.timer = 8;
        const u32 before = emittedParticles;
        projectilePostStep();
        if (i == 0)
            expiryVisible = bullets[0].life == 0 && emittedParticles > before;
        else
            expiryOffscreen = bullets[0].life == 0 && emittedParticles == before;
    }
    check(expiryVisible && expiryOffscreen,
          "Maker projectile expiry keeps smoke in view and is silent outside the viewport");

    Entity &bossBody = entities[right];
    Entity &bean = entities[playerIndex];
    auto squeeze = [&](bool horizontal, bool free, int steps = 24) {
        deathTimer = 0;
        bean.state.x = horizontal ? 384 - bean.hit.r : free ? 100 : 320;
        bean.state.y = horizontal ? 176 : 128 - bean.hit.b;
        bean.state.vx = bean.state.vy = 0;
        bossBody.state.x = horizontal ? bean.state.x + bean.hit.l - bossBody.hit.r - 10 : bean.state.x;
        bossBody.state.y = horizontal ? bean.state.y : bean.state.y + bean.hit.t - bossBody.hit.b + 10;
        rebuildPhysics();
        for (int i = 0; i < steps && !deathTimer; ++i) {
            if (horizontal)
                bossBody.state.x += 1;
            else
                bossBody.state.y -= 1;
            simulateBodies(dt);
            checkPlayerCompression(dt);
        }
        return deathTimer > 0;
    };
    check(!squeeze(false, true), "A single Wizard contact in open air cannot crush Bean");
    check(squeeze(false, false), "A descending Maker Wizard crushes Bean against the floor");
    check(squeeze(true, false), "A sideways Maker Wizard crushes Bean against the wall");
    // Keep the same fixture geometry and drive it through the ordinary
    // kinematic enemy path instead of the Wizard SetTransform path.
    bossBody.kind = ENEMY;
    bossBody.motion = true;
    check(!squeeze(true, true, 6), "An approaching enemy cannot crush Bean before contact");
    check(squeeze(true, false), "A moving enemy can crush Bean against a solid wall");
    bossBody.kind = MAKER_WIZARD;
}

void makerSecretAreaChecks() {
    edOpen(MAKER_SLOTS - 4, true, 5);
    MakerLevel &course = makerEd.level;
    if (!course.tileCount) {
        check(false, "A fresh course provides test tile artwork for Secret Area");
        return;
    }
    MakerTile brick = course.tiles[0];
    course.tileCount = course.objectCount = 0;
    course.head.width = 640;
    course.head.height = 384;
    course.head.startX = 80;
    course.head.startY = 192;

    auto addTile = [&](float x, float y, int layer, int collision) {
        brick.l = x - 16;
        brick.r = x + 16;
        brick.b = y - 16;
        brick.t = y + 16;
        brick.layer = (u8)layer;
        brick.collide = (u8)collision;
        course.tiles[course.tileCount++] = brick;
    };
    addTile(208, 192, MAKER_MAIN, COLLIDE_SOLID);
    addTile(264, 192, MAKER_MAIN, COLLIDE_SLOPE_BR);
    addTile(280, 224, MAKER_FRONT, COLLIDE_ONEWAY);
    addTile(208, 192, MAKER_BACK, COLLIDE_NONE);
    addTile(336, 192, MAKER_MAIN, COLLIDE_SOLID);
    addTile(448, 192, MAKER_FRONT, COLLIDE_SOLID);
    addTile(544, 192, MAKER_FRONT, COLLIDE_NONE);

    auto addArea = [&](float x) {
        MakerObject area = {};
        area.klass = MAKER_CLASS_SECRET_AREA;
        area.x = x;
        area.y = 192;
        area.w = area.h = 96;
        course.objects[course.objectCount++] = area;
    };
    addArea(208);
    addArea(264); // Shares the first room.
    addArea(448); // A separate room.
    check(!makerSpawnBlocked(course, v(208, 192)) && makerSpawnBlocked(course, v(336, 192)),
          "A Secret Area makes covered bricks passable and keeps neighboring terrain solid");
    course.objects[0].x = 96;
    check(makerSpawnBlocked(course, v(208, 192)),
          "Moving a Secret Area away restores its bricks' original collision");
    course.objects[0].x = 208;

    makerStartTest(false);
    int sensors[3], count = 0;
    for (int i = 0; i < entityCount; i++)
        if (entities[i].kind == SECRET && count < 3)
            sensors[count++] = i;
    if (count != 3) {
        check(false, "All placed Secret Areas bake into actual reveal sensors");
        return;
    }
    int first = entities[sensors[0]].layer, second = entities[sensors[2]].layer;
    int front = first - 1;
    bool art = first == entities[sensors[1]].layer && first != second;
    auto tileLayerAt = [&](float x, float y, int layer) {
        for (int i = 0; i < current.tileCount; i++) {
            const Tile &t = current.tiles[i];
            if (t.layer == layer && mkInside(t.rect, x, y))
                return true;
        }
        return false;
    };
    art &= tileLayerAt(208, 192, first) && tileLayerAt(264, 192, first) &&
           tileLayerAt(280, 224, first) && tileLayerAt(448, 192, second) &&
           tileLayerAt(544, 192, front) && tileLayerAt(208, 192, front - 3) &&
           current.geometryCount == 1;
    check(art, "Overlapping Secret Areas share their local cover, and separate rooms and unrelated tiles keep their own layers");

    State &bean = entities[playerIndex].state;
    auto moveBean = [&](float x) {
        bean.x = x;
        bean.y = 192;
        bean.vx = bean.vy = 0;
        restorePhysics();
        tick(.25f, false, false);
    };
    moveBean(208);
    bool revealed = secretLayerAlpha(first) == 0 && secretLayerAlpha(second) == 1 &&
                    secretLayerAlpha(front) == 1;
    moveBean(448);
    revealed &= secretLayerAlpha(first) == 1 && secretLayerAlpha(second) == 0;
    moveBean(80);
    revealed &= secretLayerAlpha(first) == 1 && secretLayerAlpha(second) == 1;
    check(revealed, "Real player contacts fade only the entered Secret Area's bricks and restore them on exit");
}

void makerEditingInteractionChecks() {
    resizeWindow(640, 360);
    edOpen(MAKER_SLOTS - 2, true, 1);
    MakerLevel &level = makerEd.level;
    level.objectCount = level.tileCount = 0;
    makerEd.camX = makerEd.camY = 0;
    makerEd.zoom = 1;
    makerEd.grid = 32;
    makerEd.toolbarH = 28;
    makerEd.paletteH = 60;
    makerEd.propsW = 160;
    makerEd.buttons.clear();
    makerEd.tool = TOOL_SELECT;

    MakerObject area = {};
    area.klass = 10170490229994225569ULL; // Twinkles
    area.x = 224;
    area.y = 160;
    area.w = 128;
    area.h = 96;
    edBeginGroup();
    edAddObject(area);
    auto drag = [&](Vec start, Vec end) {
        makerEd.age += 1;
        edMouseDown(edScreenX(start.x), edScreenY(start.y), 0);
        int mode = makerEd.drag;
        edMouseMove(edScreenX(end.x), edScreenY(end.y));
        edMouseUp(edScreenX(end.x), edScreenY(end.y), 0);
        return mode;
    };
    bool fromInterior = edAreaHandleAt(area.x, area.y) < 0 &&
        drag(v(area.x, area.y), v(area.x + 32, area.y + 32)) == DRAG_MOVE;
    check(fromInterior && level.objects[0].x == area.x + 32 && level.objects[0].y == area.y + 32,
          "Select moves Twinkles from its interior without needing the name or outer frame");
    edUndo();

    bool corners = true;
    for (int vertical = -1; vertical <= 1; vertical += 2)
        for (int horizontal = -1; horizontal <= 1; horizontal += 2) {
            edSelectSingleObject(0);
            Vec c = v(area.x + horizontal * area.w * .5f, area.y + vertical * area.h * .5f);
            Rect before = edObjectRect(level.objects[0]);
            int mode = drag(c, v(c.x + horizontal * 32, c.y + vertical * 32));
            Rect after = edObjectRect(level.objects[0]);
            corners &= mode == DRAG_RESIZE && after.r - after.l == area.w + 32 &&
                       after.t - after.b == area.h + 32 &&
                       (horizontal > 0 ? before.l == after.l : before.r == after.r) &&
                       (vertical > 0 ? before.b == after.b : before.t == after.t);
            edUndo();
            corners &= level.objects[0].w == area.w && level.objects[0].h == area.h;
        }
    check(corners, "All four object corners resize both axes with the opposite corner anchored and undoable");

    makerEd.tool = TOOL_PEN;
    int tilesBefore = level.tileCount;
    int mode = drag(v(area.x, area.y), v(area.x, area.y));
    check(mode == DRAG_PAINT && level.tileCount == tilesBefore + 1 && level.objects[0].x == area.x,
          "Pen still paints a brick inside an area without moving it");

    makerEd.tool = TOOL_SELECT;
    MakerTile tile = level.tiles[level.tileCount - 1];
    tile.l = 336;
    tile.r = 368;
    tile.b = 120;
    tile.t = 152;
    tile.layer = MAKER_BACK;
    level.tiles[level.tileCount++] = tile;
    tile.layer = MAKER_FRONT;
    level.tiles[level.tileCount++] = tile;
    int front = level.tileCount - 1;
    edCommand(CMD_LAYER, MAKER_MAIN);
    makerEd.age += 1;
    float x = edScreenX(352), y = edScreenY(136);
    edMouseDown(x, y, 0);
    edMouseUp(x, y, 0);
    makerEd.age += .15f;
    edMouseDown(x, y, 0);
    edMouseUp(x, y, 0);
    check(makerEd.layer == MAKER_FRONT && makerEd.selTiles == 1 && makerEd.tileSel[front],
          "Double-clicking layered bricks switches to the topmost brick's layer and selects it");

    int mover = (int)(makerDefFor(4480186787647947ULL) - makerObjectDefs);
    edDefBrush(mover);
    check(makerEd.brush.w == 32 && makerEd.brush.h == 32,
          "Selecting Mover Wall uses a single 32 by 32 placement brush");
}

void makerPivotChecks() {
    edOpen(MAKER_SLOTS - 2, true, 1);
    MakerLevel &course = makerEd.level;
    course.tileCount = course.objectCount = 0;
    course.head.startX = 80;
    course.head.startY = 220;
    resizeWindow(640, 360);
    nativeViewportProjection();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Compare the center and the plank separately to catch an accidental whole-sprite hide.
    auto sample = [&](const MakerObject &o, Entity *e, bool show) {
        glClearColor(0, .25f, .75f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        if (e)
            drawEntity(*e);
        else
            edDrawObject(o, 0, 0, 1, -1, false);
        u8 backdrop[4], centerPixel[4], plankPixel[4];
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, backdrop);
        glReadPixels((int)o.x, (int)o.y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, centerPixel);
        glReadPixels((int)o.x + 28, (int)o.y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, plankPixel);
        return (memcmp(backdrop, centerPixel, 3) != 0) == show &&
               memcmp(backdrop, plankPixel, 3) != 0;
    };
    bool editor = true;
    const u64 classesToCheck[] = {MAKER_CLASS_SEESAW, MAKER_CLASS_SPINNER};
    for (int i = 0; i < 2; i++) {
        MakerObject o = {};
        o.klass = classesToCheck[i];
        o.x = 320;
        o.y = 120 + 64.0f * i;
        o.w = 160;
        o.h = 16;
        edBeginGroup();
        edAddObject(o);
        const MakerObjectDef &def = *makerDefFor(o.klass);
        int pivot = makerParamByKey(def, "maker-show-pivot");
        edSelectSingleObject(i);
        editor &= makerParamUsable(def, pivot) && makerParam(o, def, pivot) == 1 && sample(o, 0, true);
        edCommand(CMD_PROP_DEC, pivot);
        editor &= makerParam(course.objects[i], def, pivot) == 0 && sample(course.objects[i], 0, false);
    }
    check(editor, "Both editor pivot switches default on and expose a transparent center when disabled");
    bool saved = makerSaveLevel(makerEd.slot, course) && makerLoadLevel(makerEd.slot, course);
    check(saved, "Pivot settings are saved and loaded with the course");
    if (!saved)
        return;
    makerStartTest(false);
    int found = 0;
    bool gameplay = true;
    nativeViewportProjection();
    for (int i = 0; i < entityCount; i++)
        if (makerPivotPlatform(entities[i].source->klass)) {
            const MakerObject &o = course.objects[entities[i].source->klass == MAKER_CLASS_SEESAW ? 0 : 1];
            found++;
            gameplay &= bodies[i] && hinges[i] && sample(o, entities + i, false);
        }
    check(found == 2 && gameplay && glGetError() == GL_NO_ERROR,
          "Test play keeps both physics hinges and renders the saved transparent centers");
}

void makerPropertyAndTrackChecks() {
    edOpen(MAKER_SLOTS - 3, true, 2);
    MakerLevel &course = makerEd.level;
    course.tileCount = course.objectCount = 0;
    course.head.width = 2048;
    course.head.height = 576;

    MakerObject spring = {};
    spring.klass = 4105260327524925064ULL;
    spring.x = 272;
    spring.y = 72;
    spring.w = 32;
    spring.h = 48;
    edBeginGroup();
    edAddObject(spring);
    edSelectSingleObject(0);
    const MakerObjectDef &springDef = *makerDefFor(spring.klass);
    auto enter = [&](int param, const char *value) {
        edCommand(CMD_PROP_INPUT, param);
        for (; *value; value++)
            edChar(*value);
        edKey(VK_RETURN);
    };
    enter(0, "301.125");
    bool precise = !makerEd.paramEditing && makerParam(course.objects[0], springDef, 0) == 301.125f;
    const char *invalidValues[] = {"300px", "301..5", "301.1259", "99999", "nan", "-"};
    for (const char *invalid : invalidValues) {
        enter(0, invalid);
        precise &= makerEd.paramEditing && makerEd.paramInvalid &&
                   makerParam(course.objects[0], springDef, 0) == 301.125f;
        edKey(VK_ESCAPE);
    }
    check(precise, "Property input commits exact decimals and rejects malformed or out-of-range values");
    const float startLeft = edObjectRect(course.objects[0]).l;
    enter(MAKER_MAX_PARAMS, "2.5");
    bool width = makerEd.paramInvalid && course.objects[0].w == 32;
    edKey(VK_ESCAPE);
    enter(MAKER_MAX_PARAMS, "3");
    width &= !makerEd.paramEditing && course.objects[0].w == 96 &&
             edObjectRect(course.objects[0]).l == startLeft;
    check(width, "Width input accepts whole grid cells while keeping the anchored edge");

    MakerObject mover = {};
    mover.klass = 10681414275196194647ULL;
    mover.x = 230;
    mover.y = 164;
    mover.w = mover.h = 64;
    const MakerObjectDef &moverDef = *makerDefFor(mover.klass);
    int show = makerParamByKey(moverDef, "maker-show-track");
    int travel = makerParamIndex(moverDef, WRITE_RANGE);
    int start = makerParamIndex(moverDef, WRITE_START);
    int axis = makerParamIndex(moverDef, WRITE_AXIS);
    int sign = makerParamIndex(moverDef, WRITE_SIGN);
    mover.setMask = (1u << travel) | (1u << start) | (1u << axis) | (1u << sign);
    mover.param[travel] = 101;
    mover.param[start] = 25;
    mover.param[sign] = 1;
    MakerTrack rail = makerTrack(mover, moverDef);
    int quads = 0;
    MakerTile end = {};
    makerTrackQuads(rail, [&](const MakerTile &q) { quads++; end = q; });
    bool track = makerParam(mover, moverDef, show) == 1 && rail.begin == 204.75f &&
                 rail.end == 305.75f && quads == 9 && end.group == 2 &&
                 center(Rect{end.l, end.b, end.r, end.t}).x == rail.end;
    mover.param[axis] = 1;
    rail = makerTrack(mover, moverDef);
    track &= rail.vertical && rail.begin == 138.75f && rail.end == 239.75f;
    const MakerObject visibleMover = mover;
    mover.setMask |= 1u << show;
    mover.param[show] = 0;
    MakerTrack hidden = makerTrack(mover, moverDef);
    check(track && hidden.end == hidden.begin,
          "Default-on movement tracks match horizontal and vertical paths and can be hidden");

    bool enemyDefaults = true;
    const u64 enemies[] = {17108215598456197958ULL, 8234400683372717661ULL};
    for (u64 klass : enemies) {
        MakerObject enemy = {};
        enemy.klass = klass;
        const MakerObjectDef &enemyDef = *makerDefFor(klass);
        int trackSetting = makerParamByKey(enemyDef, "maker-show-track");
        if (!makerParamUsable(enemyDef, trackSetting)) {
            enemyDefaults = false;
            continue;
        }
        const MakerTrack defaultTrack = makerTrack(enemy, enemyDef);
        enemyDefaults &= makerParam(enemy, enemyDef, trackSetting) == 0 &&
                         defaultTrack.begin == defaultTrack.end;
        enemy.setMask |= 1u << trackSetting;
        enemy.param[trackSetting] = 1;
        const MakerTrack enabledTrack = makerTrack(enemy, enemyDef);
        enemyDefaults &= enabledTrack.end > enabledTrack.begin;
    }
    check(enemyDefaults, "Bird and Spider hide their tracks by default but still draw explicitly enabled tracks");

    resizeWindow(640, 360);
    nativeViewportProjection();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    auto railDrawn = [&](const MakerObject &object) {
        glClearColor(.04f, .06f, .09f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        edDrawObject(object, 0, 0, 1);
        u8 backdrop[4], endPixel[4];
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, backdrop);
        glReadPixels((int)object.x + 2, (int)rail.end, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, endPixel);
        return memcmp(backdrop, endPixel, 3) != 0;
    };
    check(railDrawn(visibleMover) && !railDrawn(mover),
          "The editor draws a textured circle at the enabled track's endpoint");

    MakerObject perch = {};
    perch.klass = MAKER_CLASS_BIRD_PERCH;
    perch.x = 230.5f;
    perch.y = 200;
    const MakerObjectDef &perchDef = *makerDefFor(perch.klass);
    MakerTile solid = {};
    solid.l = 250;
    solid.r = 282;
    solid.b = 20;
    solid.t = 52;
    solid.collide = COLLIDE_SOLID;
    MakerTile decoration = solid;
    decoration.b += 80;
    decoration.t += 80;
    decoration.collide = COLLIDE_NONE;
    course.tiles[0] = solid;
    course.tiles[1] = decoration;
    course.tileCount = 2;
    course.objects[1] = mover;
    course.objectCount = 2;
    MakerTile pole[2];
    bool perchPole = makerPerchPoleQuads(course, perch, perchDef, pole) == 2 &&
                     pole[1].b == 52 && pole[1].l == 248.5f;
    int mirrorSetting = makerParamByKey(perchDef, "maker-mirror");
    perch.setMask = 1u << mirrorSetting;
    perch.param[mirrorSetting] = 1;
    perchPole &= makerPerchPoleQuads(course, perch, perchDef, pole) == 2 &&
                 pole[1].b == 0 && pole[1].l == 208.5f;
    int poleSetting = makerParamByKey(perchDef, "maker-show-pole");
    perch.setMask |= 1u << poleSetting;
    perchPole &= makerPerchPoleQuads(course, perch, perchDef, pole) == 0;
    check(perchPole, "Perch poles respect unaligned solids, skip decor, mirror and reach the map floor");

    course.objects[1] = visibleMover;
    perch.setMask = 0;
    perch.w = 48;
    perch.h = 64;
    course.objects[2] = perch;
    course.objectCount = 3;
    // These two collision fixtures are synthetic, so leave them out of the texture table.
    course.tileCount = 0;
    makerStartTest(false);
    bool bakedTrack = false, bakedPole = false;
    for (int i = 0; i < current.tileCount; i++) {
        const Rect &bounds = current.tiles[i].rect;
        bakedTrack |= bounds.l == visibleMover.x - 8 && bounds.r == visibleMover.x + 8 &&
                      bounds.b == rail.begin - 8 && bounds.t == rail.end + 8;
        bakedPole |= bounds.l == perch.x - 4 && bounds.r == perch.x + 22 &&
                     bounds.b == 0 && bounds.t == perch.y + 37;
    }
    check(bakedTrack && bakedPole && glGetError() == GL_NO_ERROR,
          "Test play bakes both the enabled track and the default pole at their editor locations");
}

void makerEditorArtworkPreview() {
    int oldW = clientW, oldH = clientH;
    resizeWindow(1024, 720);
    nativeViewportProjection();
    glClearColor(.04f, .06f, .09f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    int index = 0;
    for (int i = 0; i < makerObjectDefCount; i++) {
        const MakerObjectDef &d = makerObjectDefs[i];
        if (d.category != OBJ_GIZMO && !eq(d.name, "Spiked Block"))
            continue;
        float x = 8 + (index % 7) * 72.0f, y = viewH - 82 - (index / 7) * 76.0f;
        mkFrame(x, y, 68, 72, 0x4d667fff);
        edDrawDefIcon(i, Rect{x + 5, y + 16, x + 63, y + 68}, 1.3f);
        mkTextCentered(x + 34, y + 7, d.name, 6, 0xffffffff);
        index++;
    }
    SwapBuffers(gameDC);
    capture("test-output/maker-gizmos-preview.bmp");
    resizeWindow(oldW, oldH);
}

void makerEditorSwitchChecks() {
    edOpen(MAKER_SLOTS - 1, true, 2);
    MakerLevel &course = makerEd.level;
    course.tileCount = course.objectCount = 0;
    course.head.startX = 256;
    course.head.startY = 248;
    MakerObject sw = {};
    sw.klass = MAKER_CLASS_SWITCH;
    sw.x = 256;
    sw.y = 192;
    sw.w = 32;
    sw.h = 48;
    sw.setMask = 1;
    sw.param[0] = 1; // Group B, so the test also checks edited switch-group wiring.
    edBeginGroup();
    edAddObject(sw);
    MakerObject gate = {};
    gate.klass = 9010792101233554060ULL;
    gate.x = 384;
    gate.y = 192;
    gate.w = gate.h = 32;
    gate.setMask = 1;
    gate.param[0] = 1;
    edAddObject(gate);
    check(makerFreeSpawn(course, Vec{256, 192}).y >= 224,
          "Custom-course spawn recovery also lifts Bean out of a switch's solid backing");
    makerStartRun(course, MAKER_SLOTS - 1, true, false, Vec{0, 0});
    readyTimer = transitionTime = 0;
    int index = -1, block = -1, icons = 0;
    for (int i = 0; i < entityCount; i++) {
        if (entities[i].kind == SWITCH)
            index = i;
        if (entities[i].kind == ALTERNATOR)
            block = i;
        icons += entities[i].source->klass == MAKER_CLASS_SWITCH_ICON;
    }
    check(index >= 0 && block >= 0 && icons == 1 && current.geometryCount > 0,
          "Custom switch bakes its authored animated centre icon and solid backing alongside its linked block");
    if (index >= 0 && block >= 0) {
        int sensors = 0;
        for (b2Fixture *f = bodies[index]->GetFixtureList(); f; f = f->GetNext())
            sensors += f->IsSensor();
        check(sensors == 2 && entities[index].mask == 2 && entities[block].mask == 2,
              "Baked switch keeps both native trigger faces and the selected group mask");
        float minimum = 1e6f;
        for (int n = 0; n < 90; n++) {
            tick(1 / 120.0f, false, false);
            minimum = minf(minimum, entities[playerIndex].state.y);
        }
        check(switchOn(entities[index]) && !bodies[block]->IsActive() && minimum >= 216,
              "Falling Bean presses the upper switch face, toggles the matching gate and bounces on its solid backing instead of passing through");
        State &bean = entities[playerIndex].state;
        bean.x = 256;
        bean.y = 152;
        bean.vx = 0;
        bean.vy = 180;
        bean.timer = .1f;
        restorePhysics();
        float maximum = -1e6f;
        for (int n = 0; n < 45; n++) {
            tick(1 / 120.0f, false, false);
            maximum = maxf(maximum, bean.y);
        }
        check(!switchOn(entities[index]) && bodies[block]->IsActive() && maximum <= 168,
              "Bean also presses the lower active face and stays below the solid switch backing");
    }
    makerRun = MakerRunState{};
    makerPlayLevel = 0;
}

void makerEditorCameraChecks() {
    const float dt = 1.0f / 120;
    MakerLevel &course = makerEd.level;
    course.tileCount = course.objectCount = 0;
    course.head.width = 3200;
    course.head.height = 1800;
    makerEd.zoom = 1;
    makerEd.propObject = -1;
    makerEd.buttons.clear();
    edClearSelection();
    float x = edCanvasRight() * .5f, y = (edCanvasTop() + edCanvasBottom()) * .5f;

    bool edges = true;
    makerEd.tool = TOOL_SELECT;
    for (int edge = 0; edge < 4; edge++) {
        makerEd.camX = makerEd.camY = 300;
        makerEd.age += 1;
        edMouseDown(x, y, 0);
        float px = edge == 0 ? -24 : edge == 1 ? edCanvasRight() + 24 : x;
        float py = edge == 2 ? edCanvasBottom() - 24 : edge == 3 ? edCanvasTop() + 24 : y;
        edMouseMove(px, py);
        edges &= makerEd.drag == DRAG_MARQUEE;
        edTickCamera(dt);
        float first = edge < 2 ? makerEd.camX : makerEd.camY;
        for (int i = 0; i < 23; i++)
            edTickCamera(dt);
        float held = edge < 2 ? makerEd.camX : makerEd.camY;
        float sign = edge == 0 || edge == 2 ? -1 : 1;
        edges &= (first - 300) * sign > 0 && absf(first - 300) < 4 &&
                 (held - first) * sign > 50;
        edMouseUp(px, py, 0);
        int history = makerEd.opTop;
        edTickCamera(.18f);
        float coast = edge < 2 ? makerEd.camX : makerEd.camY;
        edges &= (coast - held) * sign > 0 && makerEd.opTop == history;
        edTickCamera(2);
        edges &= makerEd.camVelocityX == 0 && makerEd.camVelocityY == 0;
    }
    check(edges, "Select scrolls smoothly in all four directions and coasts without extending the committed selection");

    makerEd.camX = 300;
    makerEd.camY = 300;
    edMouseDown(x, y, 2);
    edMouseMove(x + 96, y - 80);
    bool pan = makerEd.drag == DRAG_PAN && makerEd.camX == 300 && makerEd.camY == 300;
    edTickCamera(dt);
    pan &= makerEd.camX < 300 && makerEd.camX > 204 && makerEd.camY > 300 && makerEd.camY < 380;
    edMouseUp(x + 96, y - 80, 2);
    float px = makerEd.camX, py = makerEd.camY;
    edTickCamera(.1f);
    pan &= makerEd.camX < px && makerEd.camY > py;
    edTickCamera(2);
    check(pan && makerEd.camVelocityX == 0 && makerEd.camVelocityY == 0,
          "Middle-button panning eases toward the cursor and settles after release");

    makerEd.camX = course.head.width - x;
    makerEd.camY = course.head.height - (y - edCanvasBottom());
    makerEd.age += 1;
    edMouseDown(x, y, 0);
    bool resizeScroll = makerEd.drag == DRAG_BOUNDS && makerEd.boundsEdge == 3;
    edMouseMove(edCanvasRight() + 16, edCanvasTop() + 16);
    for (int i = 0; i < 32; i++)
        edTickCamera(dt);
    resizeScroll &= makerEd.camX > course.head.width - x + 50 && course.head.width == 3200;
    edMouseUp(makerEd.mouseX, makerEd.mouseY, 0);
    int width = course.head.width, height = course.head.height, history = makerEd.opTop;
    edTickCamera(.2f);
    check(resizeScroll && width > 3200 && height > 1800 &&
              course.head.width == width && course.head.height == height && makerEd.opTop == history,
          "Dragging the course corner scrolls past the old bounds and commits once before coasting");

    edPieceBrush(makerCategoryList[PIECE_BLOCK][0]);
    bool strokes = true;
    for (int tool = 0; tool < 2; tool++) {
        makerEd.camX = makerEd.camY = 300;
        makerEd.tool = tool == 0 ? TOOL_PEN : TOOL_ERASE;
        makerEd.age += 1;
        edMouseDown(x, y, 0);
        edMouseMove(edCanvasRight() + 16, y);
        float previous = makerEd.lastPaintX;
        for (int i = 0; i < 24; i++)
            edTickCamera(dt);
        strokes &= makerEd.drag == (tool == 0 ? DRAG_PAINT : DRAG_ERASE) &&
                   makerEd.camX > 350 && makerEd.lastPaintX > previous + 50;
        edMouseUp(makerEd.mouseX, makerEd.mouseY, 0);
        int tiles = course.tileCount;
        edTickCamera(.1f);
        strokes &= course.tileCount == tiles;
    }
    check(strokes, "Pen and Erase strokes follow the scrolling canvas and stop editing on release");
    edStopCamera();
}

void makerEditorChecks() {
    soundEnabled = musicEnabled = false;
    memset(keys, 0, sizeof(keys));
    makerBuildCatalog();
    check(edOpen(MAKER_SLOTS - 1, true, 2), "Fresh isolated editor course opens");
    MakerLevel &course = makerEd.level;
    course.objectCount = course.tileCount = 0;
    const MakerObjectDef *gem = makerDefFor(MAKER_CLASS_DIAMOND);
    check(gem && makerParamUsable(*gem, 0), "Gem property panel exposes the shape selector");
    if (!gem)
        return;
    // Select each style through the real property command and save six two-cell gem groups.
    for (int style = 0; style <= 5; style++) {
        MakerObject o = {};
        o.klass = MAKER_CLASS_DIAMOND;
        o.x = 160 + style * 96.0f;
        o.y = 144;
        o.w = 64;
        o.h = 32;
        edBeginGroup();
        edAddObject(o);
        edSelectSingleObject(style);
        for (int step = 0; step < style; step++)
            edCommand(CMD_PROP_INC, 0);
        check(makerRound(makerParam(course.objects[style], *gem, 0)) == style,
              "Property command selects the requested gem appearance");
    }
    edUndo();
    bool undo = makerRound(makerParam(course.objects[5], *gem, 0)) == 4;
    edRedo();
    check(undo && makerRound(makerParam(course.objects[5], *gem, 0)) == 5,
          "Gem appearance changes undo and redo without losing their selected shape");
    edSelectSingleObject(5);
    edCopySelection();
    makerEd.mouseX = edScreenX(800);
    makerEd.mouseY = edScreenY(144);
    edPaste();
    edEyedropper(course.objects[6].x, course.objects[6].y);
    check(course.objectCount == 7 && course.objects[6].param[0] == 5 &&
              (makerEd.brush.setMask & 1) && makerEd.brush.param[0] == 5,
          "Copy/paste and eyedropper retain the chosen gem shape in the placement brush");
    bool stored = makerSaveLevel(MAKER_SLOTS - 1, course);
    MakerLevel loaded = {};
    stored &= makerLoadLevel(MAKER_SLOTS - 1, loaded);
    check(stored && loaded.objectCount == 7 && loaded.objects[5].param[0] == 5 &&
              loaded.objects[0].setMask == 0 && loaded.head.version == MAKER_VERSION,
          "Shape choices survive actual checksummed course save/load; old unset gems remain random");
    if (stored) {
        Arena memory = {};
        memory.init(32 * 1024 * 1024);
        Level baked = {};
        makerBakeCourse(loaded, MAKER_SLOTS - 1, baked, memory, 0);
        int groups = 0, randomVariants = 0;
        bool selected = true;
        for (int i = 0; i < baked.objectCount; i++) {
            Object &o = baked.objects[i];
            if (!o.has("CoinGroupBehaviour"))
                continue;
            int style = (int)o.props.num("maker-gem-style");
            groups++;
            for (int n = 0; n < (style ? 2 : 40); n++) {
                Entity e;
                initializeEntity(e, o, Rect{o.rect.l, o.rect.b, o.rect.l + 32, o.rect.b + 32});
                int variant = coinAnimationVariantNative(e.state);
                selected &= style == 0 || variant == style - 1;
                if (!style)
                    randomVariants |= 1 << variant;
                State saved = e.state;
                migrateCoinAnimationNative(e, saved);
                selected &= e.state.aux == saved.aux && e.state.timer == saved.timer;
            }
        }
        check(groups == 7 && selected && randomVariants == 31,
              "Saved courses bake and initialize all five fixed clips plus native random gems; checkpoint migration preserves each clip");
        check(!*makerClass(MAKER_CLASS_DIAMOND)->props.get("maker-gem-style"),
              "Custom appearance properties never mutate the original campaign gem class");
        releaseLevel(baked, memory);
        VirtualFree(memory.data, 0, MEM_RELEASE);
    }
    mkFree(loaded.tiles);
    mkFree(loaded.objects);

    // Every palette entry must produce real pixels, including actors whose idle is texture -1.
    int breakable = -1;
    for (int i = 0; i < makerObjectDefCount; i++) {
        const MakerObjectDef &d = makerObjectDefs[i];
        if (d.category == OBJ_GIZMO || eq(d.name, "Spiked Block")) {
            int visible;
            makerEditorIconPixels(i, 1.3f, &visible);
            char label[128];
            wsprintfA(label, "%s palette artwork is visible in the real GL framebuffer", d.name);
            check(visible > 20, label);
        }
        if (eq(d.name, "Breakable Block"))
            breakable = i;
    }
    check(makerEditorIconPixels(0, 0) == makerEditorIconPixels(0, 2.3f),
          "Bean start icon remains on one identical rendered frame as editor time advances");
    check(breakable >= 0 && makerEditorIconPixels(breakable, 0) ==
                               makerEditorIconPixels(breakable, 2.3f),
          "Breakable block retains its undamaged rendered frame instead of cycling cracks");

    // The real down/move/up handlers exercise preview/cancel/commit at different zooms.
    course.objectCount = course.tileCount = 0;
    makerEd.opCount = makerEd.opTop = 0;
    edClearSelection();
    makerEd.buttons.clear();
    makerEd.tool = TOOL_SELECT;
    makerEd.propObject = -1;
    makerEd.toolbarH = 22;
    makerEd.paletteH = 60;
    const float zooms[] = {.25f, .75f, 1.5f};
    bool bounds = true, resize = true;
    for (int z = 0; z < 3; z++) {
        makerEd.opCount = makerEd.opTop = 0;
        course.head.width = 1024;
        course.head.height = 512;
        makerEd.zoom = zooms[z];
        makerEd.camX = 1024 - viewW * .5f / makerEd.zoom;
        makerEd.camY = 512 - 160 / makerEd.zoom;
        makerEd.age += 1;
        float x = edScreenX(1024) - 2, y = edScreenY(512) - 2;
        int history = makerEd.opTop;
        edMouseDown(x, y, 0);
        edMouseMove(x + 96 * makerEd.zoom, y + 64 * makerEd.zoom);
        check(makerEd.drag == DRAG_BOUNDS, "Corner grip starts a course-boundary drag");
        int w, h;
        edBoundsDragSize(edWorldX(makerEd.mouseX), edWorldY(makerEd.mouseY), &w, &h);
        bounds &= makerEd.drag == DRAG_BOUNDS && w == 1120 && h == 576 &&
                  course.head.width == 1024 && makerEd.opTop == history;
        edKey(VK_ESCAPE);
        bounds &= course.head.width == 1024 && makerEd.opTop == history;
        makerEd.age += 1;
        edMouseDown(x, y, 0);
        edMouseMove(x + 96 * makerEd.zoom, y + 64 * makerEd.zoom);
        edMouseUp(makerEd.mouseX, makerEd.mouseY, 0);
        bounds &= course.head.width == w && course.head.height == h;
        edUndo();
        bounds &= course.head.width == 1024 && course.head.height == 512;

        MakerObject wall = {};
        wall.klass = 867386300540ULL;
        wall.x = 1024;
        wall.y = 400;
        wall.w = 96;
        wall.h = 64;
        makerEd.camY = 400 - 100 / makerEd.zoom;
        course.objects[0] = wall;
        course.objectCount = 1;
        edSelectSingleObject(0);
        makerEd.propsW = 100;
        makerEd.age += 1;
        x = edScreenX(1072) - 2;
        y = edScreenY(400);
        history = makerEd.opTop;
        edMouseDown(x, y, 0);
        edMouseMove(x + 64 * makerEd.zoom, y);
        check(makerEd.drag == DRAG_RESIZE, "Selected wall grip starts an object resize drag");
        MakerObject preview = edResizeDragObject(edWorldX(makerEd.mouseX), edWorldY(makerEd.mouseY));
        resize &= makerEd.drag == DRAG_RESIZE && preview.w == 160 &&
                  course.objects[0].w == 96 && makerEd.opTop == history;
        edMouseUp(makerEd.mouseX, makerEd.mouseY, 0);
        resize &= course.objects[0].w == 160 && edObjectRect(course.objects[0]).l == 976;
        edUndo();
        resize &= course.objects[0].w == 96;
        course.objectCount = 0;
        makerEd.propObject = -1;
    }
    check(bounds, "Course bounds preview follows held pointer at three zooms, cancels without edits, and commits one undoable snapped size");
    const u64 singleCellClasses[] = {867386300540ULL, 794748294457ULL, 670936219271ULL};
    bool oneCellDefaults = true;
    for (u64 klass : singleCellClasses) {
        const MakerObjectDef *def = makerDefFor(klass);
        float w = 0, h = 0;
        if (def)
            makerDefaultSize(*def, &w, &h);
        oneCellDefaults &= w == 32 && h == 32;
    }
    check(oneCellDefaults, "Enemy Wall, Bean Wall and Magnet Floor each default to one 32 by 32 cell");
    check(resize, "Enemy Wall resizing previews continuously at three zooms, anchors the opposite edge, and commits one undoable size");
    makerEditorSwitchChecks();
    makerEditorArtworkPreview();
    makerEditorCameraChecks();
    check(glGetError() == GL_NO_ERROR, "Editor artwork rendering completes without OpenGL errors");
}
