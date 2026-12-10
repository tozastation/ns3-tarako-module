/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/payload.h"

#include "ns3/log.h"

#include <cstring>

namespace ns3 {
namespace tarako {

NS_LOG_COMPONENT_DEFINE ("TarakoPayload");

// [ns-3のお作法] Header / Object サブクラスは .cc で NS_OBJECT_ENSURE_REGISTERED を
// 宣言することで、起動時に TypeId システムへ自動登録される。
NS_OBJECT_ENSURE_REGISTERED (LoRaWANPayloadHeader);
NS_OBJECT_ENSURE_REGISTERED (TarakoGroupMemberHeader);
NS_OBJECT_ENSURE_REGISTERED (TarakoGroupLeaderHeader);
NS_OBJECT_ENSURE_REGISTERED (TarakoGroupDownlinkHeader);

namespace {

// [C++のお作法] double と uint64_t のビット変換に reinterpret_cast を使うと
// Strict Aliasing 違反（未定義動作）になる。std::memcpy は最適化でレジスタ移動に
// 展開される合法かつ安全な方法（C++20 の std::bit_cast 相当）。
uint64_t
DoubleToBits (double value)
{
  static_assert (sizeof (double) == sizeof (uint64_t), "IEEE 754 64-bit double required");
  uint64_t bits = 0;
  std::memcpy (&bits, &value, sizeof (bits));
  return bits;
}

double
BitsToDouble (uint64_t bits)
{
  static_assert (sizeof (double) == sizeof (uint64_t), "IEEE 754 64-bit double required");
  double value = 0.0;
  std::memcpy (&value, &bits, sizeof (value));
  return value;
}

} // namespace

// ============================================================================
// LoRaWANPayloadHeader
// ============================================================================

LoRaWANPayloadHeader::LoRaWANPayloadHeader () = default;

LoRaWANPayloadHeader::LoRaWANPayloadHeader (GarbageBoxStatus status)
  : m_status (status)
{
}

TypeId
LoRaWANPayloadHeader::GetTypeId ()
{
  static TypeId tid = TypeId ("ns3::tarako::LoRaWANPayloadHeader")
                          .SetParent<Header> ()
                          .SetGroupName ("Tarako")
                          .AddConstructor<LoRaWANPayloadHeader> ();
  return tid;
}

TypeId
LoRaWANPayloadHeader::GetInstanceTypeId () const
{
  return GetTypeId ();
}

uint32_t
LoRaWANPayloadHeader::GetSerializedSize () const
{
  return 4;
}

void
LoRaWANPayloadHeader::Serialize (Buffer::Iterator start) const
{
  start.WriteHtonU32 (static_cast<uint32_t> (m_status));
}

uint32_t
LoRaWANPayloadHeader::Deserialize (Buffer::Iterator start)
{
  if (start.GetRemainingSize () < GetSerializedSize ())
    {
      NS_LOG_WARN ("LoRaWANPayloadHeader truncated");
      return 0;
    }
  m_status = static_cast<GarbageBoxStatus> (start.ReadNtohU32 ());
  return GetSerializedSize ();
}

void
LoRaWANPayloadHeader::Print (std::ostream& os) const
{
  os << "LoRaWANPayload(status=" << m_status << ")";
}

GarbageBoxStatus
LoRaWANPayloadHeader::GetStatus () const
{
  return m_status;
}

void
LoRaWANPayloadHeader::SetStatus (GarbageBoxStatus status)
{
  m_status = status;
}

// ============================================================================
// TarakoGroupMemberHeader
// ============================================================================

TarakoGroupMemberHeader::TarakoGroupMemberHeader () = default;

TarakoGroupMemberHeader::TarakoGroupMemberHeader (GarbageBoxStatus status,
                                                  double lora_energy,
                                                  uint32_t cnt_ble)
  : m_status (status),
    m_loraEnergyConsumption (lora_energy),
    m_blePacketCount (cnt_ble)
{
}

TypeId
TarakoGroupMemberHeader::GetTypeId ()
{
  static TypeId tid = TypeId ("ns3::tarako::TarakoGroupMemberHeader")
                          .SetParent<Header> ()
                          .SetGroupName ("Tarako")
                          .AddConstructor<TarakoGroupMemberHeader> ();
  return tid;
}

TypeId
TarakoGroupMemberHeader::GetInstanceTypeId () const
{
  return GetTypeId ();
}

uint32_t
TarakoGroupMemberHeader::GetSerializedSize () const
{
  return 1 + 8 + 4; // status (1) + lora_energy (8) + cnt_ble (4) = 13 bytes
}

void
TarakoGroupMemberHeader::Serialize (Buffer::Iterator start) const
{
  start.WriteU8 (static_cast<uint8_t> (m_status));
  start.WriteHtonU64 (DoubleToBits (m_loraEnergyConsumption));
  start.WriteHtonU32 (m_blePacketCount);
}

uint32_t
TarakoGroupMemberHeader::Deserialize (Buffer::Iterator start)
{
  if (start.GetRemainingSize () < GetSerializedSize ())
    {
      NS_LOG_WARN ("TarakoGroupMemberHeader truncated");
      return 0;
    }
  m_status = static_cast<GarbageBoxStatus> (start.ReadU8 ());
  m_loraEnergyConsumption = BitsToDouble (start.ReadNtohU64 ());
  m_blePacketCount = start.ReadNtohU32 ();
  return GetSerializedSize ();
}

void
TarakoGroupMemberHeader::Print (std::ostream& os) const
{
  os << "TarakoGroupMember(status=" << m_status
     << ", lora_energy=" << m_loraEnergyConsumption
     << ", cnt_ble=" << m_blePacketCount << ")";
}

GarbageBoxStatus
TarakoGroupMemberHeader::GetStatus () const
{
  return m_status;
}

double
TarakoGroupMemberHeader::GetLoraEnergyConsumption () const
{
  return m_loraEnergyConsumption;
}

uint32_t
TarakoGroupMemberHeader::GetBlePacketCount () const
{
  return m_blePacketCount;
}

void
TarakoGroupMemberHeader::SetStatus (GarbageBoxStatus status)
{
  m_status = status;
}

void
TarakoGroupMemberHeader::SetLoraEnergyConsumption (double energy)
{
  m_loraEnergyConsumption = energy;
}

void
TarakoGroupMemberHeader::SetBlePacketCount (uint32_t count)
{
  m_blePacketCount = count;
}

// ============================================================================
// TarakoGroupLeaderHeader
// ============================================================================

TarakoGroupLeaderHeader::TarakoGroupLeaderHeader () = default;

TypeId
TarakoGroupLeaderHeader::GetTypeId ()
{
  static TypeId tid = TypeId ("ns3::tarako::TarakoGroupLeaderHeader")
                          .SetParent<Header> ()
                          .SetGroupName ("Tarako")
                          .AddConstructor<TarakoGroupLeaderHeader> ();
  return tid;
}

TypeId
TarakoGroupLeaderHeader::GetInstanceTypeId () const
{
  return GetTypeId ();
}

uint32_t
TarakoGroupLeaderHeader::GetSerializedSize () const
{
  uint32_t total = 4; // entry_count
  for (const auto& entry : m_entries)
    {
      total += 4 + static_cast<uint32_t> (entry.ble_addr.size ()) + 1;
    }
  return total;
}

void
TarakoGroupLeaderHeader::Serialize (Buffer::Iterator start) const
{
  start.WriteHtonU32 (static_cast<uint32_t> (m_entries.size ()));
  for (const auto& entry : m_entries)
    {
      start.WriteHtonU32 (static_cast<uint32_t> (entry.ble_addr.size ()));
      if (!entry.ble_addr.empty ())
        {
          start.Write (reinterpret_cast<const uint8_t*> (entry.ble_addr.data ()),
                       static_cast<uint32_t> (entry.ble_addr.size ()));
        }
      start.WriteU8 (static_cast<uint8_t> (entry.status));
    }
}

uint32_t
TarakoGroupLeaderHeader::Deserialize (Buffer::Iterator start)
{
  m_entries.clear ();
  if (start.GetRemainingSize () < 4)
    {
      NS_LOG_WARN ("TarakoGroupLeaderHeader truncated at count");
      return 0;
    }

  const uint32_t initial_remaining = start.GetRemainingSize ();
  const uint32_t count = start.ReadNtohU32 ();

  for (uint32_t i = 0; i < count; ++i)
    {
      if (start.GetRemainingSize () < 4)
        {
          NS_LOG_WARN ("TarakoGroupLeaderHeader truncated at addr_len");
          m_entries.clear ();
          return 0;
        }
      const uint32_t addr_len = start.ReadNtohU32 ();

      // [C++のお作法] 境界チェックでは `offset + addr_len + 1 > size` のように加算すると
      // 破損データの巨大な addr_len で符号なし整数オーバーフローが起きる。
      // 残りバイト数から引き算して比較することでオーバーフローを完全に防げる。
      if (start.GetRemainingSize () < 1 || addr_len > start.GetRemainingSize () - 1)
        {
          NS_LOG_WARN ("TarakoGroupLeaderHeader truncated at entry payload");
          m_entries.clear ();
          return 0;
        }

      std::string addr (addr_len, '\0');
      if (addr_len > 0)
        {
          start.Read (reinterpret_cast<uint8_t*> (&addr[0]), addr_len);
        }
      const GarbageBoxStatus status = static_cast<GarbageBoxStatus> (start.ReadU8 ());
      m_entries.push_back (LeaderNodeStatusEntry{std::move (addr), status});
    }

  return initial_remaining - start.GetRemainingSize ();
}

void
TarakoGroupLeaderHeader::Print (std::ostream& os) const
{
  os << "TarakoGroupLeader(entries=" << m_entries.size () << ")";
}

void
TarakoGroupLeaderHeader::Clear ()
{
  m_entries.clear ();
}

void
TarakoGroupLeaderHeader::AddEntry (const std::string& ble_addr, GarbageBoxStatus status)
{
  m_entries.push_back (LeaderNodeStatusEntry{ble_addr, status});
}

const std::vector<LeaderNodeStatusEntry>&
TarakoGroupLeaderHeader::GetEntries () const
{
  return m_entries;
}

// ============================================================================
// TarakoGroupDownlinkHeader
// ============================================================================

TarakoGroupDownlinkHeader::TarakoGroupDownlinkHeader () = default;

TarakoGroupDownlinkHeader::TarakoGroupDownlinkHeader (Mac16Address next_leader)
  : m_nextLeader (next_leader)
{
}

TypeId
TarakoGroupDownlinkHeader::GetTypeId ()
{
  static TypeId tid = TypeId ("ns3::tarako::TarakoGroupDownlinkHeader")
                          .SetParent<Header> ()
                          .SetGroupName ("Tarako")
                          .AddConstructor<TarakoGroupDownlinkHeader> ();
  return tid;
}

TypeId
TarakoGroupDownlinkHeader::GetInstanceTypeId () const
{
  return GetTypeId ();
}

uint32_t
TarakoGroupDownlinkHeader::GetSerializedSize () const
{
  return 2; // Mac16Address is 2 bytes
}

void
TarakoGroupDownlinkHeader::Serialize (Buffer::Iterator start) const
{
  uint8_t buf[2] = {0, 0};
  m_nextLeader.CopyTo (buf);
  start.Write (buf, 2);
}

uint32_t
TarakoGroupDownlinkHeader::Deserialize (Buffer::Iterator start)
{
  if (start.GetRemainingSize () < GetSerializedSize ())
    {
      NS_LOG_WARN ("TarakoGroupDownlinkHeader truncated");
      return 0;
    }
  uint8_t buf[2] = {0, 0};
  start.Read (buf, 2);
  m_nextLeader.CopyFrom (buf);
  return GetSerializedSize ();
}

void
TarakoGroupDownlinkHeader::Print (std::ostream& os) const
{
  os << "TarakoGroupDownlink(next_leader=" << m_nextLeader << ")";
}

Mac16Address
TarakoGroupDownlinkHeader::GetNextLeaderAddress () const
{
  return m_nextLeader;
}

void
TarakoGroupDownlinkHeader::SetNextLeaderAddress (Mac16Address addr)
{
  m_nextLeader = addr;
}

} // namespace tarako
} // namespace ns3
