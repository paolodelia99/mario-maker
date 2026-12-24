#pragma once

#include <string>

enum class LevelTransitionPhase { IDLE, FADE_OUT, FADE_IN };

struct LevelTransitionRequest {
    std::string mapPath;
    std::string portalId;
    bool restartCurrent = false;
};

class LevelTransitionController {
public:
    static constexpr float DEFAULT_FADE_SECONDS = 0.35f;

    explicit LevelTransitionController(float fadeSeconds = DEFAULT_FADE_SECONDS);

    void request(const LevelTransitionRequest& request);
    bool isActive() const;
    bool isWorldFrozen() const;
    void update(float dtSeconds);
    bool consumeLoadTrigger();
    void notifyLoadComplete();
    float fadeAlpha() const;
    LevelTransitionPhase phase() const;
    const LevelTransitionRequest& currentRequest() const;

private:
    float fadeSeconds_;
    LevelTransitionPhase phase_ = LevelTransitionPhase::IDLE;
    LevelTransitionRequest request_;
    float timer_ = 0.0f;
    bool loadTriggered_ = false;
};
