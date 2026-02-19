#include "Netcode.h"
#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"
#include <iostream>
#include <NetworkedGame.h>

ClientWrapper::ClientWrapper(std::string name)
    : port(NetworkBase::GetDefaultPort()),
      strPacketReceiver(new StringPacketReceiver(name)),
      client()
{
    client.RegisterPacketHandler(String_Message, strPacketReceiver);
}

bool ClientWrapper::AttemptConnection() {
  return client.Connect(127, 0, 0, 1, port);
}

void ClientWrapper::Update() { 
    client.UpdateClient(); 
}

void ClientWrapper::SendMessage(std::string msg) {  
    StringPacket stringMsg(msg);
    client.SendPacket(stringMsg);
}

void ClientWrapper::ClientDisconnect() { 
    ShutdownPacket end;
    client.SendPacket(end);
    if (client.Disconnect()) {
        std::cout << "Disconnected...\n";
    } 
    else {
        std::cout << "Failure: Is not connected\n";
    }
}

ServerWrapper::ServerWrapper(std::string name)
    : port(NetworkBase::GetDefaultPort()),
      strPacketReceiver(new StringPacketReceiver(name)),
      sdPacketReceiver(new CliDiscPacketReceiver(name)),
      server(port, 2)
{
    server.RegisterPacketHandler(String_Message, strPacketReceiver);
    server.RegisterPacketHandler(Player_Disconnected, sdPacketReceiver);
}

void ServerWrapper::Update() { server.UpdateServer(); }

void ServerWrapper::SendMessage(std::string msg) {
    StringPacket serverMsg(msg);
    server.SendGlobalPacket(serverMsg);
}
