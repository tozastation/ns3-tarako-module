/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_GROUP_NODE_H
#define TARAKO_GROUP_NODE_H

#include "ns3/packet.h"
#include "ns3/ptr.h"

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>

namespace ns3 {
namespace tarako {

// [C++のお作法] スコープ付き列挙体 (enum class) により、異なる enum 同士の
// 誤比較や int への暗黙変換をコンパイル時に防止する。
enum class TarakoNodeStatus : uint8_t
{
  GroupLeader = 1,
  GroupMember = 2,
  OnlyLoRaWAN = 3
};

inline std::ostream&
operator<< (std::ostream& os, TarakoNodeStatus status)
{
  switch (status)
    {
    case TarakoNodeStatus::GroupLeader:
      return os << "GroupLeader";
    case TarakoNodeStatus::GroupMember:
      return os << "GroupMember";
    case TarakoNodeStatus::OnlyLoRaWAN:
      return os << "OnlyLoRaWAN";
    default:
      return os << "Unknown(" << static_cast<unsigned> (status) << ")";
    }
}

// [C++のお作法] std::tuple<int, std::string> や std::tuple<std::string, double> だと
// std::get<0> / std::get<1> の意味が呼び出し側で分からずバグの温床になる。
// 意味のあるフィールド名を持つ小さな struct に置き換える。
struct GroupPeer
{
  uint32_t lora_addr = 0;
  std::string ble_addr;

  // [C++11のお作法] デフォルトメンバ初期化子と {a, b} 初期化を両立するためコンストラクタを定義。
  GroupPeer () = default;
  GroupPeer (uint32_t lora, std::string ble)
    : lora_addr (lora), ble_addr (std::move (ble))
  {
  }
};

struct LeaderCandidate
{
  std::string ble_addr;
  double total_energy = 0.0;

  LeaderCandidate () = default;
  LeaderCandidate (std::string ble, double energy)
    : ble_addr (std::move (ble)), total_energy (energy)
  {
  }
};

struct BufferedMemberPacket
{
  std::string src_ble_addr;
  Ptr<Packet> packet;

  BufferedMemberPacket () = default;
  BufferedMemberPacket (std::string addr, Ptr<Packet> pkt)
    : src_ble_addr (std::move (addr)), packet (std::move (pkt))
  {
  }
};

// [ns-3のお作法] シミュレーションイベントはモジュール内のグローバル変数に溜めず、
// Application の TracedCallback ("SimEvent") 経由で購読者（シナリオ側）へ通知する。
struct TarakoSimEvent
{
  double time_s = 0.0;
  std::string type; // INIT_GL, INIT_GM, INIT_LORA, BLE_GM_TX, BLE_DL_TX, BLE_RX, LORA_TX, ROLE_GL, ROLE_GM
  uint32_t node_id = 0;
  std::string src_ble;
  std::string dst_ble;
  std::string detail;
};

// Unified energy calculation helpers
double CalcBleEnergy (size_t tx_packets, size_t rx_packets);
double CalcTotalNodeEnergy (double lora_energy, size_t ble_tx_packets, size_t ble_rx_packets);

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_GROUP_NODE_H */
