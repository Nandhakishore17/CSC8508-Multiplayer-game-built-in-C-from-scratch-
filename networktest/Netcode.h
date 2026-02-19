#pragma once
#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"
#include <iostream>
#include <NetworkedGame.h>

class TestPacketReceiver : public PacketReceiver {
public:
  TestPacketReceiver(std::string name) { this->name = name; }

  void ReceivePacket(int type, GamePacket* payload, int source) {
    if (type == String_Message) {
      StringPacket* realPacket = (StringPacket*)payload;

      std::string msg = realPacket->GetStringFromData();

      std::cout << name << " - received message: " << msg << std::endl;
    }
  }

protected:
  std::string name;
};

class ClientWrapper {
public:
  ClientWrapper(std::string name);
  bool AttemptConnection();
  void Update();
  void SendMessage(std::string msg);
protected:
    int port;
    GameClient client;
    TestPacketReceiver* packetReceiver;
};

class ServerWrapper {
public:
  ServerWrapper(std::string name);
  void Update();
  void SendMessage(std::string msg);
  int GetCount() { return server.GetClientCount(); }

protected:
    int port;
    GameServer server;
    TestPacketReceiver* packetReceiver;
};