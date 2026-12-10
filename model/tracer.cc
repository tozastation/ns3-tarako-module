/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/tracer.h"

#include "ns3/log.h"
#include "ns3/lora-frame-header.h"
#include "ns3/lorawan-mac-header.h"
#include "ns3/payload.h"

namespace ns3 {
namespace tarako {

NS_LOG_COMPONENT_DEFINE ("TarakoTracer");

void
OnLoRaWANEnergyConsumptionChange (NodeInfo* node, double /*old_energy*/, double new_energy)
{
  if (node == nullptr)
    {
      return;
    }
  node->energy_consumption = new_energy;
}

void
OnPacketReceivedAtNetworkServer (std::unordered_map<uint32_t, NodeInfo>* node_map,
                                 Ptr<const Packet> packet)
{
  if (node_map == nullptr || packet == nullptr)
    {
      return;
    }

  lorawan::LorawanMacHeader m_hdr;
  lorawan::LoraFrameHeader f_hdr;
  // [ns-3 lorawanのお作法] LoraFrameHeader はデフォルトがダウンリンク扱い。
  // NetworkServer で受信するアップリンク（特に ADR MAC コマンド付き）を正しく
  // パースするため、RemoveHeader 前に必ず SetAsUplink() を呼ぶ。
  f_hdr.SetAsUplink ();
  Ptr<Packet> copy = packet->Copy ();
  copy->RemoveHeader (m_hdr);
  copy->RemoveHeader (f_hdr);

  const uint32_t nwk_addr = f_hdr.GetAddress ().GetNwkAddr ();
  // [C++のお作法] unordered_map::at() は未知のキーで std::out_of_range を投げる。
  // ネットワーク受信のような外部入力には find() で存在確認してからアクセスする。
  auto it = node_map->find (nwk_addr);
  if (it == node_map->end ())
    {
      NS_LOG_WARN ("Received packet from unknown nwk_addr=" << nwk_addr);
      return;
    }
  it->second.received_packets.push_back (packet->Copy ());

  LoRaWANPayloadHeader payload_hdr;
  if (copy->RemoveHeader (payload_hdr) > 0)
    {
      NS_LOG_INFO ("NS received packet from nwk_addr=" << nwk_addr
                   << " status=" << payload_hdr.GetStatus ());
    }
}

void
OnPacketReceivedAtNetworkServerForGroup (
    const std::unordered_map<uint32_t, Ptr<TarakoApplication>>* app_map,
    Ptr<const Packet> packet)
{
  if (app_map == nullptr || packet == nullptr)
    {
      return;
    }

  lorawan::LorawanMacHeader m_hdr;
  lorawan::LoraFrameHeader f_hdr;
  f_hdr.SetAsUplink ();
  Ptr<Packet> lora_packet = packet->Copy ();
  lora_packet->RemoveHeader (m_hdr);
  lora_packet->RemoveHeader (f_hdr);

  const uint32_t nwk_addr = f_hdr.GetAddress ().GetNwkAddr ();
  const auto it = app_map->find (nwk_addr);
  if (it == app_map->end () || it->second == nullptr)
    {
      NS_LOG_WARN ("NS received packet from unknown nwk_addr=" << nwk_addr);
      return;
    }

  Ptr<TarakoApplication> app = it->second;
  app->IncrementReceivedLoraCount ();

  NS_LOG_INFO ("--- OnPacketReceivedAtNetworkServerForGroup ---");
  NS_LOG_INFO ("(id)            : " << app->GetNodeIndex ());
  NS_LOG_INFO ("(lora net addr) : " << app->GetLoraNetworkAddress ());

  if (app->IsGroupingEnabled () && !app->GetGroupPeers ().empty ())
    {
      NS_LOG_INFO ("(mode)          : grouping");
      TarakoGroupLeaderHeader gl_hdr;
      if (lora_packet->RemoveHeader (gl_hdr) > 0)
        {
          for (const auto& entry : gl_hdr.GetEntries ())
            {
              NS_LOG_INFO ("(from)          : " << entry.ble_addr
                           << " (status): " << entry.status);
            }
        }
    }
  else
    {
      NS_LOG_INFO ("(mode)          : only lorawan");
      LoRaWANPayloadHeader lorawan_hdr;
      if (lora_packet->RemoveHeader (lorawan_hdr) > 0)
        {
          NS_LOG_INFO ("(status)        : " << lorawan_hdr.GetStatus ());
        }
    }
  NS_LOG_INFO ("-----------------------------------------------");
}

} // namespace tarako
} // namespace ns3
