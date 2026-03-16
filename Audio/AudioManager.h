#pragma once

#include "fmod.hpp"

class AudioManager {
public:
	static AudioManager& Instance();

	bool Initialise(int maxChannels = 512);

	void Shutdown();

	void ToggleMute();

	void SetMuted(bool muted);

	bool IsMuted() const;

	FMOD::System* GetAudioSystem() const;

private:
	AudioManager() = default;
	~AudioManager();

	AudioManager(const AudioManager&) = delete;
	AudioManager& operator=(const AudioManager&) = delete;

	FMOD::System* audioSystem = nullptr;
	FMOD::ChannelGroup* masterGroup = nullptr;	
	float previousVolume = 1.0f;
	bool isMuted = false;
};