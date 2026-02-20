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


std::vector<std::string> StringPacketReceiver::tokenise(std::string& rawList, std::string delim) {
    size_t pos = 0;
    std::string token;
    std::vector<std::string> tokens;

    while ((pos = rawList.find(delim)) != std::string::npos) {
      token = rawList.substr(0, pos);
      tokens.push_back(token);
      rawList.erase(0, pos + delim.length());
    }

    return tokens;
}

bool StringPacketReceiver::findToken(std::vector<std::string> tokens,const std::string& option) {
    return std::find(tokens.begin(), tokens.end(), option) != tokens.end();
}

const std::string& StringPacketReceiver::returnToken(std::vector<std::string>& tokens ,const std::string& option) {
    std::vector<std::string>::const_iterator itr;
    itr = std::find(tokens.begin(), tokens.end(), option);
    if (itr != tokens.end() && ++itr != tokens.end()) {
        return *itr;
    }
    static const std::string empty_string("");
    return empty_string;
}