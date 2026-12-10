/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_TRACER_H
#define TARAKO_TRACER_H

#include "ns3/node_info.h"
#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/tarako-application.h"

#include <cstdint>
#include <unordered_map>

namespace ns3 {
namespace tarako {

// [C++のお作法] C++ の関数宣言はデフォルトで外部リンケージを持つため、
// 不要な `extern` キーワードは付けない。
// またタイポ (OnPacketRecieved... -> OnPacketReceived...) を修正。

void OnLoRaWANEnergyConsumptionChange (NodeInfo* node, double old_energy, double new_energy);

void OnPacketReceivedAtNetworkServer (std::unordered_map<uint32_t, NodeInfo>* node_map,
                                      Ptr<const Packet> packet);

// [ns-3のお作法] ネットワークサーバの受信コールバックからノード状態へアクセスする際も、
// 生ポインタではなく Ptr<TarakoApplication> のマップを参照する。
void OnPacketReceivedAtNetworkServerForGroup (
    const std::unordered_map<uint32_t, Ptr<TarakoApplication>>* app_map,
    Ptr<const Packet> packet);

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_TRACER_H */
