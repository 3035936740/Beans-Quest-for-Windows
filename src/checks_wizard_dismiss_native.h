#pragma once

// Regression coverage for wizard dismiss native. Runs only in the isolated BQ_ENABLE_TESTS executable.

int wizardDismissSmokeCountNative(u64 effect) {
    int count = 0;
    for (int i = 0; i < MAX_EFFECT_PARTICLES; i++) {
        EffectParticle &p = effectParticles[i];
        if (p.definition && p.domain == 0 && p.art && p.art->id == effect)
            count++;
    }
    return count;
}

bool wizardDismissSmokeAt(u64 effect, Vec point, int layer, bool mirror) {
    const float x = nativeParticleRoundedPosition(point.x), y = nativeParticleRoundedPosition(point.y);
    for (const EffectParticle &p : effectParticles)
        if (p.definition && p.domain == 0 && p.art && p.art->id == effect && p.layer == layer &&
            p.mirror == mirror && absf(p.initialX - x) < .05f && absf(p.initialY - y) < .05f)
            return true;
    return false;
}

int wizardDismissPrepareNative(int area, int category, int *selected) {
    int unused[3], boss = batSmokePrepareNative(area, unused), count = 0;
    if (boss < 0)
        return -1;
    for (int i = 0; i < entityCount; i++)
        if (entities[i].bossSpawn == category && count < 3)
            selected[count++] = i;
    if (count != 3)
        return -1;
    wizardMotion.pendingCount = 3;
    for (int n = 0; n < 3; n++)
        wizardMotion.pending[n] = selected[n];
    wizardMaterializeSummons(entities[boss]);
    for (int n = 0; n < 3; n++) {
        Entity &e = entities[selected[n]];
        e.state.x += 23 + n * 9;
        e.state.y += 37 + n * 7;
    }
    entities[boss].state.timer = 3;
    restorePhysics();
    clearEffects();
    return boss;
}

void wizardDismissNativeChecks() {
    char oldRoot[MAX_PATH];
    lstrcpyA(oldRoot, saveRoot);
    lstrcpyA(saveRoot, "test-output/wizard-dismiss-saves");
    CreateDirectoryA(saveRoot, 0);
    bool smoke = true, positions = true, hidden = true, bodiesOff = true, once = true,
         configured = true;
    int cases = 0;
    for (int area = 0; area < 5; area++)
        for (int category = 1; category <= 9; category++) {
            int selected[3], boss = wizardDismissPrepareNative(area, category, selected);
            if (boss < 0) {
                configured = false;
                continue;
            }
            Entity &b = entities[boss];
            u64 effect = idnum(b.source->behavior("FinalBossBehaviour")->get("spawn-effect"));
            Object *fx = effectClass(effect);
            int size = fx ? (int)fx->props.num("explosion-size", 1) : 0;
            Vec point[3];
            for (int n = 0; n < 3; n++)
                point[n] = Vec{entities[selected[n]].state.x, entities[selected[n]].state.y};
            u32 before = emittedParticles;
            wizardHurt(b);
            int found[3] = {};
            smoke &= size > 0 && wizardDismissSmokeCountNative(effect) == 3 * size &&
                     emittedParticles >= before + 3 * size;
            for (int i = 0; i < MAX_EFFECT_PARTICLES; i++) {
                EffectParticle &p = effectParticles[i];
                if (!p.definition || p.domain || !p.art || p.art->id != effect)
                    continue;
                bool matched = false;
                for (int n = 0; n < 3; n++)
                    if (absf(p.initialX - point[n].x) < 1 && absf(p.initialY - point[n].y) < 1 &&
                        p.layer == entities[selected[n]].layer) {
                        found[n]++;
                        matched = true;
                    }
                positions &= matched;
            }
            for (int n = 0; n < 3; n++) {
                positions &= found[n] == size;
                hidden &= entities[selected[n]].state.gone == 1;
                bodiesOff &= (!bodies[selected[n]] || !bodies[selected[n]]->IsActive()) &&
                             (!oscillatorProxies[selected[n]] ||
                              !oscillatorProxies[selected[n]]->IsActive());
            }
            u32 after = emittedParticles;
            wizardHurt(b);
            once &= emittedParticles == after;
            cases++;
            if (area == 0 && category == 1) {
                transitionTime = 0;
                captureCase("test-output/wizard-dismiss-smoke.bmp");
            }
        }
    check(
        configured && cases == 45,
        "All9actual Wizard summon categories across all5hits including the final hit enter the dismissal test");
    check(
        smoke,
        "Every live summoned enemy and obstacle emits the authored white spawn smoke when the Wizard is hit including the final hit");
    check(
        positions,
        "All135dismissal puffs originate at each moving summon current actor position and layer rather than its old spawn location");
    check(
        hidden && bodiesOff,
        "Wizard dismissal immediately hides summons and disables both real bodies and oscillator proxies");
    check(
        once,
        "Repeated damage callbacks during Wizard retreat or death never duplicate dismissal smoke");
    int selected[3], boss = wizardDismissPrepareNative(0, 1, selected);
    Entity &b = entities[boss];
    u64 effect = idnum(b.source->behavior("FinalBossBehaviour")->get("spawn-effect"));
    int size = (int)effectClass(effect)->props.num("explosion-size", 1);
    killEnemy(entities[selected[0]]);
    entities[selected[1]].state.gone = 1;
    clearEffects();
    wizardHurt(b);
    check(
        wizardDismissSmokeCountNative(effect) == 2 * size && entities[selected[0]].state.gone == 1,
        "A still-visible squashed summon also becomes smoke while an already hidden member produces no extra puff");
    boss = wizardDismissPrepareNative(0, 1, selected);
    Entity &warningBoss = entities[boss];
    for (int n = 0; n < 3; n++) {
        entities[selected[n]].state.gone = 1;
        wizardMotion.pending[n] = selected[n];
    }
    wizardMotion.pendingCount = 3;
    wizardMotion.shooting = 0;
    wizardMotion.cycleAge = .4f;
    wizardCombatCycle(warningBoss, .1f);
    u64 pre = idnum(warningBoss.source->behavior("FinalBossBehaviour")->get("prespawn-effect"));
    wizardHurt(warningBoss);
    check(
        wizardDismissSmokeCountNative(effect) == 0 && wizardDismissSmokeCountNative(pre) == 0 &&
            wizardMotion.pendingCount == 0,
        "A hit during the warning window cancels unmaterialized summons without inventing dismissal puffs at hidden pool members");
    boss = wizardDismissPrepareNative(0, 1, selected);
    entities[boss].state.timer = 1.99f;
    wizardHurt(entities[boss]);
    check(
        entities[boss].state.hp == 4 && entities[selected[0]].state.gone &&
            wizardDismissSmokeCountNative(effect) == 3 * size,
        "The source-backed combat hit transition has no invented timer1.99 invulnerability gate and dismisses its live summons once");
    boss = wizardDismissPrepareNative(0, 1, selected);
    Entity &contactBoss = entities[boss];
    Entity &bean = entities[playerIndex];
    bean.state.x = contactBoss.state.x;
    bean.state.y = contactBoss.state.y + contactBoss.hit.t - bean.hit.b + .25f;
    bean.state.vx = 0;
    bean.state.vy = -120;
    restorePhysics();
    for (int n = 0; n < 8 && contactBoss.state.hp == 5; n++)
        tick(1 / 120.0f, false, false);
    bool realContact =
        contactBoss.state.hp == 4 && wizardDismissSmokeCountNative(effect) == 3 * size;
    check(
        realContact,
        "An actual Bean head contact through the real Wizard fixture produces all3dismissal puffs through production tick");
    tickEffects(5);
    check(
        realContact && wizardDismissSmokeCountNative(effect) == 0,
        "Dismissal smoke expires through the authored particle lifetime without leaving a persistent summon or white sprite");

    bool shotSmoke = true;
    const int shotSmokeAreas[] = {0, 4};
    for (int area : shotSmokeAreas) {
        boss = wizardDismissPrepareNative(area, 1, selected);
        if (boss < 0) {
            shotSmoke = false;
            continue;
        }
        Entity &shooter = entities[boss];
        const Vec point = v(shooter.state.x - 72, shooter.state.y + 24);
        if (!launchMakerWizardBullet(shooter, point, v(-1, 0), 180, 8)) {
            shotSmoke = false;
            continue;
        }
        ensureShotBodyClass(0);
        wizardHurt(shooter);
        shotSmoke &= wizardDismissSmokeAt(effect, point, shooter.layer, false) &&
                     !shotFlyingNative(bullets[0]) && !shotBodies[0]->IsActive();
    }
    check(shotSmoke, "In 6-1, both a damaging stomp and the final stomp turn live boss shots into smoke");

    boss = wizardDismissPrepareNative(0, 1, selected);
    bool edgeCleared = false;
    if (boss >= 0) {
        Entity &shooter = entities[boss];
        const Rect art = classById(MAKER_CLASS_MALMAGOZ_BULLET)->rect;
        const Vec edge = v(camX + viewW + (art.r - art.l) * .5f - 1, camY + viewH * .5f);
        if (launchMakerWizardBullet(shooter, edge, v(1, 0), 180, 8)) {
            ensureShotBodyClass(0);
            bullets[0].state.timer = 1;
            projectilePostStep();
            const bool partlyVisible = shotFlyingNative(bullets[0]);
            const u32 before = emittedParticles;
            bullets[0].state.x += 2;
            projectilePostStep();
            edgeCleared = partlyVisible && !shotFlyingNative(bullets[0]) &&
                          !shotBodies[0]->IsActive() && emittedParticles == before;
        }
    }
    check(edgeCleared, "A 6-1 shot stays while partly on-screen and releases its body without smoke after leaving the viewport");
    boss = wizardDismissPrepareNative(4, WIZARD_SUMMON_BEETLES, selected);
    bool saved = false, shortcutCleared = false, deathCleared = false;
    if (boss >= 0) {
        Entity &shooter = entities[boss];
        int point = -1;
        float closest = 1e30f;
        for (int i = 0; i < entityCount; i++) {
            const Entity &e = entities[i];
            float distance = absf(e.state.x - wizardArena(shooter));
            if (e.kind == CHECKPOINT && distance < closest) {
                closest = distance;
                point = i;
            }
        }
        if (point >= 0) {
            State &bean = entities[playerIndex].state;
            const State &lamp = entities[point].state;
            bean.x = lamp.x;
            bean.y = lamp.y;
            bean.vx = bean.vy = 0;
            const Vec danger = v(bean.x, bean.y);
            placeWizardSummon(selected[0], danger);
            bool launched = launchMakerWizardBullet(shooter, danger, v(-1, 0), 180, 8);
            wizardMotion.pendingCount = 1;
            wizardMotion.pending[0] = selected[1];
            restorePhysics();
            captureCheckpoint(false);
            saved = launched && !checkpoint.state[selected[0]].gone && !entities[selected[0]].state.gone &&
                    checkpoint.bullets[0].life > 0 && shotFlyingNative(bullets[0]) &&
                    bodies[selected[0]] && bodies[selected[0]]->IsActive();
            auto safelyReturned = [&]() {
                const float dt = 1 / 120.0f;
                int ticks = 0;
                while (respawnBusy(respawnTransition) && ticks++ < 420)
                    tick(dt, false, false);
                bool clear = ticks > 0 && ticks < 420 && !respawnBusy(respawnTransition) &&
                             bullets[0].life == 0 && !shotBodies[0] &&
                             entities[selected[0]].state.gone && !bodies[selected[0]]->IsActive() &&
                             wizardMotion.pendingCount == 0 && shooter.state.hp == 1 &&
                             absf(bean.x - danger.x) < .01f && absf(bean.y - danger.y) < .01f &&
                             wizardDismissSmokeCountNative(effect) == 0;
                tick(dt, false, false);
                return clear && deathTimer == 0;
            };
            keyPressed('S');
            shortcutCleared = safelyReturned();
            restoreCheckpoint();
            die();
            deathCleared = safelyReturned();
        }
    }
    check(saved, "Saving at a 6-1 checkpoint preserves a live summoned enemy and shot over the spawn");
    check(shortcutCleared && deathCleared,
          "The 6-1 checkpoint shortcut and death remove old summons and shots before Bean can be hit again");
    atomicWrite("test-output/wizard-dismiss-results.txt", testLog, lstrlenA(testLog));
    lstrcpyA(saveRoot, oldRoot);
    startStage(0);
    readyTimer = 0;
}
