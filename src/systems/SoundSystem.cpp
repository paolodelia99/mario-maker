//
// Created by paolo on 14/02/21.
//
#include "SoundSystem.h"

SoundSystem::SoundSystem() {
    audioManager_ = new AudioManager();
}

SoundSystem::~SoundSystem() {
    delete audioManager_;
}

void SoundSystem::configure(World *world) {
    EntitySystem::configure(world);

    world->subscribe<SoundEvent>(this);
    world->subscribe<SetMusicEvent>(this);
}

void SoundSystem::unconfigure(World *world) {
    EntitySystem::unconfigure(world);

    world->unsubscribeAll(this);
}

void SoundSystem::tick(World *world, ECS::DefaultTickData data) {
    EntitySystem::tick(world, data);

    if (trackingSound_ && !audioManager_->isSoundPlaying(trackedSound_)) {
        trackingSound_ = false;
        world->emit<SoundFinishedEvent>(SoundFinishedEvent{trackedSound_});
    }
}

bool doesSoundStopMusic(SoundId soundId) {
    switch (soundId) {
        case SoundId::MARIO_DIE:
        case SoundId::DOWN_THE_FLAG_POLE:
        case SoundId::STAGE_CLEAR:
            return true;
        default:
            return false;
    }
}

void SoundSystem::receive(World *world, const SoundEvent &event) {
    const bool played = audioManager_->playSound(event.soundId);
    if (doesSoundStopMusic(event.soundId)) audioManager_->stopCurrentMusic();

    if (event.soundId == SoundId::STAGE_CLEAR) {
        if (played) {
            trackedSound_ = event.soundId;
            trackingSound_ = true;
        } else {
            world->emit<SoundFinishedEvent>(SoundFinishedEvent{event.soundId});
        }
    }
}

void SoundSystem::receive(World *world, const SetMusicEvent &event) {
    audioManager_->playMusic(event.musicId);
}

Music SoundSystem::getCurrentMusic() {
    return audioManager_->getCurrentMusic();
}
