#pragma once
#include <algorithm>
#include <cmath>

// Little things the cat does on its own while nobody uses the computer: washing, stretching,
// yawning and stalking the pointer. CatPhysics adds the pose to its own spring targets.
// Keep in step with Sources/IdleMotion.swift.

enum class IdleMotion { None, Groom, Stretch, Yawn, Chase };

struct IdlePose {
    float hold = 0;                    // 0 = look around as usual, 1 = head follows yaw/pitch/tilt below
    float yaw = 0, pitch = 0, tilt = 0;
    float drop = 0, squash = 0, lean = 0; // added to head height, body squash and body tilt
    float eyes = 0, mouth = 0, tongue = 0;
    float wash = 0, wipe = 0;          // right paw at the mouth, then over the cheek
    float arms = 0;                    // both paws raised overhead
    float hunt = 0, swat = 0;          // crouch, then the near paw reaches for the pointer
};

class IdleMotions {
public:
    static float duration(IdleMotion m) {
        switch (m) {
            case IdleMotion::Groom: return 5.0f;
            case IdleMotion::Stretch: return 3.4f;
            case IdleMotion::Yawn: return 2.8f;
            case IdleMotion::Chase: return 4.4f;
            default: return 0.0f;
        }
    }

    IdleMotion current() const { return current_; }
    double startedAt() const { return startedAt_; }

    /// A requested motion plays to its end even if the user is typing; a random one gives way.
    void start(IdleMotion m, double now, bool requested = false) {
        current_ = previous_ = m;
        startedAt_ = now;
        requested_ = requested;
        fading_ = false;
        age_ = 0.0f;
        fade_ = 1.0f;
    }

    /// `roll` and `delay` are random numbers in 0..1. `mayUsePaws` is false while a paw holds the pen.
    void step(float dt, double now, bool awake, bool idle, bool interrupted,
              bool mayUsePaws, bool pointerNear, bool sleepy, float roll, float delay) {
        if (current_ != IdleMotion::None) {
            age_ += dt;
            if (!awake || (interrupted && !requested_)) fading_ = true;
            if (fading_) fade_ -= dt * 6.0f;
            if (fade_ <= 0.0f || age_ >= duration(current_)) {
                current_ = IdleMotion::None;
                wait_ = 5.0f + 6.0f * delay;
            }
            return;
        }
        if (!awake || !idle) {
            settled_ = false;
            return;
        }
        if (!settled_) {
            settled_ = true;
            wait_ = 4.0f + 5.0f * delay;
        }
        wait_ -= dt;
        if (wait_ <= 0.0f) start(choose(mayUsePaws, pointerNear, sleepy, roll), now);
    }

    IdlePose pose() const {
        IdlePose p;
        const float t = age_, end = duration(current_);
        // Rises over `up` seconds from `a` and is gone again at `b`.
        auto during = [t](float a, float up, float b, float down) {
            return ease((t - a) / up) * ease((b - t) / down);
        };
        switch (current_) {
            case IdleMotion::Yawn: {
                const float open = during(0.0f, 0.8f, end, 0.8f);
                p.hold = open;
                p.pitch = -0.62f;
                p.tilt = 0.05f * open;
                p.drop = -4.0f * open;
                p.squash = 0.035f * open;
                p.eyes = during(0.15f, 0.6f, end - 0.1f, 0.5f);
                p.mouth = during(0.35f, 0.65f, end - 0.45f, 0.4f);
                break;
            }
            case IdleMotion::Stretch: {
                const float up = during(0.25f, 0.75f, end, 0.7f);
                const float ready = during(0.0f, 0.25f, 0.65f, 0.35f);
                const float strain = during(0.95f, 0.3f, end - 0.75f, 0.3f);
                p.hold = during(0.0f, 0.35f, end, 0.5f);
                p.pitch = -0.42f;
                p.tilt = 0.09f * std::sin(t * 2.6f) * strain;
                p.lean = 0.05f * std::sin(t * 2.6f) * strain;
                p.drop = 5.0f * ready - 7.0f * up;
                p.squash = -0.07f * ready + 0.09f * up + 0.006f * strain * std::sin(t * 34.0f);
                p.eyes = during(0.2f, 0.5f, end - 0.2f, 0.4f);
                p.mouth = 0.55f * during(1.0f, 0.4f, end - 0.9f, 0.35f);
                p.arms = up;
                break;
            }
            case IdleMotion::Groom: {
                p.wash = during(0.0f, 0.5f, end, 0.5f);
                // Lick the paw, wipe the cheek, and once more.
                const float round = std::fmod(t, 2.5f);
                const float licking = ease((round - 0.35f) / 0.15f) * ease((1.3f - round) / 0.2f);
                const float wiping = ease((round - 1.3f) / 0.2f) * ease((2.4f - round) / 0.2f);
                p.tongue = p.wash * licking * (0.5f - 0.5f * std::cos(t * 15.0f));
                p.wipe = wiping * (0.5f - 0.5f * std::cos((round - 1.3f) * 11.5f));
                p.hold = p.wash;
                p.yaw = 0.24f;
                p.pitch = 0.20f + 0.10f * licking * std::cos(t * 15.0f);
                p.tilt = 0.17f + 0.05f * wiping;
                p.eyes = p.wash;
                break;
            }
            case IdleMotion::Chase: {
                const float crouch = during(0.0f, 0.6f, end, 0.7f);
                p.hunt = crouch;
                p.lean = 0.045f * std::sin(t * 13.0f) * during(0.7f, 0.2f, 1.6f, 0.2f);
                for (float at : {1.6f, 2.3f, 2.9f})
                    p.swat = std::max(p.swat, during(at, 0.13f, at + 0.5f, 0.28f));
                break;
            }
            default: break;
        }
        for (float* value : {&p.hold, &p.drop, &p.squash, &p.lean, &p.eyes, &p.mouth, &p.tongue,
                             &p.wash, &p.arms, &p.hunt, &p.swat}) *value *= fade_;
        return p;
    }

private:
    static float ease(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    IdleMotion choose(bool mayUsePaws, bool pointerNear, bool sleepy, float roll) const {
        IdleMotion options[8];
        int count = 0;
        auto offer = [&](IdleMotion m) { if (m != previous_) options[count++] = m; };
        if (mayUsePaws) {
            offer(IdleMotion::Groom);
            offer(IdleMotion::Stretch);
            if (pointerNear && !sleepy) offer(IdleMotion::Chase);
        }
        offer(IdleMotion::Yawn);
        if (sleepy) { offer(IdleMotion::Yawn); offer(IdleMotion::Yawn); }
        if (count == 0) return IdleMotion::Yawn;
        return options[std::min(count - 1, (int)(roll * count))];
    }

    IdleMotion current_ = IdleMotion::None, previous_ = IdleMotion::None;
    double startedAt_ = 0.0;
    float age_ = 0.0f, fade_ = 1.0f, wait_ = 0.0f;
    bool requested_ = false, fading_ = false, settled_ = false;
};
