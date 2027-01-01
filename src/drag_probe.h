// Accumulate relative motion around physical left releases. Only pre-release
// evidence can qualify an optional delay. No input is sent by this component.
#pragma once
#include <cmath>
#include <cstdint>
#include <limits>

namespace fbw {

struct DragReport {
    double releaseMs = 0;
    double holdMs = 0;
    double gapMs = -1;                 // no same-device re-press observed in the window
    double observedMs = 0;
    double beforeMs = 0, afterMs = 0;
    double straightness = -1, alignment = -1, paceRatio = -1;
    uint8_t device = 0;
    bool releasePassed = false;
    bool nextBlocked = false;
    bool anotherPress = false;
    bool waitCandidate = false;        // uses pre-release evidence only
    bool continued = false;            // retrospective evidence, not available at release
    bool likelyDrag = false;           // whole press, even if motion stopped before release
    bool diagonal = false;
    bool pressSuppressed = false;      // C1 dropped the down, not a C2 bridge
    bool adaptiveWait = false;
    bool wouldBridge() const {
        return waitCandidate && releasePassed && !anotherPress && gapMs >= 0 && gapMs < 20;
    }
};

class DragProbe {
    struct Motion {
        double x = 0, y = 0, travel = 0;
        double first = -1, last = -1;
        void add(double t, double dx, double dy, double length) {
            if (first < 0 || t < first) first = t;
            if (t > last) last = t;
            x += dx; y += dy; travel += length;
        }
        double length() const { return std::sqrt(x*x + y*y); }
        double span() const { return last - first; }
    };
    // Eight 6 ms buckets. The oldest partial bucket is discarded on wrap.
    struct Bin { double from = -1; Motion motion; };
    Bin bins_[8]{};
    Motion before_, after_, hold_;
    double down_ = -1;
    bool suppressed_ = false;
    bool pending_ = false;
    DragReport report_{};
    static constexpr double window = 48;
    Motion prior(double now) const {
        Motion all;
        for (const Bin& bin : bins_) {
            const Motion& m = bin.motion;
            if (m.first < 0 || m.first < down_ || now - m.first > window) continue;
            all.add(m.first, m.x, m.y, m.travel);
            if (m.last > all.last) all.last = m.last;
        }
        return all;
    }

public:
    // A bad switch can open just as a box selection starts. Use only
    // motion from this press. The retrospective "continued" flag needs
    // future samples and is never part of the decision.
    bool earlyDrag(double now) const {
        const double age = now - down_;
        if (down_ < 0 || suppressed_ || age < 5 || age > 65) return false;
        const Motion recent = prior(now);
        const double span = recent.span(), length = recent.length();
        if (recent.last > now + 1 || now - recent.last > (age >= 30 ? 10 : 8) ||
            length < .90 * recent.travel) return false;
        if (age <= 24) return span >= (age <= 12 ? 3 : 8) && length >= 2;
        // For ordinary fast clicks require sustained movement up to the
        // release, with a nearly straight path over most of the window.
        return age >= 30 && span >= (age * .75 < 35 ? age * .75 : 35) && length >= 8;
    }

    // Circular sweeps can finish near their starting point. Use a short
    // window to detect ongoing travel, not the direction of the whole path.
    bool movingDrag(double now) const {
        // The filter owns the duration of the logical press across joins.
        // Always demand new motion from this physical press.
        if (down_ < 0 || suppressed_ || now < down_) return false;
        const Motion recent = prior(now);
        return recent.span() >= 12 && recent.length() >= 8 &&
               recent.length() >= .65 * recent.travel && recent.last <= now + 1 &&
               now - recent.last <= 8;
    }

    double due() const {
        return pending_ ? report_.releaseMs + window : std::numeric_limits<double>::infinity();
    }
    void motion(double now, double dx, double dy) {
        if ((dx == 0 && dy == 0) || (down_ < 0 && !pending_)) return;
        const double length = std::sqrt(dx*dx + dy*dy);
        if (down_ >= 0) {
            hold_.add(now, dx, dy, length);
            const auto tick = static_cast<uint64_t>(now / 6);
            Bin& bin = bins_[tick % 8];
            if (bin.from != static_cast<double>(tick)) {
                bin.from = static_cast<double>(tick);
                bin.motion = Motion{};
            }
            bin.motion.add(now, dx, dy, length);
        }
        if (pending_ && now > report_.releaseMs && now < due())
            after_.add(now, dx, dy, length);
    }
    void otherPress() {
        if (pending_ && report_.gapMs < 0) report_.anotherPress = true;
    }
    // A caller first completes any expired observation, and completes the
    // previous one early on another release. A re-press can overlap it.
    void press(double now, bool blocked, bool suppressed = false) {
        if (pending_ && now >= report_.releaseMs && now < due() && report_.gapMs < 0) {
            report_.gapMs = now - report_.releaseMs;
            report_.nextBlocked = blocked;
        }
        down_ = now;
        suppressed_ = suppressed;
        hold_ = Motion{};
        for (Bin& b : bins_) b = Bin{};
    }
    void release(double now, uint8_t device, bool passed, bool adaptiveWait = false) {
        if (down_ < 0 || now < down_ || pending_) return;
        before_ = prior(now);
        after_ = Motion{};
        report_ = DragReport{};
        report_.device = device;
        report_.adaptiveWait = adaptiveWait;
        report_.releaseMs = now;
        report_.holdMs = now - down_;
        // A box selection can end with a pause. Use the whole press here,
        // independently of whether there was motion across the release.
        // Deltas are raw relative units, not screen pixels. Export no path.
        const double x = std::abs(hold_.x), y = std::abs(hold_.y);
        const double distance = hold_.length();
        const bool twoAxes = x > 0 && y > 0 && x >= .25*y && y >= .25*x;
        report_.likelyDrag = report_.holdMs >= (twoAxes ? 90 : 120) &&
            hold_.span() >= 24 && distance >= 24 && distance >= .55 * hold_.travel;
        report_.diagonal = report_.likelyDrag && twoAxes;
        report_.pressSuppressed = suppressed_;
        hold_ = Motion{};
        report_.releasePassed = passed;
        report_.beforeMs = before_.span();
        if (before_.travel > 0) report_.straightness = before_.length() / before_.travel;
        // A tentative hypothesis for offline scoring, not a control threshold.
        report_.waitCandidate = report_.holdMs >= 30 && before_.span() >= 12 &&
            before_.length() >= 8 && report_.straightness >= .65 &&
            now - before_.last <= 12 && before_.last <= now + 1;
        pending_ = true;
        down_ = -1;
    }
    bool finish(double now, DragReport* out) {
        if (!pending_) return false;
        report_.observedMs = now >= due() ? window : now - report_.releaseMs;
        report_.afterMs = after_.span();
        const double len = before_.length(), post = after_.length();
        if (len > 0 && post > 0 && before_.span() >= 8 && after_.span() >= 8) {
            report_.alignment = (before_.x*after_.x + before_.y*after_.y) / (len*post);
            report_.paceRatio = (post / after_.span()) / (len / before_.span());
            report_.continued = after_.first - report_.releaseMs <= 12 &&
                post >= 5 && post >= .65 * after_.travel && report_.alignment >= .8 &&
                report_.paceRatio >= .4 && report_.paceRatio <= 2.5;
        }
        *out = report_;
        pending_ = false;
        before_ = after_ = Motion{};
        return true;
    }
};

}  // namespace fbw
