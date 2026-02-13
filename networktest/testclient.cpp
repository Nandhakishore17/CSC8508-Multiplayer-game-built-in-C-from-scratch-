//client!!!
#include "Netcode.h"

#include "Window.h"

#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"
#include <iostream>

#include "GameTechRendererInterface.h"
#include "GameWorld.h"
#include "PhysicsSystem.h"
#include "TutorialGame.h"
#include "scene.hpp"

using namespace NCL;

int main() {
	ClientWrapper me = ClientWrapper("Cool Dude");
	bool connected = false;

	connected = me.AttemptConnection();
	if (!connected) { std::cout << "Did not connect!\n";}

	while (connected) {
		me.Update();
	}
	std::cout << "Disconnecting...\n";
	return 0; 
}