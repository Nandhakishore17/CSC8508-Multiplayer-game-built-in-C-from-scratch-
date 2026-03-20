#include "AudioManager.h"
#include <iostream>

#ifdef _PS5
#include <scebase.h>
#include <audio3d.h>
#endif

AudioManager& AudioManager::Instance() {
	static AudioManager instance;
	return instance;
}

bool AudioManager::Initialise(int maxChannels) {
    if (audioSystem) return true; 

    FMOD_RESULT result = FMOD::System_Create(&audioSystem);
    if (result != FMOD_OK || !audioSystem) {
        std::cerr << "FMOD: System_Create failed\n";
        audioSystem = nullptr;
        return false;
    }

    #ifdef _PS5
    result = audioSystem->setOutput(FMOD_OUTPUTTYPE_AUDIOOUT);
    if (result != FMOD_OK) {
      std::cerr << "FMOD: setOutput failed: " << result << "\n";
      audioSystem->release();
      audioSystem = nullptr;
      return false;
    }
#endif

    result = audioSystem->init(maxChannels, FMOD_INIT_NORMAL, nullptr);

    if (result != FMOD_OK) {
        std::cerr << "FMOD: System::init failed\n";
        audioSystem->release();
        audioSystem = nullptr;
        return false;
    }

    result = audioSystem->getMasterChannelGroup(&masterGroup);
    if (result != FMOD_OK || !audioSystem) {
        std::cerr << "FMOD: getMasterChannelGroup failed\n";
        audioSystem = nullptr;
    }
    else {
        float vol = 1.0f;
        if (masterGroup->getVolume(&vol) == FMOD_OK) {
            previousVolume = vol;
        }
        else {
            previousVolume = 1.0f;
        }
    }

    isMuted = false;
    return true;
}

void AudioManager::Shutdown() {
    if (audioSystem) {
        if (masterGroup && isMuted) {
            masterGroup->setVolume(previousVolume);
            isMuted = false;
        }
        audioSystem->close();
        audioSystem->release();
        audioSystem = nullptr;
        masterGroup = nullptr;
    }
}

void AudioManager::ToggleMute() {
    if (!masterGroup) return;
    if (isMuted) {
        masterGroup->setVolume(previousVolume);
        isMuted = false;
    }
    else {
        masterGroup->getVolume(&previousVolume);
        masterGroup->setVolume(0.0f);
        isMuted = true;
    }
}

bool AudioManager::IsMuted() const {
    return isMuted;
}

FMOD::System* AudioManager::GetAudioSystem() const {
    return audioSystem;
}

AudioManager::~AudioManager() {
    Shutdown();
}