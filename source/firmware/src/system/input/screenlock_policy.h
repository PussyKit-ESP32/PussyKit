#pragma once
#include <cstdint>

namespace PussyKit {
// Portable prototype. Integrate BEFORE launcher/SDK input dispatch, never as
// an app callback layered on top of events which have already been delivered.
class ScreenlockPolicy {
public:
    enum class Action { None, A, B, LongB, Locked, Unlocked };
    struct Result { Action action; bool blockInput; };
    static constexpr uint32_t ChordMs=1500, LongBMs=1000;
    Result update(uint32_t now,bool a,bool b,bool otherHeld=false) {
        Action event=Action::None;
        if (drain_) {
            if (!a&&!b&&!otherHeld) drain_=false;
            return {event,true}; // release frame is consumed too
        }
        if (!active_) {
            if (!a&&!b) return {event,locked_};
            active_=true;firstA_=a;firstB_=b;started_=now;
        }
        if (a&&b&&!longSent_) {
            if (!chord_) { chord_=true;chordAt_=now; }
            if (uint32_t(now-chordAt_)>=ChordMs) {
                locked_=!locked_;event=locked_?Action::Locked:Action::Unlocked;
                clearGesture();drain_=true;
            }
            return {event,true};
        }
        if (chord_) { // interrupted chord never becomes a short A/B action
            clearGesture();drain_=true;return {event,true};
        }
        if (!a&&!b) {
            if (!locked_&&!longSent_) event=firstB_?Action::B:Action::A;
            clearGesture();return {event,true};
        }
        // Changing singles without an observed release cannot cause two actions.
        if ((firstA_&&!a)||(firstB_&&!b)) {
            clearGesture();drain_=true;return {event,true};
        }
        if (!locked_&&firstB_&&b&&!a&&!longSent_&&uint32_t(now-started_)>=LongBMs) {
            longSent_=true;event=Action::LongB;
        }
        return {event,true};
    }
    bool locked()const { return locked_; }
    // Context changes discard pending input and require all controls to release.
    // Keeping lock across sleep is explicit; app-transition policy is external.
    void discardPending() { clearGesture();drain_=true; }
    void reset() { locked_=false;clearGesture();drain_=true; }
private:
    bool locked_=false,active_=false,firstA_=false,firstB_=false;
    bool chord_=false,longSent_=false,drain_=false;
    uint32_t started_=0,chordAt_=0;
    void clearGesture() { active_=firstA_=firstB_=chord_=longSent_=false; }
};
}
