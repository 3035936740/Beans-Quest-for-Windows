#pragma once

// Custom-course run flags shared with campaign code. The maker implementation is included after
// interface.h; campaign paths only consult these flags and the forward-declared hooks.
struct MakerRunState {
    bool active;    // the running stage was baked from a custom course
    bool testing;   // launched from the editor; leaving the stage returns there
    bool verifying; // launched from the course start, so a clear verifies the course
    int slot;
    int recordJumps; // best clear used for the HUD jump target, 0 while uncleared
};

MakerRunState makerRun;

enum MakerPotionForm { POTION_EMILIO, POTION_BEAN, POTION_MARIA };
const u64 MAKER_CLASS_MARIA = 708770993612ULL;

MakerPotionForm makerPotionTarget(const Object &potion) {
    float form = potion.props.num("maker-potion-form");
    return form == POTION_BEAN ? POTION_BEAN : form == POTION_MARIA ? POTION_MARIA : POTION_EMILIO;
}

bool makerCheckpointSideways(float angle) {
    return angle == 90 || angle == 270;
}

Rect makerCheckpointStrip(Vec point, Vec size, float angle) {
    if (makerCheckpointSideways(angle))
        return Rect{0, point.y - 16, size.x, point.y + 16};
    return Rect{point.x - 16, 0, point.x + 16, size.y};
}

const u64 MAKER_CLASS_MALMAGOZ = 489958974619ULL;
const u64 MAKER_CLASS_MALMAGOZ_BULLET = 537747635566ULL;
const u64 MAKER_CLASS_BLUE_BEETLE = 14264481342587988014ULL;
enum WizardSummonGroup {
    WIZARD_SUMMON_RANDOM,
    WIZARD_SUMMON_BATS,
    WIZARD_SUMMON_BEETLES,
    WIZARD_SUMMON_BIRDS,
    WIZARD_SUMMON_FISH,
    WIZARD_SUMMON_FROGS,
    WIZARD_SUMMON_HOPPERS,
    WIZARD_SUMMON_SPIDERS,
    WIZARD_SUMMON_TURTLES,
    WIZARD_SUMMON_SPIKES
};

const int WIZARD_SUMMON_GROUP_SIZE = 3;
const float WIZARD_SUMMON_SPIKE_LIFE = 2.5f;
const u64 MAKER_CLASS_SEESAW = 17963251161137489403ULL;
const u64 MAKER_CLASS_SPINNER = 949589400903ULL;

bool makerPivotPlatform(u64 klass) {
    return klass == MAKER_CLASS_SEESAW || klass == MAKER_CLASS_SPINNER;
}

void makerLoadCurrentLevel();
void makerRecordClear();
void makerExitPlay();
void makerUnlock();

// Custom weather is screen-relative. Side-emitted petals/sand must start beside the
// visible window, not at the edge of the much wider course or an oversized fixed view.
Rect makerWeatherEmitterRect(const Object &source, float width, float height) {
    if (source.klass == 697074819893ULL)
        return Rect{0, 0, width, minf(32, height)}; // Birds rise from a shallow lower strip.
    if (source.klass == 10170490229994225569ULL)
        return Rect{0, 0, width, height}; // Stationary stars span the visible sky.
    return Rect{-32, -32, width + 32, height + 32};
}
