/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_PAYLOAD_H
#define TARAKO_PAYLOAD_H

#include "ns3/garbage_station.h"
#include "ns3/header.h"
#include "ns3/mac16-address.h"

#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace ns3 {
namespace tarako {

// [C++のお作法] std::tuple<std::string, GarbageBoxStatus> のように std::get<0> で
// 参照するよりも、意味のあるフィールド名を持つ構造体を使う方が可読性・型安全性が高い。
struct LeaderNodeStatusEntry
{
  std::string ble_addr;
  GarbageBoxStatus status = GarbageBoxStatus::EMPTY;

  // [C++11のお作法] C++11 ではデフォルトメンバ初期化子を持つ struct はアグリゲート扱い
  // にならないため、コンストラクタを明示定義して初期化を安全にする（C++14 以降は不要）。
  LeaderNodeStatusEntry () = default;
  LeaderNodeStatusEntry (std::string addr, GarbageBoxStatus st)
    : ble_addr (std::move (addr)), status (st)
  {
  }
};

// ============================================================================
// [ns-3のお作法] パケットのペイロード／プロトコルメッセージは生の memcpy ではなく
// ns3::Header の派生クラスとして実装し、Packet::AddHeader / RemoveHeader を使う。
// これにより:
//   1. 構造体パディングやエンディアン（バイトオーダ）に依存しない直列化ができる
//   2. Packet::Print() や PacketMetadata・PCAP トレースで中身を人間が読める
//   3. ns-3 の TypeId / Object システムと整合する
// ============================================================================

/**
 * \brief 単独 LoRaWAN ノードが送信するゴミ箱状態ヘッダ（4 bytes, ネットワークバイトオーダ）
 *
 * 注意: signetlabdei/lorawan v0.3.0 の NetworkStatus::GetEndDeviceStatus に
 * SetAsUplink() 忘れの既知バグがあり、ADR 有効時の LinkAdrAns (2B) を LinkAdrReq (5B)
 * と誤読して 3B 余分に読むため、LoRaWAN ペイロードは最低 4B を確保する。
 */
class LoRaWANPayloadHeader : public Header
{
public:
  LoRaWANPayloadHeader ();
  explicit LoRaWANPayloadHeader (GarbageBoxStatus status);

  static TypeId GetTypeId ();
  TypeId GetInstanceTypeId () const override;
  uint32_t GetSerializedSize () const override;
  void Serialize (Buffer::Iterator start) const override;
  uint32_t Deserialize (Buffer::Iterator start) override;
  void Print (std::ostream& os) const override;

  GarbageBoxStatus GetStatus () const;
  void SetStatus (GarbageBoxStatus status);

private:
  GarbageBoxStatus m_status = GarbageBoxStatus::EMPTY;
};

/**
 * \brief グループメンバー (GM) が BLE 経由で GL へ送る状態・消費電力ヘッダ（13 bytes）
 *
 * フォーマット（ネットワークバイトオーダ）:
 *   [1 byte: GarbageBoxStatus] [8 bytes: IEEE 754 double lora_energy] [4 bytes: uint32_t cnt_ble]
 */
class TarakoGroupMemberHeader : public Header
{
public:
  TarakoGroupMemberHeader ();
  TarakoGroupMemberHeader (GarbageBoxStatus status, double lora_energy, uint32_t cnt_ble);

  static TypeId GetTypeId ();
  TypeId GetInstanceTypeId () const override;
  uint32_t GetSerializedSize () const override;
  void Serialize (Buffer::Iterator start) const override;
  uint32_t Deserialize (Buffer::Iterator start) override;
  void Print (std::ostream& os) const override;

  GarbageBoxStatus GetStatus () const;
  double GetLoraEnergyConsumption () const;
  uint32_t GetBlePacketCount () const;

  void SetStatus (GarbageBoxStatus status);
  void SetLoraEnergyConsumption (double energy);
  void SetBlePacketCount (uint32_t count);

private:
  GarbageBoxStatus m_status = GarbageBoxStatus::EMPTY;
  double m_loraEnergyConsumption = 0.0;
  // [C++のお作法] パケット件数は負になり得ないため int ではなく uint32_t を用いる。
  uint32_t m_blePacketCount = 0;
};

/**
 * \brief グループリーダー (GL) が LoRaWAN で集約送信する可変長ヘッダ
 *
 * フォーマット（ネットワークバイトオーダ）:
 *   [4 bytes: entry_count]
 *   entry_count 回繰り返し:
 *     [4 bytes: addr_len] [addr_len bytes: ASCII ble_addr] [1 byte: GarbageBoxStatus]
 */
class TarakoGroupLeaderHeader : public Header
{
public:
  TarakoGroupLeaderHeader ();

  static TypeId GetTypeId ();
  TypeId GetInstanceTypeId () const override;
  uint32_t GetSerializedSize () const override;
  void Serialize (Buffer::Iterator start) const override;
  uint32_t Deserialize (Buffer::Iterator start) override;
  void Print (std::ostream& os) const override;

  void Clear ();
  void AddEntry (const std::string& ble_addr, GarbageBoxStatus status);
  const std::vector<LeaderNodeStatusEntry>& GetEntries () const;

private:
  std::vector<LeaderNodeStatusEntry> m_entries;
};

/**
 * \brief GL が次期 GL を通知するために BLE ダウンリンクで送信するヘッダ（2 bytes）
 */
class TarakoGroupDownlinkHeader : public Header
{
public:
  TarakoGroupDownlinkHeader ();
  explicit TarakoGroupDownlinkHeader (Mac16Address next_leader);

  static TypeId GetTypeId ();
  TypeId GetInstanceTypeId () const override;
  uint32_t GetSerializedSize () const override;
  void Serialize (Buffer::Iterator start) const override;
  uint32_t Deserialize (Buffer::Iterator start) override;
  void Print (std::ostream& os) const override;

  Mac16Address GetNextLeaderAddress () const;
  void SetNextLeaderAddress (Mac16Address addr);

private:
  Mac16Address m_nextLeader;
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_PAYLOAD_H */
