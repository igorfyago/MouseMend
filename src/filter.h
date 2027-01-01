// filter.h : the filtering rules. No Windows dependency, so the rules can be
// unit tested by feeding them event sequences with made-up clock values.
//
// Three rules, each of which can be switched off:
//
//   C1  re-press guard    A press that follows the release of the same button
//                         sooner than bounceMs is the switch re-closing by
//                         itself. The press and its release are dropped.
//                         Nothing is delayed and nothing is sent.
//
//   C2  hold bridge       A release is held back for holdMs. If the button is
//                         pressed again inside that time the switch only
//                         opened for an instant, so neither event is shown to
//                         applications and the button stays down for them.
//                         Costs holdMs of delay on every release of that
//                         button, so it is set per button and off by default.
//
//   W1  reversal guard    The direction of the wheel is remembered, however
//                         long ago the last tick was: a hand turns a wheel
//                         round rarely, a worn encoder misreads a step often.
//                         A tick against that direction is held back until the
//                         next tick says what it was. The same way again: the
//                         hand really turned, both are delivered, and the new
//                         direction is the one remembered from then on. The
//                         old way: the held tick was a misread step, and it is
//                         delivered turned round (wheelFlip) or dropped; but
//                         if the held tick came reverseMs or more after the
//                         stroke, a hand may have made it and the next tick
//                         may be the misread, so with wheelResend both wait
//                         for a third tick, which decides (see W2).
//                         Nothing in time: a tick that came sooner than
//                         reverseMs after the last one (no hand turns a wheel
//                         round that fast) is a misread, turned round (or
//                         dropped) after confirmMs, and lends the next tick no
//                         direction; a later one is dropped after turnMs and
//                         the direction stays, though the next tick, whenever
//                         it comes, still counts as its second. So one notch
//                         back and forth is lost: that is the price.
//                         What it does not catch: two misreads with one right
//                         tick between them look exactly like a turn whose
//                         second notch was misread, and the third tick decides
//                         for the turn. On the recordings this was built from
//                         that shape was a turn 15 times for every once it was
//                         two misreads (misreads came at fixed places of the
//                         wheel, never two ticks apart).
//                         turnMs 0 is the rule before: only a tick sooner than
//                         reverseMs is judged, and after a pause every stroke
//                         starts fresh.
//
//   W2  first ticks       The first tick of a stroke (nothing for reverseMs or
//                         longer) that goes the remembered way, or that has no
//                         direction to be checked against, waits up to firstMs
//                         for the second. If they agree both are delivered. If
//                         they disagree one of the two was misread, so both
//                         wait for a third tick (confirmMs with turnMs on, else
//                         firstMs), and the odd one out is turned round or
//                         dropped. With no third tick the remembered direction
//                         decides. A lone first tick is delivered as it came,
//                         firstMs late. 0 switches this off.
//                         The first tick since the program started has nothing
//                         to go by: with turnMs on it waits the longer of
//                         confirmMs and firstMs, and if the first two disagree
//                         with no third tick, neither goes out. (turnMs 0: both
//                         are delivered as they came.)
//
// Known limits, both rare and measured as such:
//   - With nothing sent (wheelResend off), the first tick since the program
//     started is not held, so it becomes the remembered direction unchecked.
//     If it was misread and the hand's next notch came within reverseMs, that
//     notch is taken as a misread too, and a later misread can then go out
//     the wrong way. It takes two misreads in the first few ticks: in a model
//     of single misreads, under one start in a thousand.
//   - Ticks that flush() forgets (the guard switched off, a setting changed)
//     leave no record, so the counts on the page do not show them.
//
// Why turning a tick round is sound, measured on the mouse this was built for
// (1270 ticks, 84 of them the wrong way): strokes with a wrong tick have the
// same number of ticks in total as strokes without one, and the gap around a
// wrong tick is two normal spacings. The wrong tick stands where a right one
// is missing. At the start of a stroke the wrong one was the first tick 11
// times and the second 4 times, which is why two ticks cannot settle it.
//
// Why the direction is remembered without a time limit, measured on the same
// mouse (one-way scroll tests, 4100 ticks): turned slowly, notch by notch, the
// wheel misread 8 to 12% of its steps, against 3 to 7% when turned fast. Every
// one of the 204 misreads was a single tick, and in slow scrolling they came at
// the normal spacing of the notches (40 to 150 ms), so no time window can tell
// them from a turn of the hand. What tells them apart is the next tick. A
// misread was the first tick after a pause often enough (seconds long) that
// the direction from before the pause is worth keeping.
//
// Sending ticks is a switch of its own (wheelResend), off by default. A tick
// this program holds back is still seen by programs that read raw input
// (measured: the hook cannot hide it from them), and a tick it sends is seen
// by them too. So whenever it sends one, those programs get it twice, or get
// the wrong one and the right one. With wheelResend off the program never
// sends a wheel tick: a misread tick is dropped, a held tick of a real turn is
// dropped as well (that notch is lost), and the first tick of a stroke is not
// held. Programs that read raw input then simply see the mouse as it is.
//
//   B   press bounce      A press shorter than blipMs is not a finger (the
//                         shortest press measured from a hand was 40 ms): the
//                         switch touched and opened again on the way down. Its
//                         release is held for blipMs, or for C1's re-press
//                         window if that is longer (C1 would drop the finger's
//                         press inside it), and a re-press inside that time
//                         continues the same press. Without this,
//                         C1 keeps the blip and drops the finger's real press
//                         behind it. Releases of real presses are never held.
//                         5 ms by default since 1.1.1 (it was 20): a bouncing
//                         switch touches for 1 to 2 ms (the Rival 500's right
//                         button: 1.4 ms), but a mouse that plays its own
//                         macros clicks for 10 to 20 ms, and holding those
//                         releases put them after the macro's Alt, Shift or
//                         Ctrl release, so the click lost its modifier.
//
// All times are milliseconds on one monotonic clock, read when the event
// reached us. That clock is fine grained but it runs late whenever our thread
// was kept waiting, and two late readings can make a long gap look short. So
// every event may also carry the stamp Windows gave it on its own coarse clock
// (steps of about 16 ms). The coarse stamp never causes a block. It can only
// veto one: if it says the gap was clearly long, the event passes.
//
// Contract: before handing in an event with time t, the caller runs tick()
// until it returns false for that same t. That way anything whose time ran out
// is settled first and the event is judged against a clean state.
#pragma once
#include <cstdint>
#include <limits>

namespace fbw {

constexpr int kButtons = 5;
enum Button : int { Left = 0, Right = 1, Middle = 2, X1 = 3, X2 = 4 };

// One step of the coarse system clock, rounded up.
constexpr double kCoarseStepMs = 16;

enum class Verdict : uint8_t {
    Passed = 0,          // delivered unchanged
    BouncePress,         // C1: press too soon after a release, dropped
    BounceRelease,       // C1: the release that belongs to a dropped press
    HeldRelease,         // C2: release held back, fate not known yet
    BridgedPress,        // C2: re-press that cancelled a held release, dropped
    WheelHeld,           // W1: reversed tick held back, fate not known yet
    ExtraRelease,        // C2: a second release while one is already held, dropped
    WheelFirst,          // W2: first tick of a stroke held back, fate not known yet
};

// What became of an event that was held back.
enum class Settled : uint8_t {
    None = 0,
    ReleaseEmitted,      // C2: the held release was sent late
    ReleaseBridged,      // C2: the held release was cancelled by a re-press
    WheelConfirmed,      // W1: a tick against the stroke was sent late: the next tick agreed, the turn was real
    WheelDropped,        // the held tick was dropped
    WheelFlipped,        // the held tick was sent turned round: the next tick showed it was misread
    WheelLate,           // W2: nothing followed the first tick, so it was sent as it came
    WheelStarted,        // W2: the second tick agreed with the first, which was then sent
    WheelTurnLost,       // W1: the next tick agreed, the turn was real, but its held first notch was dropped: this program may not send ticks
};

struct Config {
    bool   clickGuard = true;
    // 0 switches C1 off for that button. The owner's own hand goes down to 30 ms.
    // The wheel button gets 150 (since 1.1.2). Its switch bounces longer: on
    // the Rival 500 the false second press came 8 to 50 ms after letting go.
    // And nobody this was built for double clicks the wheel on purpose: his
    // own quick second presses (75 to 150 ms) were to be dropped as well.
    double bounceMs[kButtons] = {20, 20, 150, 20, 20};
    double holdMs[kButtons] = {0, 0, 0, 0, 0};          // 0 switches C2 off for that button
    double unDragMs = 0;        // opt-in, left button with recent motion only
    double blipMs = 5;          // B: a press shorter than this is a bounce, its release is held this long; 0 is off
    bool   wheelGuard = true;
    double reverseMs = 70;      // W1: a turn this soon after the last tick cannot be a hand
    double confirmMs = 200;     // W1: how long such a tick waits for one that agrees, then it is turned round (see keepSane)
    double turnMs = 1000;       // W1: how long a later tick against the remembered direction waits for one that agrees, then it is dropped; 0: no direction is remembered
    double firstMs = 40;        // W2: how long the first tick of a stroke waits, 0 is off (only with wheelResend)
    bool   wheelFlip = true;    // a tick shown to be misread is turned round, not dropped (only with wheelResend)
    bool   wheelResend = false; // the program may send wheel ticks itself (see above)
};

// Settings that would make the rules worse than no rules are pulled back.
// A suspect wheel tick must wait at least as long as the window that made it
// suspect: with a shorter wait, a slow real turn (notches spaced between the
// two windows) is turned round notch after notch, because each held notch
// times out before the next one confirms it and restarts the old stroke. And
// a tick that may be a hand waits at least as long as one that cannot be.
inline void keepSane(Config* c) {
    if (c->confirmMs < c->reverseMs) c->confirmMs = c->reverseMs;
    if (c->turnMs > 0 && c->turnMs < c->confirmMs) c->turnMs = c->confirmMs;
}

// Settings saved before 1.1.1 (they carry no settingsVersion) hold the old
// default press bounce window, 20 ms. Moved to the new default, 5, once: see B
// above. Any other value stays; a 20 picked by hand cannot be told from the
// old default and moves too. True if it moved.
inline bool upgradeFromBefore111(Config* c) {
    if (c->blipMs != 20) return false;
    c->blipMs = 5;
    return true;
}

// Settings saved before 1.1.2 (settingsVersion under 3) hold the old default
// re-press window for the wheel button, 20 ms. Moved to the new default, 150,
// once. Any other value stays; a 20 picked by hand moves too. True if it moved.
inline bool upgradeFromBefore112(Config* c) {
    if (c->bounceMs[Middle] != 20) return false;
    c->bounceMs[Middle] = 150;
    return true;
}

// The settingsVersion this program writes. Settings saved with an older one
// get each step after it, once. Returns which steps changed something:
// bit 0 the 1.1.1 step, bit 1 the 1.1.2 step.
constexpr int kSettingsVersion = 3;
inline int upgradeSettings(int savedVersion, Config* c) {
    int moved = 0;
    if (savedVersion < 2 && upgradeFromBefore111(c)) moved |= 1;
    if (savedVersion < 3 && upgradeFromBefore112(c)) moved |= 2;
    return moved;
}

// The stamp Windows put on an event, on its coarse millisecond clock.
struct Stamp {
    bool     known = false;
    uint32_t ms = 0;
};

// Something the caller has to send into the system itself.
struct Emit {
    enum Kind : uint8_t { ButtonUp, Wheel } kind = ButtonUp;
    int button = 0;      // ButtonUp
    int delta = 0;       // Wheel
};

struct Outcome {
    bool    block = false;                // swallow the incoming event
    Verdict verdict = Verdict::Passed;
    double  gapMs = -1;                   // the gap the rule looked at, -1 if none
    bool    vetoed = false;               // the fine clock said block, the coarse clock said no
    bool    adaptive = false;             // UnDrag began or joined a pending release
    Settled settled = Settled::None;      // an earlier held event was decided
    bool    hasEmit = false;              // send `emit` as well as letting this one through
    Emit    emit;
    bool    hasEmit2 = false;             // and `emit2` after it (two ticks waited for a third)
    Emit    emit2;
};

class Filter {
public:
    // Swaps the thresholds. What the buttons and the wheel are doing right now
    // is kept. The caller flushes first, so nothing is being held at this point.
    void configure(const Config& c) { cfg_ = c; }
    const Config& config() const { return cfg_; }

    bool pendingDrag(int b) const {
        return b == Left && btn_[Left].pendingUp && btn_[Left].dragDevice;
    }

    bool otherDragDevice(int b, uint8_t exactDevice) const {
        return pendingDrag(b) && btn_[Left].dragDevice != exactDevice;
    }

    // Two callbacks can reach the thread together after a stall. A coarse
    // stamp can disprove a short pause, never authorize one.
    bool lateDragPress(int b, Stamp sys) const {
        return pendingDrag(b) && coarseGapAtLeast(btn_[Left].lastUpSys, sys,
                                                   btn_[Left].dragWaitMs + kCoarseStepMs);
    }

    Outcome button(int b, bool down, double t, Stamp sys = Stamp{},
                   uint8_t exactDevice = 0, bool movingDrag = false, bool earlyDrag = false) {
        Outcome o;
        if (b < 0 || b >= kButtons) return o;
        Btn& s = btn_[b];

        if (down) {
            if (s.hasUp) o.gapMs = t - s.lastUp;
            s.isolatedPress = b == Left && exactDevice && !s.appDown && !s.pendingUp &&
                              !s.swallow && (!s.hasUp || o.gapMs >= 300);
            if (s.pendingUp) {
                // C2: the app still believes the button is down. Keep it that way.
                o.adaptive = s.dragDevice != 0;
                s.pendingUp = false;
                o.block = true;
                o.verdict = Verdict::BridgedPress;
                o.settled = Settled::ReleaseBridged;
            } else if (s.appDown) {
                // A second press without a release in between. Not ours to judge.
                s.swallow = false;
            } else if (cfg_.clickGuard && s.hasUp && (t - s.lastUp) < cfg_.bounceMs[b]
                       && !(s.lastDevice && exactDevice && s.lastDevice != exactDevice)) {
                if (coarseGapAtLeast(s.lastUpSys, sys, cfg_.bounceMs[b] + kCoarseStepMs)) {
                    o.vetoed = true;
                    s.appDown = true;
                    s.swallow = false;
                } else {
                    s.swallow = true;
                    o.block = true;
                    o.verdict = Verdict::BouncePress;
                }
            } else {
                s.appDown = true;
                s.swallow = false;
            }
            s.lastDown = t;
            s.lastDevice = exactDevice;
            // Only a verified UnDrag join can continue an already qualified
            // hold. A normal press, bounce, or fixed delay starts fresh.
            s.resumedDrag = o.adaptive;
            s.hasDown = true;
            return o;
        }

        if (s.hasDown) o.gapMs = t - s.lastDown;
        // A duplicate up cannot move the original adaptive deadline or
        // replace its system stamp for the next press's timing check.
        if (!pendingDrag(b)) {
            s.lastUp = t;               // always, also for a release that is dropped or held
            s.lastUpSys = sys;
            s.hasUp = true;
        }
        if (s.swallow) {
            s.swallow = false;
            o.block = true;
            o.verdict = Verdict::BounceRelease;
        } else if (s.pendingUp) {
            // A second release while one is already waiting. The one that is
            // waiting keeps its time; this one adds nothing.
            o.block = true;
            o.verdict = Verdict::ExtraRelease;
        } else if (!s.appDown) {
            // Release of a press the app never saw from us (tool started mid press).
        } else {
            double hold = holdFor(b, s, t);
            if (b == Left && exactDevice && exactDevice == s.lastDevice &&
                cfg_.unDragMs > hold && cfg_.unDragMs <= 48) {
                const double age = t - s.lastDown;
                const bool normal = movingDrag && (s.resumedDrag || age >= 120);
                // Only protect a fresh moving press where C1 would otherwise
                // discard the return. Do not extend an existing fixed hold.
                const bool early = earlyDrag && s.isolatedPress && !s.resumedDrag &&
                    age >= 5 && age <= 65 && cfg_.clickGuard && cfg_.bounceMs[Left] > 0 &&
                    cfg_.holdMs[Left] == 0;
                double wait = cfg_.unDragMs;
                if (!normal && early) {
                    if (wait > 20) wait = 20;
                    if (wait > cfg_.bounceMs[Left]) wait = cfg_.bounceMs[Left];
                }
                if ((normal || early) && wait > hold) {
                    hold = wait;
                    s.dragWaitMs = wait;
                    o.adaptive = true;
                }
            }
            if (hold <= 0) {
                s.appDown = false;
                return o;
            }
            s.dragDevice = o.adaptive ? exactDevice : 0;
            s.pendingUp = true;
            s.upDeadline = t + hold;
            o.block = true;
            o.verdict = Verdict::HeldRelease;
        }
        return o;
    }

    Outcome wheel(int delta, double t, Stamp sys = Stamp{}) {
        Outcome o;
        if (delta == 0) return o;
        const int dir = delta > 0 ? 1 : -1;
        if (hasDir_) o.gapMs = t - lastAccept_;

        if (!cfg_.wheelGuard) {
            held_ = Held::None;
            accept(dir, t, sys);
            return o;
        }
        // The caller ran tick() first, so whatever is held is still inside
        // its window, and this tick settles it or joins it.
        if (held_ == Held::Reversal) {
            if (dir == sign(heldDelta_)) {
                // Two ticks in a row against the stroke: the turn was real.
                // Its first notch goes out late, or not at all when this
                // program may not send ticks.
                held_ = Held::None;
                if (cfg_.wheelResend) {
                    o.settled = Settled::WheelConfirmed;
                    send(&o, heldDelta_);
                } else {
                    o.settled = Settled::WheelTurnLost;
                    settledDelta_ = heldDelta_;
                }
                accept(dir, t, sys);
                return o;
            }
            if (heldSlow_ && cfg_.wheelResend) {
                // A hand may have made the held tick (it came after a pause),
                // and then this one is the misread. One of the two is wrong,
                // and a third tick says which.
                held_ = Held::Pair;
                pairTurn_ = true;
                heldDelta2_ = delta;
                heldAt2_ = t;
                heldSys2_ = sys;
                o.block = true;
                o.verdict = Verdict::WheelFirst;
                return o;
            }
            held_ = Held::None;
            settleMisread(&o, heldDelta_);
            if (!remembers()) {
                accept(dir, t, sys);
                return o;
            }
            // The stroke went on through the misread tick. This tick is judged
            // below like any other: after a pause it is the first of a burst.
            lastAccept_ = heldAt_;
            lastAcceptSys_ = heldSys_;
        }
        else if (held_ == Held::First) {
            if (dir == sign(heldDelta_)) {
                held_ = Held::None;
                o.settled = Settled::WheelStarted;
                send(&o, heldDelta_);
                accept(dir, t, sys);
                return o;
            }
            // The first two ticks of a stroke disagree. One of them was misread
            // and nothing says which, so this one waits as well.
            held_ = Held::Pair;
            pairTurn_ = false;
            heldDelta2_ = delta;
            heldAt2_ = t;
            heldSys2_ = sys;
            o.block = true;
            o.verdict = Verdict::WheelFirst;
            return o;
        }
        if (held_ == Held::Pair) {
            // The third tick decides. The held tick that agrees with it goes
            // out as it came, the other one was the misread.
            held_ = Held::None;
            const int right = dir == sign(heldDelta_) ? heldDelta_ : heldDelta2_;
            const int wrong = dir == sign(heldDelta_) ? heldDelta2_ : heldDelta_;
            send(&o, right);
            settleMisread(&o, wrong);
            accept(dir, t, sys);
            return o;
        }

        // A tick against the remembered direction was dropped when nothing
        // followed it in time. This tick still says what that one was: the
        // same way again, and the hand had turned; the old way, a misread.
        if (doubt_ != 0) {
            if (dir == doubt_) {
                dir_ = dir;
                lastAccept_ = doubtAt_;
                lastAcceptSys_ = doubtSys_;
            }
            doubt_ = 0;
        }

        bool inStroke = hasDir_ && (t - lastAccept_) < cfg_.reverseMs;
        if (inStroke && dir != dir_ && coarseGapAtLeast(lastAcceptSys_, sys, cfg_.reverseMs + kCoarseStepMs)) {
            // The fine clock was fooled: by the coarse clock the pause was long.
            inStroke = false;
            o.vetoed = true;
        }
        if (inStroke && dir == dir_) {
            accept(dir, t, sys);
            return o;
        }
        if (hasDir_ && dir != dir_ && (inStroke || remembers())) {
            hold(Held::Reversal, delta, t, sys);
            heldSlow_ = !inStroke;
            o.block = true;
            o.verdict = Verdict::WheelHeld;
            return o;
        }
        // A new stroke, or the remembered one going on after a pause.
        if (firstWait() > 0) {
            hold(Held::First, delta, t, sys);
            // The first tick since the program started becomes the remembered
            // direction, so it waits as long as a suspect tick does for the
            // next one to say what it was.
            const bool firstEver = remembers() && !hasDir_ && cfg_.confirmMs > cfg_.firstMs;
            releaseAt_ = t + (firstEver ? cfg_.confirmMs : cfg_.firstMs);
            o.block = true;
            o.verdict = Verdict::WheelFirst;
            return o;
        }
        accept(dir, t, sys);
        return o;
    }

    // Time has passed. Returns true if something was settled; `emit` is set
    // when a held release or a held first tick now has to be sent. Call again
    // until it returns false.
    bool tick(double t, Settled* settled, Emit* emit, bool* hasEmit) {
        *hasEmit = false;
        for (int b = 0; b < kButtons; ++b) {
            Btn& s = btn_[b];
            if (s.pendingUp && t >= s.upDeadline) {
                s.pendingUp = false;
                s.appDown = false;
                *settled = Settled::ReleaseEmitted;
                emit->kind = Emit::ButtonUp;
                emit->button = b;
                *hasEmit = true;
                return true;
            }
        }
        if (held_ == Held::Reversal && t >= heldAt_ + reversalWait()) {
            held_ = Held::None;
            settledDelta_ = heldDelta_;
            if (!heldSlow_ && turnsTicks()) {
                // Too soon after the stroke to be a hand: the last step of the
                // stroke, read backwards. It did happen, when the mouse sent
                // it, and in the stroke's direction.
                emit->kind = Emit::Wheel;
                emit->delta = -heldDelta_;
                *hasEmit = true;
                *settled = Settled::WheelFlipped;
                accept(dir_, heldAt_, heldSys_);
            } else if (!heldSlow_ && remembers()) {
                // Too soon to be a hand, and it may not be turned round: a
                // misread, dropped. The stroke went on through it, and it
                // lends the next tick no direction.
                *settled = Settled::WheelDropped;
                accept(dir_, heldAt_, heldSys_);
            } else if (remembers()) {
                // Dropped, and the remembered direction stays. Whether the
                // hand had turned, the next tick still says (doubt_).
                doubt_ = sign(heldDelta_);
                doubtAt_ = heldAt_;
                doubtSys_ = heldSys_;
                *settled = Settled::WheelDropped;
            } else {
                // Dropped. The stroke it interrupted is over as well, so the
                // next tick starts fresh, whichever way it goes.
                hasDir_ = false;
                *settled = Settled::WheelDropped;
            }
            return true;
        }
        if (held_ == Held::First && t >= releaseAt_) {
            // A single notch with nothing after it: deliver it as it came.
            releaseFirst(emit);
            *settled = Settled::WheelLate;
            *hasEmit = true;
            return true;
        }
        if (held_ == Held::Pair && t >= heldAt2_ + pairWait()) {
            if (remembers() && hasDir_) {
                // Two ticks that disagree and no third one to decide: the one
                // against the remembered direction was misread. It goes out
                // turned round (or is dropped) now, the other one as it came
                // on the next call.
                const int wrong = keepRemembered();
                settledDelta_ = wrong;
                releaseAt_ = heldAt2_ + pairWait();     // that is now
                if (turnsTicks()) {
                    emit->kind = Emit::Wheel;
                    emit->delta = -wrong;
                    *hasEmit = true;
                    *settled = Settled::WheelFlipped;
                } else {
                    *settled = Settled::WheelDropped;
                }
                return true;
            }
            if (remembers()) {
                // Nothing remembered yet (the program just started) and
                // nothing says which of the two was misread: neither goes
                // out. A lost notch is better than one the wrong way.
                held_ = Held::None;
                settledDelta_ = 0;
                *settled = Settled::WheelDropped;
                return true;
            }
            // No direction to go by. Deliver both as they came: first one
            // now, the second on the next call.
            releaseFirst(emit);
            *settled = Settled::WheelLate;
            *hasEmit = true;
            return true;
        }
        return false;
    }

    double nextDeadline() const {
        double d = std::numeric_limits<double>::infinity();
        for (int b = 0; b < kButtons; ++b)
            if (btn_[b].pendingUp && btn_[b].upDeadline < d) d = btn_[b].upDeadline;
        if (held_ == Held::Reversal && heldAt_ + reversalWait() < d) d = heldAt_ + reversalWait();
        if (held_ == Held::First && releaseAt_ < d) d = releaseAt_;
        if (held_ == Held::Pair && heldAt2_ + pairWait() < d) d = heldAt2_ + pairWait();
        return d;
    }

    // Let go of everything that is being held back, for when the guard is
    // switched off or the program exits. Held releases are sent so no button
    // stays down for applications. Held first ticks are sent as they came. A
    // held reversed tick is most likely a misread, and is forgotten. Of two
    // held ticks that disagree, the one against the remembered direction is
    // forgotten as well; with none remembered yet, both are.
    bool flush(Emit* emit) {
        for (int b = 0; b < kButtons; ++b) {
            Btn& s = btn_[b];
            if (s.pendingUp) {
                s.pendingUp = false;
                s.appDown = false;
                emit->kind = Emit::ButtonUp;
                emit->button = b;
                return true;
            }
        }
        if (held_ == Held::Pair && remembers()) {
            if (hasDir_) keepRemembered();
            else held_ = Held::None;
        }
        if (held_ == Held::First || held_ == Held::Pair) {
            releaseFirst(emit);
            return true;
        }
        held_ = Held::None;
        doubt_ = 0;
        return false;
    }

    // A release of this button is being held: hand it over for sending now.
    // For when something else is about to press that button, so the release
    // still comes first. Returns false when nothing was held.
    bool takeRelease(int b, bool unidentified = false) {
        if (b < 0 || b >= kButtons || !btn_[b].pendingUp) return false;
        // A forced adaptive handoff to an unverified input cannot borrow
        // the previous device's release for C1. Leave ordinary C1 alone.
        if (unidentified && btn_[b].dragDevice) btn_[b].hasUp = false;
        btn_[b].pendingUp = false;
        btn_[b].appDown = false;
        return true;
    }

    // A release of this button is being held, but applications have meanwhile
    // been given a press of it behind our back. The release is stale: forget
    // it, the button counts as down.
    void cancelRelease(int b) {
        if (b < 0 || b >= kButtons) return;
        btn_[b].pendingUp = false;
    }

    // The caller is letting through the very event the filter just decided to
    // hold. Forget that hold without sending anything: the event itself is
    // what applications get.
    void takeBackRelease(int b) {
        if (b < 0 || b >= kButtons || !btn_[b].pendingUp) return;
        btn_[b].pendingUp = false;
        btn_[b].appDown = false;
    }
    void takeBackTick() {
        if (held_ == Held::Pair) {
            // The second of a pair is the one being let through: the first
            // stays held, as what it was before the second came. With nothing
            // remembered yet, nothing says the first was right, and the second
            // has reached programs: it is forgotten, as flush() would.
            const bool nothingRemembered = remembers() && !hasDir_;
            held_ = pairTurn_ ? Held::Reversal : Held::First;
            accept(sign(heldDelta2_), heldAt2_, heldSys2_);
            if (nothingRemembered) held_ = Held::None;
        } else if (held_ != Held::None) {
            held_ = Held::None;
            accept(sign(heldDelta_), heldAt_, heldSys_);
        }
    }

    // Disabling the guard releases hidden presses. A quick off/on toggle
    // on the same device must still remember a real release (C1-27).
    void forgetHidden() {
        for (auto& b : btn_) b.swallow = false;
    }

    // At a scope change, rehook, or input discontinuity, the old mouse's
    // up/down times and wheel direction cannot classify the next event.
    // The engine flushes pending releases and wheel ticks before calling.
    void resetSource() {
        const Config current = cfg_;
        *this = Filter{};
        cfg_ = current;
    }

    // True while a button press is hidden from applications, or a release or a
    // wheel tick is being held.
    bool busy() const {
        for (int b = 0; b < kButtons; ++b)
            if (btn_[b].pendingUp || btn_[b].swallow) return true;
        return held_ != Held::None;
    }

    // The wheel direction the rules go by: 1 up, -1 down, 0 none yet.
    int remembered() const { return hasDir_ ? dir_ : 0; }

    // The held tick the last WheelDropped or WheelFlipped was about, as the
    // mouse sent it, so a count can tell a misread from a right notch the
    // rules gave up. 0 when it was about two ticks at once.
    int settledDelta() const { return settledDelta_; }

    // How many wheel ticks are being held right now: 0, 1 or 2.
    int wheelHeld() const { return held_ == Held::Pair ? 2 : held_ == Held::None ? 0 : 1; }

private:
    struct Btn {
        bool   appDown = false;     // what applications believe
        bool   swallow = false;     // the current physical press is hidden from them
        bool   pendingUp = false;   // a release is being held back
        uint8_t lastDevice = 0, dragDevice = 0;
        bool resumedDrag = false;
        bool isolatedPress = false;
        double dragWaitMs = 0;
        double upDeadline = 0;
        bool   hasUp = false, hasDown = false;
        double lastUp = 0, lastDown = 0;
        Stamp  lastUpSys;
    };

    // True when both stamps exist and the coarse clock moved at least `ms`
    // between them. Unsigned arithmetic, so the clock wrapping round is fine.
    static bool coarseGapAtLeast(const Stamp& from, const Stamp& to, double ms) {
        if (!from.known || !to.known) return false;
        return static_cast<double>(static_cast<uint32_t>(to.ms - from.ms)) >= ms;
    }

    void accept(int dir, double t, const Stamp& sys) {
        dir_ = dir;
        lastAccept_ = t;
        lastAcceptSys_ = sys;
        hasDir_ = true;
    }

    // Reversal: one tick against the stroke. First: the first tick of a
    // stroke. Pair: the first two ticks of a stroke, which disagree.
    enum class Held : uint8_t { None, Reversal, First, Pair };

    static int sign(int delta) { return delta > 0 ? 1 : -1; }

    bool   turnsTicks() const { return cfg_.wheelResend && cfg_.wheelFlip; }
    double firstWait() const { return cfg_.wheelResend ? cfg_.firstMs : 0; }
    bool   remembers() const { return cfg_.turnMs > 0; }
    // A tick too soon after the stroke to be a hand waits confirmMs, a later
    // one turnMs.
    double reversalWait() const { return heldSlow_ ? cfg_.turnMs : cfg_.confirmMs; }
    // Two held ticks that disagree wait this long for a third. With a direction
    // remembered, as long as a suspect tick waits for one that agrees: in slow
    // scrolling the third tick is often more than firstMs away.
    double pairWait() const { return remembers() ? cfg_.confirmMs : cfg_.firstMs; }

    // How long to hold a release: the release delay of the button (C2), or,
    // for a press too short to be a finger (B), long enough for the finger's
    // real press to arrive: at least the press bounce window, and at least
    // C1's re-press window, which would otherwise drop that press.
    double holdFor(int b, const Btn& s, double t) const {
        const bool blip = cfg_.blipMs > 0 && s.hasDown && (t - s.lastDown) < cfg_.blipMs;
        const double c2 = cfg_.holdMs[b];
        if (!blip) return c2;
        const double c1 = cfg_.clickGuard ? cfg_.bounceMs[b] : 0;
        double hold = cfg_.blipMs;
        if (c1 > hold) hold = c1;
        if (c2 > hold) hold = c2;
        return hold;
    }

    // Queues a held tick for sending, in the first free place.
    static void send(Outcome* o, int delta) {
        Emit& e = o->hasEmit ? o->emit2 : o->emit;
        (o->hasEmit ? o->hasEmit2 : o->hasEmit) = true;
        e.kind = Emit::Wheel;
        e.delta = delta;
    }

    // A held tick turned out to be a misread step: send it turned round, or drop it.
    void settleMisread(Outcome* o, int delta) {
        settledDelta_ = delta;
        if (turnsTicks()) {
            o->settled = Settled::WheelFlipped;
            send(o, -delta);
        } else {
            o->settled = Settled::WheelDropped;
        }
    }

    // Of two held ticks that disagree, the one against the remembered
    // direction was misread. The other stays held as a lone first tick, to go
    // out as it came. Returns the misread one.
    int keepRemembered() {
        const bool firstWrong = sign(heldDelta_) != dir_;
        const int wrong = firstWrong ? heldDelta_ : heldDelta2_;
        if (firstWrong) {
            heldDelta_ = heldDelta2_;
            heldAt_ = heldAt2_;
            heldSys_ = heldSys2_;
        }
        held_ = Held::First;
        return wrong;
    }

    void hold(Held kind, int delta, double t, const Stamp& sys) {
        held_ = kind;
        heldDelta_ = delta;
        heldAt_ = t;
        heldSys_ = sys;
    }

    // Hands the oldest held first tick over for sending. The stroke began
    // when the mouse sent it, not now, so that is the time the direction
    // counts from. If a second one is waiting behind it, that one moves up.
    void releaseFirst(Emit* emit) {
        emit->kind = Emit::Wheel;
        emit->delta = heldDelta_;
        accept(sign(heldDelta_), heldAt_, heldSys_);
        if (held_ == Held::Pair) {
            held_ = Held::First;
            releaseAt_ = heldAt2_ + pairWait();     // due when the pair was: now, unless flushed
            heldDelta_ = heldDelta2_;
            heldAt_ = heldAt2_;
            heldSys_ = heldSys2_;
        } else {
            held_ = Held::None;
        }
    }

    Config cfg_;
    Btn    btn_[kButtons];
    bool   hasDir_ = false;     // a scroll direction is established
    int    dir_ = 0;
    double lastAccept_ = 0;
    Stamp  lastAcceptSys_;
    Held   held_ = Held::None;
    int    heldDelta_ = 0, heldDelta2_ = 0;     // the second one only while a pair waits
    double heldAt_ = 0, heldAt2_ = 0;
    double releaseAt_ = 0;      // when a held first tick goes out
    Stamp  heldSys_, heldSys2_;
    bool   heldSlow_ = false;   // the held reversal came reverseMs or more after the stroke: a hand may have done it
    bool   pairTurn_ = false;   // the pair began as a held reversal
    int    settledDelta_ = 0;   // see settledDelta()
    int    doubt_ = 0;          // direction of a reversal dropped for want of a second tick, 0 none
    double doubtAt_ = 0;
    Stamp  doubtSys_;
};

}  // namespace fbw
