//
// Created by paolo on 14/02/21.
//
#include "AudioManager.h"
#include "Log.h"

namespace {
bool tryLoadSound(const char* path, Sound& out) {
    if (!FileExists(path)) return false;
    Sound sound = LoadSound(path);
    if (!IsSoundValid(sound)) return false;
    out = sound;
    return true;
}
}

AudioManager::AudioManager() {
    auto loadSound = [this](SoundId id, const char* path) {
        Sound sound{};
        if (tryLoadSound(path, sound)) {
            soundMap_.insert({id, sound});
        } else {
            Log::warn("Audio: sound not loaded (missing or invalid): %s", path);
        }
    };

    // Sounds
    loadSound(POWER_UP, "../assets/audio/sounds/smb_powerup.wav");
    loadSound(POWER_APPEARS, "../assets/audio/sounds/smb_powerup_appears.wav");
    loadSound(MARIO_DIE, "../assets/audio/sounds/smb_mariodie.wav");
    loadSound(DOWN_THE_FLAG_POLE, "../assets/audio/sounds/smb_flagpole.wav");
    loadSound(STOMP, "../assets/audio/sounds/smb_stomp.wav");
    loadSound(UP_1, "../assets/audio/sounds/smb_1-up.wav");
    loadSound(COIN, "../assets/audio/sounds/smb_coin.wav");
    loadSound(STAGE_CLEAR, "../assets/audio/sounds/smb_stage_clear.wav");
    loadSound(JUMP_SMALL, "../assets/audio/sounds/smb_jump-small.wav");
    loadSound(JUMP_SUPER, "../assets/audio/sounds/smb_jump-super.wav");
    loadSound(FIREBALL, "../assets/audio/sounds/smb_fireball.wav");
    loadSound(BRICK_SMASH, "../assets/audio/sounds/smb_breakblock.wav");
    loadSound(PIPE_TRAVERSAL, "../assets/audio/sounds/smb_pipe.wav");

    // Music
    musicMap_.insert({SMB1_MAIN_THEME, LoadMusicStream("../assets/audio/music/01 - Super Mario Bros.mp3")});
}

void AudioManager::playSound(SoundId soundId) {
    auto it = soundMap_.find(soundId);
    if (it != soundMap_.end()) PlaySound(it->second);
}

AudioManager::~AudioManager() {
    for (auto soundIt = soundMap_.begin(); soundIt != soundMap_.end(); soundIt++) {
        UnloadSound(soundIt->second);
    }

    for (auto musicIt = musicMap_.begin(); musicIt != musicMap_.end(); musicIt++) {
        UnloadMusicStream(musicIt->second);
    }
}

void AudioManager::playMusic(MusicId musicId) {
    auto it = musicMap_.find(musicId);
    if (it != musicMap_.end()) {
        PlayMusicStream(it->second);
        SetMusicVolume(it->second, 1.0f);
        currentMusic_ = it->second;
        pause = false;
    }
}

void AudioManager::pauseCurrentMusic() {
    if (!pause) {
        PauseMusicStream(currentMusic_);
        pause = true;
    }
}

void AudioManager::resumeCurrentMusic() {
    if (pause) {
        ResumeMusicStream(currentMusic_);
        pause = false;
    }
}

void AudioManager::stopCurrentMusic() {
    StopMusicStream(currentMusic_);
}

Music AudioManager::getCurrentMusic() {
    return currentMusic_;
}

bool AudioManager::isMusicPaused() {
    return pause;
}
