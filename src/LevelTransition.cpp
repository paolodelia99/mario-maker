#include "LevelTransition.h"

#include <algorithm>

LevelTransitionController::LevelTransitionController(float fadeSeconds)
    : fadeSeconds_(fadeSeconds > 0.0f ? fadeSeconds : DEFAULT_FADE_SECONDS) {}

void LevelTransitionController::request(const LevelTransitionRequest& request) {
    if (phase_ != LevelTransitionPhase::IDLE) {
        return;
    }
    request_ = request;
    phase_ = LevelTransitionPhase::FADE_OUT;
    timer_ = 0.0f;
    loadTriggered_ = false;
}

bool LevelTransitionController::isActive() const {
    return phase_ != LevelTransitionPhase::IDLE;
}

bool LevelTransitionController::isWorldFrozen() const {
    return isActive();
}

void LevelTransitionController::update(float dtSeconds) {
    if (phase_ == LevelTransitionPhase::IDLE || dtSeconds <= 0.0f) {
        return;
    }
    timer_ += dtSeconds;
    if (phase_ == LevelTransitionPhase::FADE_IN && timer_ >= fadeSeconds_) {
        phase_ = LevelTransitionPhase::IDLE;
        timer_ = 0.0f;
    }
}

bool LevelTransitionController::consumeLoadTrigger() {
    if (phase_ == LevelTransitionPhase::FADE_OUT && !loadTriggered_ &&
        timer_ >= fadeSeconds_) {
        loadTriggered_ = true;
        return true;
    }
    return false;
}

void LevelTransitionController::notifyLoadComplete() {
    if (phase_ == LevelTransitionPhase::FADE_OUT) {
        phase_ = LevelTransitionPhase::FADE_IN;
        timer_ = 0.0f;
    }
}

float LevelTransitionController::fadeAlpha() const {
    if (phase_ == LevelTransitionPhase::IDLE) {
        return 0.0f;
    }
    const float progress = std::min(1.0f, std::max(0.0f, timer_ / fadeSeconds_));
    return phase_ == LevelTransitionPhase::FADE_OUT ? progress : 1.0f - progress;
}

LevelTransitionPhase LevelTransitionController::phase() const {
    return phase_;
}

const LevelTransitionRequest& LevelTransitionController::currentRequest() const {
    return request_;
}
