/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_APPLICATION_H
#define TARAKO_APPLICATION_H

#include "ns3/application.h"
#include "ns3/event-id.h"
#include "ns3/garbage_station.h"
#include "ns3/group_node.h"
#include "ns3/lora-net-device.h"
#include "ns3/lr-wpan-mac.h"
#include "ns3/lr-wpan-net-device.h"
#include "ns3/nstime.h"
#include "ns3/payload.h"
#include "ns3/ptr.h"
#include "ns3/random-variable-stream.h"
#include "ns3/traced-callback.h"
#include "ns3/vector.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ns3 {
namespace tarako {

// ============================================================================
// [ns-3のお作法] ノードごとの状態・タイマー・送受信ロジックはフリー関数と生ポインタ
// で管理せず、ns3::Application の派生クラスとして実装する。
// これにより:
//   1. Ptr<TarakoApplication> による参照カウント管理でダングリングポインタを防げる
//   2. TypeId / Attribute で Config::SetDefault や Helper::SetAttribute が使える
//   3. StartApplication / StopApplication / DoDispose で安全なライフサイクル管理ができる
//   4. TracedCallback によりグローバル変数なしでイベントを外部へ通知できる
//   5. UniformRandomVariable + AssignStreams で完全な乱数再現性が得られる
// ============================================================================
class TarakoApplication : public Application
{
public:
  static TypeId GetTypeId ();

  TarakoApplication ();
  ~TarakoApplication () override;

  // [ns-3のお作法] 乱数ストリームを固定するための標準インターフェース。
  int64_t AssignStreams (int64_t stream);

  // --- Configuration Setters / Getters ---
  void SetNodeIndex (uint32_t id);
  uint32_t GetNodeIndex () const;

  void SetBelongTo (const std::string& station_id);
  const std::string& GetBelongTo () const;

  // 可視化ログ用に元の緯度・経度を保持する（ns-3 の MobilityModel にはメートル変換後の座標を設定）
  void SetGeoPosition (const Vector& geo_pos);
  Vector GetGeoPosition () const;

  void SetActivationTime (Time activate_time);
  Time GetActivationTime () const;

  void SetConnectionInterval (Time interval);
  Time GetConnectionInterval () const;

  void SetEnableGrouping (bool enable);
  bool IsGroupingEnabled () const;

  void SetEnableEqualization (bool enable);
  bool IsEqualizationEnabled () const;

  void SetLoraNetDevice (Ptr<lorawan::LoraNetDevice> device);
  Ptr<lorawan::LoraNetDevice> GetLoraNetDevice () const;

  void SetLrWpanNetDevice (Ptr<LrWpanNetDevice> device);
  Ptr<LrWpanNetDevice> GetLrWpanNetDevice () const;

  void SetLoraNetworkAddress (uint32_t addr);
  uint32_t GetLoraNetworkAddress () const;

  void SetBleNetworkAddress (const std::string& addr);
  const std::string& GetBleNetworkAddress () const;

  void SetLeaderNodeAddress (const std::string& addr);
  const std::string& GetLeaderNodeAddress () const;

  void SetCurrentStatus (TarakoNodeStatus status);
  TarakoNodeStatus GetCurrentStatus () const;

  void SetGroupPeers (const std::vector<GroupPeer>& peers);
  const std::vector<GroupPeer>& GetGroupPeers () const;

  // --- Metrics / Telemetry ---
  void SetLoraEnergyConsumption (double energy);
  double GetLoraEnergyConsumption () const;
  double GetBleEnergyConsumption () const;
  double GetTotalEnergyConsumption () const;
  const std::vector<double>& GetLoraEnergyHistory () const;

  uint32_t GetSentLoraCount () const;
  uint32_t GetReceivedLoraCount () const;
  uint32_t GetSentBleCount () const;
  uint32_t GetReceivedBleCount () const;
  size_t GetBufferedPacketCount () const;

  void IncrementReceivedLoraCount ();

  // --- Callbacks & Unit-Testable State Transitions ---
  // [ns-3のお作法] メンバ関数コールバックとして EnergyModel の TraceSource に直接接続できる。
  void OnLoRaWANEnergyConsumptionChange (double old_value, double new_value);

  void BuildAggregatedPayloadAndCandidates (TarakoGroupLeaderHeader& out_header,
                                            std::vector<LeaderCandidate>& out_candidates) const;
  void ApplyDownlinkTransition (const TarakoGroupDownlinkHeader& downlink);
  void HandleLeaderReceive (const std::string& src_addr, Ptr<Packet> packet);
  void HandleMemberReceive (const std::string& src_addr, Ptr<Packet> packet);

  // [C++のお作法] オブジェクトを変更しない文字列表現メソッドは const にする。
  std::string ToString () const;

protected:
  void DoDispose () override;

private:
  void StartApplication () override;
  void StopApplication () override;

  void OnActivate ();
  void HandleLrWpanDataIndication (McpsDataIndicationParams params, Ptr<Packet> packet);
  void HandleLrWpanDataConfirm (McpsDataConfirmParams params);
  void EmitSimEvent (const std::string& type,
                     const std::string& dst_ble,
                     const std::string& detail = "") const;

  // Basic Info
  uint32_t m_nodeIndex = 0;
  std::string m_belongTo;
  Vector m_geoPosition;
  Time m_activateTime = Minutes (1);
  Time m_connInterval = Minutes (10);

  // Group State
  TarakoNodeStatus m_currentStatus = TarakoNodeStatus::OnlyLoRaWAN;
  std::string m_leaderNodeAddr;
  std::vector<GroupPeer> m_groupPeers;
  bool m_enableGrouping = false;
  bool m_enableEqualization = false;

  // LoRaWAN
  uint32_t m_loraNetworkAddr = 0;
  double m_loraEnergyConsumption = 0.0;
  std::vector<double> m_loraEnergyHistory;

  // BLE (LR-WPAN modeled)
  std::string m_bleNetworkAddr;
  std::vector<BufferedMemberPacket> m_bufferedPackets;

  // [C++のお作法] 全パケットの Ptr<Packet> をシミュレーション終了まで全件保持すると
  // 長時間実行でメモリを圧迫する。統計用途には件数カウンタのみを保持する。
  uint32_t m_sentLoraCount = 0;
  uint32_t m_receivedLoraCount = 0;
  uint32_t m_sentBleCount = 0;
  uint32_t m_receivedBleCount = 0;

  // NetDevice & ns-3 Runtime Objects
  Ptr<lorawan::LoraNetDevice> m_loraDevice;
  Ptr<LrWpanNetDevice> m_lrWpanDevice;
  Ptr<UniformRandomVariable> m_rng;
  EventId m_txEvent;

  // Sensor
  GarbageBoxSensor m_sensor;

  // [ns-3のお作法] イベント通知はグローバル変数ではなく TracedCallback で公開する。
  TracedCallback<const TarakoSimEvent&> m_simEventTrace;
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_APPLICATION_H */
