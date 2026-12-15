#pragma once
#include "crypto.hpp"
#include <memory>
#include <string>
namespace rhk::net {
struct Room {SessionId id{};Key game{};std::string name;Config config{};bool playing=false;unsigned players=1,spectators=0;};
std::string hex(std::span<const u8>);bool unhex(std::string_view,std::span<u8>);
bool valid_room_name(std::string_view);
struct Admission {Room room;u16 peer=0;std::string token,invitation;};
class Directory {
 struct Impl;std::unique_ptr<Impl> impl;
public:
 Directory();~Directory();Directory(const Directory&)=delete;Directory& operator=(const Directory&)=delete;
 void refresh(std::string endpoint,Key game);bool busy()const;
 std::vector<Room> rooms()const;std::string error()const;
};
// Network workers own bounded send/receive queues. The simulation thread only
// polls/copies complete packets and never performs a blocking HTTP/WS call.
class Relay {
 struct Impl;std::unique_ptr<Impl> impl;
public:
 Relay();~Relay();Relay(const Relay&)=delete;Relay& operator=(const Relay&)=delete;
 void host(std::string endpoint,Room,Key player_secret,Key spectator_secret);
 void join(std::string endpoint,SessionId room,Key game,Role);
 void close();bool ready()const;std::string error()const;Admission admission()const;
 bool send(u16 peer,std::span<const u8>);bool receive(u16& peer,Packet&);
 void playing(bool);
};
}
