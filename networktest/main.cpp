//server!!!

#include "Window.h"

#include "GameClient.h"
#include "GameServer.h"
#include "NetworkBase.h"
#include <iostream>
#include "NetworkSync.h"
#include "GameTechRendererInterface.h"
#include "GameWorld.h"
#include "PhysicsSystem.h"
#include "TutorialGame.h"
#include "scene.hpp"

using namespace NCL;

int main() {
	NetworkBase::Initialise();
	GameServerWrapper host = GameServerWrapper("Host");
	bool connectionOpen = true;	
 
	while (connectionOpen) {
        host.Update();
        int count = host.GetCount();
        //std::cout << "Number of Clients: " + std::to_string(count) + "\n";
        if (count > 0) {
			host.SendStringMessage("ARE WE CONNECTED?\n");
		}
        if (host.GetShutdown()) {
            connectionOpen = false;
		}
	}
	std::cout << "Host: Ending Server...\n";
    std::cin;
	return 0; 
}