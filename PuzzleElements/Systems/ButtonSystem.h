#pragma once
#include <entt/entt.hpp>
#include "Events/PuzzleEvents.h"
#include "fmod.hpp"
namespace systems {
	class ButtonSystem {
	public:
		ButtonSystem(entt::registry& r, entt::dispatcher& d);

		void Update(float dt);

	private:
		entt::registry& registry;
		entt::dispatcher& dispatcher;

		FMOD::System* audioSystem = nullptr;

		FMOD::Channel* channel = nullptr;

		FMOD::Sound* buttonPressSound = nullptr;
};
}

