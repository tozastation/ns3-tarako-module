/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/logger.h"

#include "ns3/file-helper.h"
#include "ns3/log.h"
#include "ns3/lora-frame-header.h"
#include "ns3/lorawan-mac-header.h"
#include "ns3/packet.h"
#include "ns3/trace-helper.h"

#include <sstream>

namespace ns3 {
namespace tarako {

NS_LOG_COMPONENT_DEFINE ("TarakoLogger");

void
TarakoLogger::WriteLog (const std::unordered_map<uint32_t, NodeInfo>& node_map,
                        const std::string& log_path)
{
  AsciiTraceHelper ascii;

  std::stringstream energy_consumption_file;
  energy_consumption_file << log_path << "energy_consumption.csv";
  Ptr<OutputStreamWrapper> e_stream = ascii.CreateFileStream (energy_consumption_file.str ());

  std::stringstream node_packet_info_file;
  node_packet_info_file << log_path << "node_packet_info.csv";
  Ptr<OutputStreamWrapper> n_stream = ascii.CreateFileStream (node_packet_info_file.str ());

  // [C++のお作法] 範囲ベース for + const auto& でイテレータと要素コピーを両方省く。
  for (const auto& kv : node_map)
    {
      const uint32_t nwk_addr = kv.first;
      const NodeInfo& node_info = kv.second;
      *e_stream->GetStream () << nwk_addr << "," << node_info.energy_consumption << std::endl;

      for (const auto& packet : node_info.received_packets)
        {
          lorawan::LorawanMacHeader m_hdr;
          lorawan::LoraFrameHeader f_hdr;
          f_hdr.SetAsUplink ();
          Ptr<Packet> copy = packet->Copy ();
          copy->RemoveHeader (m_hdr);
          copy->RemoveHeader (f_hdr);
          *n_stream->GetStream () << nwk_addr << ","
                                  << packet->GetUid () << ","
                                  << f_hdr.GetFCnt () << std::endl;
        }
    }

  // [ns-3のお作法] ライブラリコード (model/) では std::cout ではなく NS_LOG_INFO を使う。
  NS_LOG_INFO ("Wrote logs to " << energy_consumption_file.str ()
               << " and " << node_packet_info_file.str ());
}

} // namespace tarako
} // namespace ns3
