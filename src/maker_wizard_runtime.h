#pragma once

// Maker actors use the campaign's real bullet bodies and stomp callbacks.
// Their clocks live in State, so checkpoints and retry restore each placement independently.
bool launchMakerWizardBullet(Entity &e, Vec position, Vec direction, float speed, int pool) {
    if (absf(direction.x) + absf(direction.y) < .001f)
        return false;
    int owner = (int)(&e - entities) + 1, live = 0, freeSlot = -1;
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Bullet &b = bullets[i];
        if (b.life > 0)
            live += b.state.active == owner;
        else if (freeSlot < 0)
            freeSlot = i;
    }
    if (freeSlot < 0 || live >= pool)
        return false;
    const Object *shot = classById(MAKER_CLASS_MALMAGOZ_BULLET);
    if (!shot)
        return false;
    Bullet &b = bullets[freeSlot];
    b = {};
    projectileAnimationsNative.binding[freeSlot] = -1;
    b.life = 1;
    b.klass = (int)(shot - classes);
    b.state.active = owner;
    b.state.x = position.x;
    b.state.y = position.y;
    b.state.vx = direction.x * speed;
    b.state.vy = direction.y * speed;
    resetProjectileLaunchContactsNative(freeSlot, owner - 1);
    return true;
}

Vec makerWizardBulletDirection(const Props &p, Vec position, Vec target) {
    Vec direction;
    if (p.num("maker-aim") > .5f) {
        float dx = target.x - position.x, dy = target.y - position.y;
        float length = root(dx * dx + dy * dy);
        direction = length > .001f ? v(dx / length, dy / length) : v(-1, 0);
    } else {
        float angle = p.num("maker-angle", 180) * .017453293f;
        direction = v(bqCos(angle), bqSin(angle));
    }
    if (p.flag("maker-mirror") && p.num("maker-aim") <= .5f)
        direction.x = -direction.x;
    return direction;
}

void updateMakerWizardLauncher(Entity &e, float dt) {
    const Props &p = *e.source->behavior("FinalBossBulletBehaviour");
    State &s = e.state;
    if (!s.active)
        return;
    Vec bean = v(entities[playerIndex].state.x, entities[playerIndex].state.y);
    if (absf(bean.x - s.x) > p.num("maker-range-x", 288) ||
        absf(bean.y - s.y) > p.num("maker-range-y", 160)) {
        s.timer = 0;
        return;
    }
    const float delay = s.active == 1 ? p.num("maker-delay") : p.num("maker-interval", 1.5f);
    s.timer = minf(delay, s.timer + dt);
    Vec position = v(s.x, s.y);
    if (s.timer >= delay &&
        launchMakerWizardBullet(e, position, makerWizardBulletDirection(p, position, bean),
                                p.num("speed", 180), 8)) {
        s.timer = 0;
        s.active = p.flag("maker-repeat") ? 2 : 0;
    }
}


void cueMakerWizardAttack(Entity &e, int cycle) {
    MakerWizardVisual &visual = e.makerWizardVisual;
    bool recentlyCued = visual.cue && e.state.timer - visual.cueTime < .5f;
    visual.cue = cycle % 3 + 1;
    visual.cueTime = e.state.timer;
    if (!recentlyCued)
        sound(cycle % 2 ? "malmo-laugh1" : "malmo-laugh2");
}

Vec wizardSpawnOffset(int category, int ordinal);

Vec makerWizardSummonPoint(const Entity &boss, int group, int ordinal, bool mirror) {
    const Vec offset = wizardSpawnOffset(group, ordinal);
    const float firstX = wizardSpawnOffset(group, 0).x;
    const float lastX = wizardSpawnOffset(group, WIZARD_SUMMON_GROUP_SIZE - 1).x;
    const float viewLeft = clamp(camX, 0, current.size.x);
    const float viewRight = clamp(camX + viewW, viewLeft, current.size.x);
    const float margin = minf(24, (viewRight - viewLeft) * .125f);
    float left = viewLeft + margin, right = viewRight - margin;
    // Keep the group in front of Malmagoz, and compress its spacing in narrow viewports.
    const float middle = (left + right) * .5f;
    if (mirror)
        left = clamp(boss.state.x + 28, left, middle);
    else
        right = clamp(boss.state.x - 28, middle, right);
    const float scale = minf(1, (right - left) / maxf(1, lastX - firstX));
    const float x = (left + right) * .5f + (mirror ? -1 : 1) * scale *
                    (offset.x - (firstX + lastX) * .5f);
    const float y = clamp(camY + viewH * .5f + offset.y, 24, current.size.y - 24);
    return v(x, y);
}

void prepareMakerWizardSummon(Entity &boss, const Props &p, bool mirror) {
    const int parent = (int)(&boss - entities);
    const int fixed = makerWizardSummonGroup(p);
    int members[WIZARD_SUMMON_SPIKES + 1][WIZARD_SUMMON_GROUP_SIZE] = {};
    int ordinals[WIZARD_SUMMON_SPIKES + 1] = {};
    u32 readyGroups = 0;
    for (int i = 0; i < entityCount; i++) {
        const Entity &e = entities[i];
        const int group = e.makerSummonGroup;
        if (!group || e.parent != parent || (fixed && group != fixed))
            continue;
        const int ordinal = ordinals[group]++;
        if (e.state.gone && !killableDeathVisibleNative(e)) {
            members[group][ordinal] = i + 1;
            readyGroups |= 1u << group;
        }
    }

    MakerWizardVisual &visual = boss.makerWizardVisual;
    visual.summonCount = 0;
    int choices[WIZARD_SUMMON_SPIKES], count = 0;
    for (int group = WIZARD_SUMMON_BATS; group <= WIZARD_SUMMON_SPIKES; group++)
        if (readyGroups & (1u << group))
            choices[count++] = group;
    if (!count)
        return;
    const int group = choices[count > 1 ? sourceRandomWord() % count : 0];
    for (int ordinal = 0; ordinal < WIZARD_SUMMON_GROUP_SIZE; ordinal++) {
        if (members[group][ordinal]) {
            const int slot = visual.summonCount++;
            visual.summonMembers[slot] = members[group][ordinal] - 1;
            visual.summonPoints[slot] = makerWizardSummonPoint(boss, group, ordinal, mirror);
        }
    }
}

void placeWizardSummon(int index, Vec point) {
    Entity &e = entities[index];
    e.state = initialState[index];
    e.state.gone = 0;
    e.state.active = 1;
    e.state.x = e.originX = point.x;
    e.state.y = e.originY = point.y;
    e.state.timer = 0;
    e.state.vx = e.state.vy = 0;
    resetNativeMotion(index);
    // Enemy::Spawn places the bat at the bottom of its orbit, on the smoke.
    if (e.orbit) {
        e.originY = point.y + e.radius;
        positionNativeOrbit(e);
    }
    if (e.walk)
        resetWalkNative(e);
    if (bodies[index]) {
        b2Body &body = *bodies[index];
        body.SetTransform(b2Vec2(e.state.x * metres, e.state.y * metres), nativePhysicsAngle(e));
        body.SetLinearVelocity(b2Vec2_zero);
        body.SetAngularVelocity(0);
        body.SetAwake(true);
    }
    if (oscillatorProxies[index]) {
        b2Body &proxy = *oscillatorProxies[index];
        proxy.SetTransform(bodies[index]->GetPosition(), bodies[index]->GetAngle());
        proxy.SetLinearVelocity(bodies[index]->GetLinearVelocity());
        proxy.SetAngularVelocity(0);
        proxy.SetAwake(true);
    }
}

void stopMakerWizardPrespawn(const Props &p, int index) {
    const u64 effect = idnum(p.get("prespawn-effect"));
    const BurstEmittersNative &scene = burstEmittersNative[0];
    for (int i = 0; i < scene.count; i++)
        if (scene.emitters[i].klass == effect && scene.emitters[i].instance == -index - 1) {
            for (EffectParticle &particle : effectParticles)
                if (particle.definition && particle.domain == 0 && particle.emitter == i)
                    particle.definition = 0;
            return;
        }
}

void cancelMakerWizardSummon(Entity &boss, const Props &p) {
    MakerWizardVisual &visual = boss.makerWizardVisual;
    for (int i = 0; i < visual.summonCount; i++)
        stopMakerWizardPrespawn(p, visual.summonMembers[i]);
    visual.summonCount = 0;
}

void emitMakerWizardSummonSmoke(const Props &p, int index, bool mirror) {
    const Entity &e = entities[index];
    emitWizardDismissalPuff(p, v(e.state.x, e.state.y), e.layer, index, mirror);
}

void dismissMakerWizardSummon(const Props &p, int index, bool mirror) {
    emitMakerWizardSummonSmoke(p, index, mirror);
    entities[index].state.gone = 1;
    if (bodies[index])
        bodies[index]->SetActive(false);
    if (oscillatorProxies[index])
        oscillatorProxies[index]->SetActive(false);
}

void dismissMakerWizardAttacks(Entity &boss, const Props &p, bool mirror) {
    cancelMakerWizardSummon(boss, p);
    const int parent = (int)(&boss - entities);
    for (int i = 0; i < entityCount; i++) {
        const Entity &e = entities[i];
        if (e.makerSummonGroup && e.parent == parent &&
            (!e.state.gone || killableDeathVisibleNative(e)))
            dismissMakerWizardSummon(p, i, mirror);
    }
    for (int i = 0; i < MAX_PROJECTILES; i++)
        if (bullets[i].life > 0 && bullets[i].state.active == parent + 1)
            dismissWizardProjectile(i);
}

bool makerWizardSummonInsideTerrain(Rect hit) {
    const Vec midpoint = center(hit);
    b2AABB bounds;
    bounds.lowerBound.Set(hit.l, hit.b);
    bounds.upperBound.Set(hit.r, hit.t);
    int winding = 0;
    for (int i = 0; i < current.geometryCount; i++) {
        const Geometry &g = current.geometry[i];
        if (g.kind == 2 || g.count < 3)
            continue;
        for (int edge = 0, previous = g.count - 1; edge < g.count; previous = edge++) {
            const Vec a = g.points[previous], b = g.points[edge];
            if ((a.y > midpoint.y) != (b.y > midpoint.y)) {
                float x = a.x + (midpoint.y - a.y) * (b.x - a.x) / (b.y - a.y);
                if (x > midpoint.x)
                    winding += b.y > a.y ? 1 : -1;
            }
            if (maxf(a.x, b.x) < hit.l || minf(a.x, b.x) > hit.r ||
                maxf(a.y, b.y) < hit.b || minf(a.y, b.y) > hit.t)
                continue;
            if (a.x >= hit.l && a.x <= hit.r && a.y >= hit.b && a.y <= hit.t)
                return true;
            b2RayCastInput input;
            input.p1.Set(a.x, a.y);
            input.p2.Set(b.x, b.y);
            input.maxFraction = 1;
            b2RayCastOutput output;
            if (bounds.RayCast(&output, input))
                return true;
        }
    }
    // Terrain is a chain of edges, so fixture overlaps alone miss a summon wholly inside
    // a wall. Signed winding counts outer loops and cancels clockwise air holes.
    return winding != 0;
}

bool makerWizardSummonInsideWall(int index) {
    Rect hit = hitRect(entities[index]);
    // Leave usual resting/touching contacts alive, including Box2D's polygon skin.
    hit.l += .75f;
    hit.r -= .75f;
    hit.b += .75f;
    hit.t -= .75f;
    if (hit.l >= hit.r || hit.b >= hit.t)
        return false;
    if (makerWizardSummonInsideTerrain(hit))
        return true;

    b2Body *body = bodies[index];
    if (!body)
        return false;
    b2Fixture *main = body->GetFixtureList();
    while (main && main->IsSensor())
        main = main->GetNext();
    if (!main)
        return false;

    b2AABB bounds;
    bounds.lowerBound.Set(hit.l * metres, hit.b * metres);
    bounds.upperBound.Set(hit.r * metres, hit.t * metres);
    b2PolygonShape interior;
    interior.SetAsBox((hit.r - hit.l) * .5f * metres, (hit.t - hit.b) * .5f * metres);
    interior.m_radius = 0;
    b2Transform transform;
    const Vec c = center(hit);
    transform.Set(b2Vec2(c.x * metres, c.y * metres), 0);
    b2ContactFilter filter;
    for (int i = 0; i < entityCount; i++) {
        b2Body *wall = bodies[i];
        if (i == index || !solid(entities[i]) || !wall || !wall->IsActive())
            continue;
        for (b2Fixture *f = wall->GetFixtureList(); f; f = f->GetNext())
            if (!f->IsSensor() && f->GetUserData() != (void *)2 &&
                b2TestOverlap(bounds, f->GetAABB(0)) && filter.ShouldCollide(main, f) &&
                b2TestOverlap(&interior, 0, f->GetShape(), 0, transform, wall->GetTransform()))
                return true;
    }
    return false;
}

void summonMakerWizardEnemy(const Props &p, int index, Vec point, bool mirror) {
    stopMakerWizardPrespawn(p, index);
    placeWizardSummon(index, point);
    if (makerWizardSummonInsideWall(index)) {
        dismissMakerWizardSummon(p, index, mirror);
        return;
    }
    Entity &e = entities[index];
    e.jumperAnimation = {};
    e.fishAnimation = {};
    if (e.walk)
        nativeWalkDirection(e, !mirror, true);
    emitMakerWizardSummonSmoke(p, index, mirror);
}

void updateMakerWizardSummon(Entity &e, const Props &p, float previous, bool mirror) {
    const float interval = p.num("maker-summon-interval", 6);
    const float windup = .75f;
    State &s = e.state;
    MakerWizardVisual &visual = e.makerWizardVisual;
    const int cycle = (int)((s.timer + windup) / interval);
    if (cycle > (int)((previous + windup) / interval)) {
        prepareMakerWizardSummon(e, p, mirror);
        if (visual.summonCount)
            cueMakerWizardAttack(e, cycle);
    }
    if (!visual.summonCount)
        return;

    const float launchTime = cycle * interval;
    if (s.timer >= launchTime) {
        for (int i = 0; i < visual.summonCount; i++)
            summonMakerWizardEnemy(p, visual.summonMembers[i], visual.summonPoints[i], mirror);
        visual.summonCount = 0;
        return;
    }

    Object *effect = effectClass(idnum(p.get("prespawn-effect")));
    if (!effect)
        return;
    const float rate = effect->props.num("particles-per-second");
    const float begin = launchTime - windup;
    const int count = (int)((s.timer - begin) * rate) - (int)(maxf(0, previous - begin) * rate);
    if (count > 0)
        for (int i = 0; i < visual.summonCount; i++)
            emitMakerWizardEffect(effect->id, visual.summonPoints[i], e.layer, count,
                                  visual.summonMembers[i], mirror);
}

void updateMakerWizard(Entity &e, float dt) {
    const Props &p = *e.source->behavior("FinalBossBehaviour");
    State &s = e.state;
    float previous = s.timer;
    s.timer += dt;
    if (s.active == 4) {
        if (s.timer >= .6f)
            s.gone = 1;
        return;
    }
    s.aux = maxf(0, s.aux - dt);
    bool mirror = p.flag("maker-mirror");
    if (s.active == 2) {
        s.active = 1;
        const Props &bean = *entities[playerIndex].physics;
        nativeMegaJumpRequest((int)(&e - entities), v(mirror ? .75f : -.75f, .55f),
                              bean.num("gravity", -400), bean.num("jump-height", 74), 0, 350);
        if (!p.flag("maker-invincible") && s.aux <= 0) {
            s.hp--;
            s.aux = .65f;
            dismissMakerWizardAttacks(e, p, mirror);
            sound(s.hp ? "malmo-hurt" : "malmo-death");
            if (!s.hp) {
                s.active = 4;
                s.timer = 0;
                e.makerWizardVisual = {};
                emitMakerWizardEffect(idnum(p.get("death-effect")), v(s.x, s.y), e.layer, -1,
                                      (int)(&e - entities), mirror);
                return;
            }
        }
    }

    const float width = current.size.x, height = current.size.y;
    float minX = minf(64, width * .5f), maxX = width - minX;
    float mapEdge = mirror ? minX : maxX;
    float viewEdge = mirror ? camX + 64 : camX + viewW - 64;
    float targetX = absf(s.x - mapEdge) <= .25f ? mapEdge : clamp(viewEdge, minX, maxX);
    float bottom = minf(80, height * .5f), top = maxf(bottom, height - 90);
    float targetY = clamp(camY + viewH * .5f + p.num("maker-height") -
                              bqSin(s.timer * 6.2831853f / p.num("maker-period", 12)) *
                                  p.num("maker-hover", 80),
                          bottom, top);
    float speed = p.num("maker-chase", 220);
    s.x = clamp(approach(s.x, targetX, minf(speed, absf(targetX - s.x) * 8) * dt), minX, maxX);
    if (targetX == mapEdge && absf(s.x - mapEdge) <= .25f)
        s.x = mapEdge;
    s.y = clamp(approach(s.y, targetY, minf(speed, absf(targetY - s.y) * 8) * dt), bottom, top);
    s.vx = s.vy = 0;

    bool visible = s.x >= camX && s.x <= camX + viewW && s.y >= camY && s.y <= camY + viewH;
    if (!visible || s.aux > 0) {
        cancelMakerWizardSummon(e, p);
        return;
    }
    if (p.flag("maker-summon", true))
        updateMakerWizardSummon(e, p, previous, mirror);
    if (!p.flag("maker-fire", true))
        return;

    float interval = maxf(.5f, p.num("maker-interval", 2.5f));
    int cue = (int)((s.timer + .5f) / interval);
    if (cue > (int)((previous + .5f) / interval))
        cueMakerWizardAttack(e, cue);
    int shot = (int)(s.timer / interval);
    if (shot <= (int)(previous / interval))
        return;

    if (!e.makerWizardVisual.cue || s.timer - e.makerWizardVisual.cueTime > .55f)
        cueMakerWizardAttack(e, shot);
    bool front = shot % 2 == 0;
    WizardArmMotion arm = wizardArmInitial();
    arm.clock = s.timer;
    Vec hand = wizardArmPose(v(s.x, s.y), front, e.makerWizardVisual.summonCount ? 2 : 1, arm).hand;
    if (mirror)
        hand.x = 2 * s.x - hand.x;
    State &bean = entities[playerIndex].state;
    Vec aim = wizardHandAim(hand, v(bean.x, bean.y));
    if (launchMakerWizardBullet(e, hand, aim, p.num("maker-speed", 180), 8)) {
        e.makerWizardVisual.shotTime = s.timer;
        e.makerWizardVisual.shotHand = front ? 2 : 1;
        e.makerWizardVisual.recoilDirection = aim;
    }
}
