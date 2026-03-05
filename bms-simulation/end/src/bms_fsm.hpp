#pragma once
// ---------------------------------------------------------------------------
// bms_fsm.hpp – BMS Finite-State Machine (safety states)
// States: INIT → NORMAL → WARNING → FAULT → CRITICAL → RECOVERY
// ---------------------------------------------------------------------------
#include <cstdint>
#include <string>
#include <functional>

namespace bms {

enum class State : uint8_t {
    INIT      = 0,
    NORMAL    = 1,
    WARNING   = 2,
    FAULT     = 3,
    CRITICAL  = 4,
    RECOVERY  = 5
};

inline const char* state_name(State s) {
    switch (s) {
        case State::INIT:     return "INIT";
        case State::NORMAL:   return "NORMAL";
        case State::WARNING:  return "WARNING";
        case State::FAULT:    return "FAULT";
        case State::CRITICAL: return "CRITICAL";
        case State::RECOVERY: return "RECOVERY";
    }
    return "UNKNOWN";
}

// Safety flags produced by SafetyMonitor
struct SafetyFlags {
    bool overvoltage   = false;  // OV
    bool undervoltage  = false;  // UV
    bool overtemp      = false;  // OT
    bool undertemp     = false;  // UT
    bool overcurrent   = false;  // OC
    bool short_circuit = false;  // SC
    bool isolation_fail = false; // ISO
    bool sensor_fault  = false;  // SENS

    bool any_critical() const {
        return short_circuit || isolation_fail;
    }
    bool any_fault() const {
        return overvoltage || undervoltage || overtemp || overcurrent || sensor_fault;
    }
    bool any_warning() const {
        return undertemp;
    }
    bool all_clear() const {
        return !overvoltage && !undervoltage && !overtemp && !undertemp &&
               !overcurrent && !short_circuit && !isolation_fail && !sensor_fault;
    }
};

class BmsFsm {
public:
    using TransitionCb = std::function<void(State from, State to)>;

    BmsFsm() : state_(State::INIT) {}

    void set_transition_callback(TransitionCb cb) { cb_ = std::move(cb); }

    State current() const { return state_; }

    // Called each control cycle with current safety flags
    void update(const SafetyFlags& flags) {
        State next = state_;

        switch (state_) {
        case State::INIT:
            if (flags.all_clear())
                next = State::NORMAL;
            else if (flags.any_critical())
                next = State::CRITICAL;
            break;

        case State::NORMAL:
            if (flags.any_critical())       next = State::CRITICAL;
            else if (flags.any_fault())     next = State::FAULT;
            else if (flags.any_warning())   next = State::WARNING;
            break;

        case State::WARNING:
            if (flags.any_critical())       next = State::CRITICAL;
            else if (flags.any_fault())     next = State::FAULT;
            else if (flags.all_clear())     next = State::NORMAL;
            break;

        case State::FAULT:
            if (flags.any_critical())       next = State::CRITICAL;
            else if (flags.all_clear())     next = State::RECOVERY;
            break;

        case State::CRITICAL:
            // Only move to recovery when everything is clear
            if (flags.all_clear())          next = State::RECOVERY;
            break;

        case State::RECOVERY:
            if (flags.any_critical())       next = State::CRITICAL;
            else if (flags.any_fault())     next = State::FAULT;
            else if (flags.all_clear()) {
                ++recovery_ticks_;
                if (recovery_ticks_ >= kRecoveryHold) {
                    next = State::NORMAL;
                    recovery_ticks_ = 0;
                }
            }
            break;
        }

        if (next != state_) {
            if (cb_) cb_(state_, next);
            recovery_ticks_ = 0;
            state_ = next;
        }
    }

    // Derating factor [0.0 – 1.0] based on state
    double derating() const {
        switch (state_) {
            case State::NORMAL:   return 1.0;
            case State::WARNING:  return 0.8;
            case State::FAULT:    return 0.3;
            case State::RECOVERY: return 0.5;
            default:              return 0.0; // INIT, CRITICAL → full cut
        }
    }

private:
    static constexpr int kRecoveryHold = 10; // ticks before declaring normal
    State        state_;
    TransitionCb cb_;
    int          recovery_ticks_ = 0;
};

} // namespace bms
