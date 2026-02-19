#include "Netcode.h"
#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"
#include <iostream>
#include <NetworkedGame.h>

ClientWrapper::ClientWrapper(std::string name)
    : port(NetworkBase::GetDefaultPort()),
      packetReceiver(new TestPacketReceiver(name)),
      client()
{
    //NetworkBase::Initialise();
    client.RegisterPacketHandler(String_Message, packetReceiver);
}

bool ClientWrapper::AttemptConnection() {
  return client.Connect(127, 0, 0, 1, port);
}

void ClientWrapper::Update() { client.UpdateClient(); }

void ClientWrapper::SendMessage(std::string msg) {  
    StringPacket stringMsg(msg);
    client.SendPacket(stringMsg);
}

ServerWrapper::ServerWrapper(std::string name)
    : port(NetworkBase::GetDefaultPort()),
      packetReceiver(new TestPacketReceiver(name)),
      server(port, 2)
{
    NetworkBase::Initialise();
    server.RegisterPacketHandler(String_Message, packetReceiver);
}

void ServerWrapper::Update() { server.UpdateServer(); }

void ServerWrapper::SendMessage(std::string msg) {
    StringPacket serverMsg(msg);
    server.SendGlobalPacket(serverMsg);
}

//void TestSetUpNetworking() {
//  NetworkBase::Initialise();
//
//  TestPacketReceiver serverReceiver("Server");
//  TestPacketReceiver clientReceiver("Client");
//
//  GameServer server = SetUpServer(&serverReceiver);
//  GameClient client = SetUpClient(&clientReceiver);
//
//  server.UpdateServer();
//  client.UpdateClient();
//  server.UpdateServer();
//  client.UpdateClient();
//  server.UpdateServer();
//  client.UpdateClient();
//  for (int i = 0; i < 100; ++i) {
//    StringPacket serverMsg("Server says hello!" + std::to_string(i));
//    server.SendGlobalPacket(serverMsg);
//
//    std::string input;
//    std::getline(std::cin, input);
//
//    StringPacket clientMsg(input + std::to_string(i));
//    client.SendPacket(clientMsg);
//
//    client.UpdateClient();
//    server.UpdateServer();
//
//    std::this_thread::sleep_for(std::chrono::milliseconds(10));
//  }
//  NetworkBase::Destroy();
//}