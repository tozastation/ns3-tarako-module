/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_UTIL_H
#define TARAKO_UTIL_H

// [C++のお作法] IWYU: 関数シグネチャで使用する標準ヘッダはすべて明示 include する。
#include "ns3/garbage_station.h"
#include "ns3/group_node.h"
#include "ns3/random-variable-stream.h"
#include "ns3/vector.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ns3 {
namespace tarako {

class TarakoUtil
{
public:
  static GarbageBoxStatus GetGarbageBoxStatus (GarbageBoxSensor* gs,
                                               uint32_t add,
                                               uint32_t max_volume);

  // [ns-3のお作法] 乱数は std::random_device / std::mt19937 ではなく必ず
  // ns3::RandomVariableStream (UniformRandomVariable) を使う。
  // これにより RngSeedManager::SetSeed / SetRun による完全な再現性が保証される。
  static int GetRandomInt (Ptr<UniformRandomVariable> rng, int begin, int end);

  // [C++のお作法] 文字列・コンテナ・構造体の読み取り専用引数は const T& で受け、
  // 不要なヒープコピーを避ける。
  static double ConvertStringToDouble (const std::string& value);

  static bool IsSupportedGarbageBoxType (const std::string& value);

  static std::vector<GarbageBox> GetGarbageBox (const std::string& csv_file);

  // [C++のお作法] ノードごとに毎回 CSV をディスクから開き直すのを避けるため、
  // ペア定義ファイルを 1 回だけ読んでルックアップ用マップを構築する。
  static std::unordered_map<std::string, std::vector<std::string>>
  LoadPairMap (const std::string& csv_file);

  static std::vector<std::string> GetPairGarbageBox (const std::string& csv_file,
                                                     const std::string& belong_to);

  static std::string GetFirstLeader (const std::vector<GroupPeer>& group_peers,
                                     uint32_t my_lora_addr,
                                     const std::string& my_ble_addr);

  static std::string GetNextGroupLeader (const std::vector<LeaderCandidate>& candidates);

  static bool IsMultipleNode (const GarbageBox& g_box);

  // [ns-3のお作法] 緯度・経度（度）を ns-3 の MobilityModel / PropagationLossModel が
  // 期待するメートル単位の直交座標 (ECEF) へ変換する。
  static Vector GeographicToCartesian (double latitude, double longitude, double altitude_m);

  // [ns-3のお作法] BuildingsHelper / ns3::Building の Box(xmin, xmax, ymin, ymax, 0, height)
  // と整合させるため、基準点 (origin_lat, origin_lon) を原点 (0, 0, 0) とする
  // 局所平面直交座標 (ENU: East=+x, North=+y, Up=+z [m]) へ変換する。
  static Vector GeographicToEnu (double latitude,
                                 double longitude,
                                 double altitude_m,
                                 double origin_lat,
                                 double origin_lon);

  static std::string GetCurrentTimeStamp ();
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_UTIL_H */
