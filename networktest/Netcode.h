#pragma once
#include "NetworkBase.h"
#include "GameServer.h"
#include "GameClient.h"
#include <iostream>
#include <NetworkedGame.h>

class StringPacketReceiver : public PacketReceiver {
public:
    StringPacketReceiver(std::string name) { this->name = name; }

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


class ShutdownPacketReceiver : public PacketReceiver {
public:
    ShutdownPacketReceiver(std::string name) {
        this->name = name;
        lastState = None;
    }

    void ReceivePacket(int type, GamePacket* payload, int source) {
        if (type == Shutdown) {
            std::cout << name << " - shutdown initiated." << std::endl;
            lastState = Shutdown;
        }
    }

    int GetState() { return lastState; }

protected:
    std::string name;
    int lastState;
};


class CliDiscPacketReceiver : public PacketReceiver {
public:
    CliDiscPacketReceiver(std::string name) {
        this->name = name;
        lastState = None;
    }

    void ReceivePacket(int type, GamePacket* payload, int source) {

        if (type == Shutdown) {
            std::cout << name << " - shutdown initiated." << std::endl;
            lastState = Shutdown;
        }
    }

  int GetState() { return lastState; }

protected:
    std::string name;
    int lastState;
};


class ClientWrapper {
public:
  ClientWrapper(std::string name);
  bool AttemptConnection();
  void Update();
  void ClientDisconnect();
  void SendMessage(std::string msg);

protected:
    int port;
    GameClient client;
    StringPacketReceiver* strPacketReceiver;
};

class ServerWrapper {
public:
  ServerWrapper(std::string name);
  void Update();
  void SendMessage(std::string msg);
  int GetCount() { return server.GetClientCount(); }
  bool GetState() { return (sdPacketReceiver->GetState() == Shutdown); }
protected:
    int port;
    GameServer server;
    StringPacketReceiver* strPacketReceiver;
    CliDiscPacketReceiver* sdPacketReceiver;
};