/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_NODE_INFO_H
#define TARAKO_NODE_INFO_H

// [C++のお作法] IWYU (Include What You Use): このヘッダ内で使用する
// std::string / std::vector は他ヘッダの間接 include に頼らず明示的に include する。
#include <string>
#include <vector>

#include "ns3/packet.h"
#include "ns3/ptr.h"

namespace ns3 {
namespace tarako {

// [C++のお作法] 基本型メンバはデフォルト初期化子で 0.0 に初期化し、未初期化読み出しを防ぐ。
// またタイポ (recieved_packets -> received_packets) を修正。
struct NodeInfo
{
  std::string id;
  double energy_consumption = 0.0;
  std::vector<Ptr<Packet>> sent_packets;
  std::vector<Ptr<Packet>> received_packets;
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_NODE_INFO_H */
