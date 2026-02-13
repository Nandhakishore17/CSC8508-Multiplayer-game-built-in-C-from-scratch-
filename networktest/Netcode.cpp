#include "Netcode.h"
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

GameServer Netcode::SetUpServer(TestPacketReceiver* serverReceiver) {
  // NetworkBase::Initialise();

  int port = NetworkBase::GetDefaultPort();

  GameServer server = GameServer(port, 2);
  server.RegisterPacketHandler(String_Message, serverReceiver);

  return server;
}

GameClient Netcode::SetUpClient(TestPacketReceiver* clientReceiver) {
  // NetworkBase::Initialise();

  int port = NetworkBase::GetDefaultPort();

  GameClient client = GameClient();
  client.RegisterPacketHandler(String_Message, clientReceiver);

  bool canConnect = client.Connect(127, 0, 0, 1, port);

  return client;
}

void Netcode::TestSetUpNetworking() {
  NetworkBase::Initialise();

  TestPacketReceiver serverReceiver("Server");
  TestPacketReceiver clientReceiver("Client");

  GameServer server = SetUpServer(&serverReceiver);
  GameClient client = SetUpClient(&clientReceiver);

  server.UpdateServer();
  client.UpdateClient();
  server.UpdateServer();
  client.UpdateClient();
  server.UpdateServer();
  client.UpdateClient();
  for (int i = 0; i < 100; ++i) {
    StringPacket serverMsg("Server says hello!" + std::to_string(i));
    server.SendGlobalPacket(serverMsg);

    std::string input;
    std::getline(std::cin, input);

    StringPacket clientMsg(input + std::to_string(i));
    client.SendPacket(clientMsg);

    client.UpdateClient();
    server.UpdateServer();

    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  NetworkBase::Destroy();
}