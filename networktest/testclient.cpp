//client!!!
#include "NetworkSync.h"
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
	NetworkBase::Initialise();
	GameClientWrapper me = GameClientWrapper("Cool Dude",0);
	bool connected = false;

	connected = me.AttemptConnection();
    std::cout << connected;
	if (!connected) { std::cout << "Did not connect!\n";}

	while (connected) {
		std::string input;
        std::getline(std::cin, input);
        if (input == "QUIT") {
			me.ClientDisconnect();
			connected = false;
		}
        me.Update();
	}

	std::cout << "Disconnecting...\n";
    std::cin;
	return 0; 
}