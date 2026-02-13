#pragma once
#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"
#include <iostream>
#include <NetworkedGame.h>

class Netcode {
public:
  GameServer SetUpServer(TestPacketReceiver* serverReceiver);
  GameClient SetUpClient(TestPacketReceiver* clientReceiver);
  void TestSetUpNetworking();
};