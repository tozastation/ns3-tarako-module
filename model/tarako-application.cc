/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/tarako-application.h"

#include "ns3/boolean.h"
#include "ns3/const.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include "ns3/util.h"

#include <sstream>

namespace ns3 {
namespace tarako {

NS_LOG_COMPONENT_DEFINE ("TarakoApplication");
NS_OBJECT_ENSURE_REGISTERED (TarakoApplication);

TypeId
TarakoApplication::GetTypeId ()
{
  static TypeId tid =
      TypeId ("ns3::tarako::TarakoApplication")
          .SetParent<Application> ()
          .SetGroupName ("Tarako")
          .AddConstructor<TarakoApplication> ()
          .AddAttribute ("ActivationTime",
                         "Initial delay before first sensor transmission.",
                         TimeValue (Minutes (1)),
                         MakeTimeAccessor (&TarakoApplication::m_activateTime),
                         MakeTimeChecker ())
          .AddAttribute ("ConnectionInterval",
                         "Periodic transmission interval for sensor readings.",
                         TimeValue (Minutes (10)),
                         MakeTimeAccessor (&TarakoApplication::m_connInterval),
                         MakeTimeChecker ())
          .AddAttribute ("EnableGrouping",
                         "Enable heterogeneous wireless grouping (LoRaWAN + BLE).",
                         BooleanValue (false),
                         MakeBooleanAccessor (&TarakoApplication::m_enableGrouping),
                         MakeBooleanChecker ())
          .AddAttribute ("EnableEqualization",
                         "Enable group leader rotation for energy equalization.",
                         BooleanValue (false),
                         MakeBooleanAccessor (&TarakoApplication::m_enableEqualization),
                         MakeBooleanChecker ())
          .AddTraceSource ("SimEvent",
                           "Fired on Tarako protocol events (TX/RX/role transitions).",
                           MakeTraceSourceAccessor (&TarakoApplication::m_simEventTrace),
                           "ns3::tarako::TarakoApplication::SimEventTracedCallback");
  return tid;
}

TarakoApplication::TarakoApplication ()
  : m_rng (CreateObject<UniformRandomVariable> ())
{
}

TarakoApplication::~TarakoApplication () = default;

int64_t
TarakoApplication::AssignStreams (int64_t stream)
{
  NS_LOG_FUNCTION (this << stream);
  m_rng->SetStream (stream);
  return 1;
}

void
TarakoApplication::DoDispose ()
{
  NS_LOG_FUNCTION (this);
  // [ns-3のお作法] DoDispose() でイベントをキャンセルし、保持している Ptr<> 参照を
  // 明示的に解放することで、Object 間の循環参照によるメモリリークを防ぐ。
  Simulator::Cancel (m_txEvent);
  m_loraDevice = nullptr;
  m_lrWpanDevice = nullptr;
  m_rng = nullptr;
  m_bufferedPackets.clear ();
  Application::DoDispose ();
}

void
TarakoApplication::StartApplication ()
{
  NS_LOG_FUNCTION (this);
  if (m_lrWpanDevice != nullptr)
    {
      m_lrWpanDevice->GetMac ()->SetMcpsDataIndicationCallback (
          MakeCallback (&TarakoApplication::HandleLrWpanDataIndication, this));
      m_lrWpanDevice->GetMac ()->SetMcpsDataConfirmCallback (
          MakeCallback (&TarakoApplication::HandleLrWpanDataConfirm, this));
    }

  const std::string init_role =
      (m_currentStatus == TarakoNodeStatus::GroupLeader)
          ? "INIT_GL"
          : (m_currentStatus == TarakoNodeStatus::GroupMember ? "INIT_GM" : "INIT_LORA");
  EmitSimEvent (init_role, m_leaderNodeAddr, m_belongTo);

  m_txEvent = Simulator::Schedule (m_activateTime, &TarakoApplication::OnActivate, this);
}

void
TarakoApplication::StopApplication ()
{
  NS_LOG_FUNCTION (this);
  Simulator::Cancel (m_txEvent);
}

void
TarakoApplication::EmitSimEvent (const std::string& type,
                                 const std::string& dst_ble,
                                 const std::string& detail) const
{
  TarakoSimEvent ev;
  ev.time_s = Simulator::Now ().GetSeconds ();
  ev.type = type;
  ev.node_id = m_nodeIndex;
  ev.src_ble = m_bleNetworkAddr;
  ev.dst_ble = dst_ble;
  ev.detail = detail;
  m_simEventTrace (ev);
}

void
TarakoApplication::OnLoRaWANEnergyConsumptionChange (double /*old_value*/, double new_value)
{
  m_loraEnergyConsumption = new_value;
  m_loraEnergyHistory.push_back (new_value);
}

void
TarakoApplication::OnActivate ()
{
  const uint32_t random_value = static_cast<uint32_t> (
      TarakoUtil::GetRandomInt (m_rng,
                                TarakoConst::RANDOM_VALUE_RANGE_BEGIN,
                                TarakoConst::RANDOM_VALUE_RANGE_END));
  const GarbageBoxStatus status = TarakoUtil::GetGarbageBoxStatus (
      &m_sensor, random_value, TarakoConst::GARBAGE_BOX_VOLUME);

  switch (m_currentStatus)
    {
    case TarakoNodeStatus::OnlyLoRaWAN:
      {
        Ptr<Packet> new_packet = Create<Packet> ();
        LoRaWANPayloadHeader hdr (status);
        new_packet->AddHeader (hdr);
        if (m_loraDevice != nullptr)
          {
            m_loraDevice->Send (new_packet);
          }
        ++m_sentLoraCount;
        EmitSimEvent ("LORA_TX", "GW", "only_lorawan");
        NS_LOG_INFO ("OnlyLoRaWAN TX id=" << m_nodeIndex
                     << " lora_addr=" << m_loraNetworkAddr
                     << " status=" << status);
        m_txEvent = Simulator::Schedule (m_connInterval, &TarakoApplication::OnActivate, this);
        break;
      }
    case TarakoNodeStatus::GroupLeader:
      {
        NS_LOG_INFO ("GroupLeader idle activate id=" << m_nodeIndex
                     << " lora_addr=" << m_loraNetworkAddr);
        break;
      }
    case TarakoNodeStatus::GroupMember:
      {
        TarakoGroupMemberHeader gm_hdr (status,
                                        m_loraEnergyConsumption,
                                        m_sentBleCount + m_receivedBleCount);
        Ptr<Packet> new_packet = Create<Packet> ();
        new_packet->AddHeader (gm_hdr);
        const Mac16Address leader_mac (m_leaderNodeAddr.c_str ());
        if (m_lrWpanDevice != nullptr)
          {
            m_lrWpanDevice->Send (new_packet, leader_mac, 0);
          }
        ++m_sentBleCount;
        EmitSimEvent ("BLE_GM_TX", m_leaderNodeAddr, "sensor");
        NS_LOG_INFO ("GroupMember TX id=" << m_nodeIndex
                     << " ble=" << m_bleNetworkAddr
                     << " -> leader=" << m_leaderNodeAddr
                     << " status=" << status);
        m_txEvent = Simulator::Schedule (m_connInterval, &TarakoApplication::OnActivate, this);
        break;
      }
    }
}

void
TarakoApplication::BuildAggregatedPayloadAndCandidates (
    TarakoGroupLeaderHeader& out_header,
    std::vector<LeaderCandidate>& out_candidates) const
{
  out_header.Clear ();
  out_candidates.clear ();

  for (const auto& bp : m_bufferedPackets)
    {
      Ptr<Packet> copy = bp.packet->Copy ();
      TarakoGroupMemberHeader gm_hdr;
      if (copy->RemoveHeader (gm_hdr) > 0)
        {
          out_header.AddEntry (bp.src_ble_addr, gm_hdr.GetStatus ());
          const double gm_total = CalcTotalNodeEnergy (gm_hdr.GetLoraEnergyConsumption (),
                                                       gm_hdr.GetBlePacketCount (),
                                                       0);
          out_candidates.push_back (LeaderCandidate{bp.src_ble_addr, gm_total});
        }
    }

  const double leader_total = CalcTotalNodeEnergy (m_loraEnergyConsumption,
                                                   m_sentBleCount,
                                                   m_receivedBleCount);
  out_candidates.push_back (LeaderCandidate{m_bleNetworkAddr, leader_total});
}

void
TarakoApplication::ApplyDownlinkTransition (const TarakoGroupDownlinkHeader& downlink)
{
  std::ostringstream oss;
  oss << downlink.GetNextLeaderAddress ();
  const std::string next_leader_str = oss.str ();
  if (next_leader_str.empty ())
    {
      return;
    }

  if (m_bleNetworkAddr == next_leader_str)
    {
      m_currentStatus = TarakoNodeStatus::GroupLeader;
      m_leaderNodeAddr = m_bleNetworkAddr;
      EmitSimEvent ("ROLE_GL", next_leader_str, "promoted");
      NS_LOG_INFO ("Promoted to GroupLeader: " << m_bleNetworkAddr);
    }
  else
    {
      m_leaderNodeAddr = next_leader_str;
      NS_LOG_INFO ("Updated leader address to " << next_leader_str);
    }
}

void
TarakoApplication::HandleLeaderReceive (const std::string& src_addr, Ptr<Packet> packet)
{
  ++m_receivedBleCount;
  TarakoSimEvent rx_ev;
  rx_ev.time_s = Simulator::Now ().GetSeconds ();
  rx_ev.type = "BLE_RX";
  rx_ev.node_id = m_nodeIndex;
  rx_ev.src_ble = src_addr;
  rx_ev.dst_ble = m_bleNetworkAddr;
  rx_ev.detail = "at_gl";
  m_simEventTrace (rx_ev);

  m_bufferedPackets.push_back (BufferedMemberPacket{src_addr, packet->Copy ()});
  if (m_bufferedPackets.size () < m_groupPeers.size ())
    {
      return;
    }

  TarakoGroupLeaderHeader gl_hdr;
  std::vector<LeaderCandidate> candidates;
  BuildAggregatedPayloadAndCandidates (gl_hdr, candidates);

  Ptr<Packet> lora_pkt = Create<Packet> ();
  lora_pkt->AddHeader (gl_hdr);
  if (m_loraDevice != nullptr)
    {
      m_loraDevice->Send (lora_pkt);
    }
  ++m_sentLoraCount;
  EmitSimEvent ("LORA_TX", "GW", "agg=" + std::to_string (gl_hdr.GetEntries ().size ()));
  m_bufferedPackets.clear ();

  NS_LOG_INFO ("GL aggregate TX id=" << m_nodeIndex
               << " ble=" << m_bleNetworkAddr
               << " agg_count=" << gl_hdr.GetEntries ().size ());

  if (!m_enableEqualization)
    {
      return;
    }

  const std::string next_leader_str = TarakoUtil::GetNextGroupLeader (candidates);
  if (next_leader_str.empty () || next_leader_str == m_bleNetworkAddr)
    {
      return;
    }

  const TarakoGroupDownlinkHeader dl_hdr (Mac16Address (next_leader_str.c_str ()));
  for (const auto& peer : m_groupPeers)
    {
      Ptr<Packet> dl_pkt = Create<Packet> ();
      dl_pkt->AddHeader (dl_hdr);
      if (m_lrWpanDevice != nullptr)
        {
          m_lrWpanDevice->Send (dl_pkt, Mac16Address (peer.ble_addr.c_str ()), 0);
        }
      ++m_sentBleCount;
      EmitSimEvent ("BLE_DL_TX", peer.ble_addr, "next=" + next_leader_str);
    }

  m_currentStatus = TarakoNodeStatus::GroupMember;
  m_leaderNodeAddr = next_leader_str;
  EmitSimEvent ("ROLE_GM", next_leader_str, "stepped_down");
  m_txEvent = Simulator::Schedule (m_connInterval, &TarakoApplication::OnActivate, this);
}

void
TarakoApplication::HandleMemberReceive (const std::string& src_addr, Ptr<Packet> packet)
{
  ++m_receivedBleCount;
  TarakoSimEvent rx_ev;
  rx_ev.time_s = Simulator::Now ().GetSeconds ();
  rx_ev.type = "BLE_RX";
  rx_ev.node_id = m_nodeIndex;
  rx_ev.src_ble = src_addr;
  rx_ev.dst_ble = m_bleNetworkAddr;
  rx_ev.detail = "at_gm";
  m_simEventTrace (rx_ev);

  Ptr<Packet> copy = packet->Copy ();
  TarakoGroupDownlinkHeader dl_hdr;
  if (copy->RemoveHeader (dl_hdr) > 0)
    {
      ApplyDownlinkTransition (dl_hdr);
    }

  NS_LOG_INFO ("GM RX id=" << m_nodeIndex
               << " ble=" << m_bleNetworkAddr
               << " from=" << src_addr
               << " status=" << m_currentStatus);
}

void
TarakoApplication::HandleLrWpanDataIndication (McpsDataIndicationParams params, Ptr<Packet> packet)
{
  std::ostringstream ble_src_addr;
  ble_src_addr << params.m_srcAddr;

  if (m_currentStatus == TarakoNodeStatus::GroupLeader)
    {
      HandleLeaderReceive (ble_src_addr.str (), packet);
    }
  else if (m_currentStatus == TarakoNodeStatus::GroupMember)
    {
      HandleMemberReceive (ble_src_addr.str (), packet);
    }
}

void
TarakoApplication::HandleLrWpanDataConfirm (McpsDataConfirmParams /*params*/)
{
}

std::string
TarakoApplication::ToString () const
{
  std::ostringstream ss;
  ss << "    -------------------------------------------------    \n"
     << "id                               : " << m_nodeIndex << "\n"
     << "lora network addr                : " << m_loraNetworkAddr << "\n"
     << "ble network addr                 : " << m_bleNetworkAddr << "\n"
     << "belong to                        : " << m_belongTo << "\n"
     << "geo position                     : " << m_geoPosition << "\n"
     << "current status                   : " << m_currentStatus << "\n"
     << "activate time                    : " << m_activateTime.GetSeconds () << "s\n"
     << "connection interval              : " << m_connInterval.GetSeconds () << "s\n"
     << "total energy consumption         : " << GetTotalEnergyConsumption () << "J\n"
     << "lorawan energy consumption       : " << m_loraEnergyConsumption << "J\n"
     << "ble energy consumption           : " << GetBleEnergyConsumption () << "J\n"
     << "sent packets by lora number      : " << m_sentLoraCount << "\n"
     << "received packets by lora number  : " << m_receivedLoraCount << "\n"
     << "sent packets by ble number       : " << m_sentBleCount << "\n"
     << "received packets by ble number   : " << m_receivedBleCount << "\n"
     << "group leader node addr           : " << m_leaderNodeAddr << "\n";
  for (const auto& peer : m_groupPeers)
    {
      ss << "lora: " << peer.lora_addr << ", ble: " << peer.ble_addr << "\n";
    }
  ss << "    -------------------------------------------------    \n";
  return ss.str ();
}

// --- Simple Accessors ---
void TarakoApplication::SetNodeIndex (uint32_t id) { m_nodeIndex = id; }
uint32_t TarakoApplication::GetNodeIndex () const { return m_nodeIndex; }
void TarakoApplication::SetBelongTo (const std::string& station_id) { m_belongTo = station_id; }
const std::string& TarakoApplication::GetBelongTo () const { return m_belongTo; }
void TarakoApplication::SetGeoPosition (const Vector& geo_pos) { m_geoPosition = geo_pos; }
Vector TarakoApplication::GetGeoPosition () const { return m_geoPosition; }
void TarakoApplication::SetActivationTime (Time activate_time) { m_activateTime = activate_time; }
Time TarakoApplication::GetActivationTime () const { return m_activateTime; }
void TarakoApplication::SetConnectionInterval (Time interval) { m_connInterval = interval; }
Time TarakoApplication::GetConnectionInterval () const { return m_connInterval; }
void TarakoApplication::SetEnableGrouping (bool enable) { m_enableGrouping = enable; }
bool TarakoApplication::IsGroupingEnabled () const { return m_enableGrouping; }
void TarakoApplication::SetEnableEqualization (bool enable) { m_enableEqualization = enable; }
bool TarakoApplication::IsEqualizationEnabled () const { return m_enableEqualization; }
void TarakoApplication::SetLoraNetDevice (Ptr<lorawan::LoraNetDevice> device) { m_loraDevice = device; }
Ptr<lorawan::LoraNetDevice> TarakoApplication::GetLoraNetDevice () const { return m_loraDevice; }
void TarakoApplication::SetLrWpanNetDevice (Ptr<LrWpanNetDevice> device) { m_lrWpanDevice = device; }
Ptr<LrWpanNetDevice> TarakoApplication::GetLrWpanNetDevice () const { return m_lrWpanDevice; }
void TarakoApplication::SetLoraNetworkAddress (uint32_t addr) { m_loraNetworkAddr = addr; }
uint32_t TarakoApplication::GetLoraNetworkAddress () const { return m_loraNetworkAddr; }
void TarakoApplication::SetBleNetworkAddress (const std::string& addr) { m_bleNetworkAddr = addr; }
const std::string& TarakoApplication::GetBleNetworkAddress () const { return m_bleNetworkAddr; }
void TarakoApplication::SetLeaderNodeAddress (const std::string& addr) { m_leaderNodeAddr = addr; }
const std::string& TarakoApplication::GetLeaderNodeAddress () const { return m_leaderNodeAddr; }
void TarakoApplication::SetCurrentStatus (TarakoNodeStatus status) { m_currentStatus = status; }
TarakoNodeStatus TarakoApplication::GetCurrentStatus () const { return m_currentStatus; }
void TarakoApplication::SetGroupPeers (const std::vector<GroupPeer>& peers) { m_groupPeers = peers; }
const std::vector<GroupPeer>& TarakoApplication::GetGroupPeers () const { return m_groupPeers; }
void TarakoApplication::SetLoraEnergyConsumption (double energy) { m_loraEnergyConsumption = energy; }
double TarakoApplication::GetLoraEnergyConsumption () const { return m_loraEnergyConsumption; }
double TarakoApplication::GetBleEnergyConsumption () const
{
  return m_enableGrouping ? CalcBleEnergy (m_sentBleCount, m_receivedBleCount) : 0.0;
}
double TarakoApplication::GetTotalEnergyConsumption () const
{
  return m_loraEnergyConsumption + GetBleEnergyConsumption ();
}
const std::vector<double>& TarakoApplication::GetLoraEnergyHistory () const { return m_loraEnergyHistory; }
uint32_t TarakoApplication::GetSentLoraCount () const { return m_sentLoraCount; }
uint32_t TarakoApplication::GetReceivedLoraCount () const { return m_receivedLoraCount; }
uint32_t TarakoApplication::GetSentBleCount () const { return m_sentBleCount; }
uint32_t TarakoApplication::GetReceivedBleCount () const { return m_receivedBleCount; }
size_t TarakoApplication::GetBufferedPacketCount () const { return m_bufferedPackets.size (); }
void TarakoApplication::IncrementReceivedLoraCount () { ++m_receivedLoraCount; }

} // namespace tarako
} // namespace ns3
