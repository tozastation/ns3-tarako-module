/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/util.h"

#include "ns3/assert.h"
#include "ns3/const.h"
#include "ns3/csv.h"
#include "ns3/geographic-positions.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace ns3 {
namespace tarako {

GarbageBoxStatus
TarakoUtil::GetGarbageBoxStatus (GarbageBoxSensor* gs, uint32_t add, uint32_t max_volume)
{
  NS_ASSERT_MSG (gs != nullptr, "GarbageBoxSensor pointer must not be null");
  if (gs->current_volume == 0)
    {
      gs->current_volume += add;
      return GarbageBoxStatus::EMPTY;
    }
  else if (gs->current_volume < max_volume)
    {
      gs->current_volume += add;
      return GarbageBoxStatus::FILLED;
    }
  else
    {
      gs->current_volume = 0;
      return GarbageBoxStatus::FULL;
    }
}

int
TarakoUtil::GetRandomInt (Ptr<UniformRandomVariable> rng, int begin, int end)
{
  NS_ASSERT_MSG (rng != nullptr, "UniformRandomVariable must not be null");
  NS_ASSERT_MSG (begin <= end, "Random range begin must be <= end");
  // [ns-3のお作法] GetInteger(min, max) は閉区間 [min, max] の一様整数乱数を返す。
  return static_cast<int> (rng->GetInteger (begin, end));
}

double
TarakoUtil::ConvertStringToDouble (const std::string& value)
{
  return std::stod (value);
}

bool
TarakoUtil::IsSupportedGarbageBoxType (const std::string& value)
{
  std::string trimmed = value;
  if (!trimmed.empty () && trimmed.back () == '\r')
    {
      trimmed.pop_back ();
    }
  if (trimmed == "○")
    {
      return true;
    }
  if (trimmed.empty ())
    {
      return false;
    }
  try
    {
      return std::stoi (trimmed) != 0;
    }
  catch (const std::exception&)
    {
      return false;
    }
}

namespace {

bool
IsNumericField (const std::string& s)
{
  if (s.empty ())
    {
      return false;
    }
  try
    {
      size_t pos = 0;
      (void) std::stod (s, &pos);
      return pos == s.size ();
    }
  catch (const std::exception&)
    {
      return false;
    }
}

} // namespace

std::vector<GarbageBox>
TarakoUtil::GetGarbageBox (const std::string& csv_file)
{
  std::vector<std::vector<std::string>> data;
  std::vector<GarbageBox> g_boxes;
  Csv obj_csv (csv_file);
  if (!obj_csv.GetCsv (data))
    {
      // [C++のお作法] `throw 1;` のような整数リテラルではなく、std::exception 派生の
      // 標準例外クラスを投げることで、呼び出し側の catch (const std::exception&) で捕捉できる。
      throw std::runtime_error ("Failed to open garbage box CSV file: " + csv_file);
    }

  size_t start_row = 0;
  if (!data.empty () && data[0].size () > TarakoConst::LATITUDE
      && !IsNumericField (data[0][TarakoConst::LATITUDE]))
    {
      start_row = 1;
    }

  g_boxes.reserve (data.size () - start_row);
  for (size_t row = start_row; row < data.size (); ++row)
    {
      // [C++のお作法] 行ベクタを値コピーせず const auto& で参照する。
      const auto& rec = data[row];
      if (rec.size () <= TarakoConst::RESOURCE)
        {
          continue;
        }
      GarbageBox g_box;
      g_box.id = rec[TarakoConst::ID];
      g_box.latitude = std::stod (rec[TarakoConst::LATITUDE]);
      g_box.longitude = std::stod (rec[TarakoConst::LONGITUDE]);
      g_box.burnable = TarakoUtil::IsSupportedGarbageBoxType (rec[TarakoConst::BURNABLE]);
      g_box.incombustible = TarakoUtil::IsSupportedGarbageBoxType (rec[TarakoConst::INCOMBUSTIBLE]);
      g_box.resource = TarakoUtil::IsSupportedGarbageBoxType (rec[TarakoConst::RESOURCE]);
      g_boxes.push_back (std::move (g_box));
    }
  return g_boxes;
}

std::unordered_map<std::string, std::vector<std::string>>
TarakoUtil::LoadPairMap (const std::string& csv_file)
{
  std::vector<std::vector<std::string>> data;
  Csv obj_csv (csv_file);
  if (!obj_csv.GetCsv (data))
    {
      throw std::runtime_error ("Failed to open pair CSV file: " + csv_file);
    }

  std::unordered_map<std::string, std::vector<std::string>> pair_map;
  pair_map.reserve (data.size ());
  for (const auto& rec : data)
    {
      if (rec.empty ())
        {
          continue;
        }
      const std::string& base = rec[0];
      auto& peers = pair_map[base];
      for (size_t i = 1; i < rec.size (); ++i)
        {
          std::string v = rec[i];
          if (!v.empty () && v.back () == '\r')
            {
              v.pop_back ();
            }
          if (!v.empty () && base != v)
            {
              peers.push_back (std::move (v));
            }
        }
    }
  return pair_map;
}

std::vector<std::string>
TarakoUtil::GetPairGarbageBox (const std::string& csv_file, const std::string& belong_to)
{
  const auto pair_map = LoadPairMap (csv_file);
  const auto it = pair_map.find (belong_to);
  if (it == pair_map.end ())
    {
      return {};
    }
  return it->second;
}

std::string
TarakoUtil::GetFirstLeader (const std::vector<GroupPeer>& group_peers,
                            uint32_t my_lora_addr,
                            const std::string& my_ble_addr)
{
  uint32_t min_lora_addr = my_lora_addr;
  std::string leader_ble_addr = my_ble_addr;
  for (const auto& peer : group_peers)
    {
      if (min_lora_addr > peer.lora_addr)
        {
          min_lora_addr = peer.lora_addr;
          leader_ble_addr = peer.ble_addr;
        }
    }
  return leader_ble_addr;
}

std::string
TarakoUtil::GetNextGroupLeader (const std::vector<LeaderCandidate>& candidates)
{
  if (candidates.empty ())
    {
      return "";
    }
  std::string next_group_leader = candidates[0].ble_addr;
  double lowest_energy = candidates[0].total_energy;
  for (const auto& candidate : candidates)
    {
      if (lowest_energy > candidate.total_energy)
        {
          lowest_energy = candidate.total_energy;
          next_group_leader = candidate.ble_addr;
        }
    }
  return next_group_leader;
}

bool
TarakoUtil::IsMultipleNode (const GarbageBox& g_box)
{
  int count = 0;
  if (g_box.burnable)
    {
      ++count;
    }
  if (g_box.incombustible)
    {
      ++count;
    }
  if (g_box.resource)
    {
      ++count;
    }
  return count > 1;
}

Vector
TarakoUtil::GeographicToCartesian (double latitude, double longitude, double altitude_m)
{
  // [ns-3のお作法] ns3::GeographicPositions::GeographicToCartesianCoordinates を用いて
  // 緯度・経度（度）＋高度（m）をメートル単位の直交座標 (ECEF) へ変換する。
  // 2 点間のユークリッド距離が実空間のメートル距離と一致し、伝搬損失モデルが正しく機能する。
  return GeographicPositions::GeographicToCartesianCoordinates (latitude,
                                                                longitude,
                                                                altitude_m,
                                                                GeographicPositions::SPHERE);
}

std::string
TarakoUtil::GetCurrentTimeStamp ()
{
  const auto now = std::chrono::system_clock::now ();
  const std::time_t now_c = std::chrono::system_clock::to_time_t (now);
  // [C++のお作法] std::localtime は静的バッファを返すためスレッドセーフでない。
  // POSIX 環境では localtime_r を使って呼び出し側のスタック変数へ安全に書き込む。
  std::tm local_tm{};
  localtime_r (&now_c, &local_tm);
  std::stringstream ss;
  ss << std::put_time (&local_tm, "%Y%m%d_%H%M%S");
  return ss.str ();
}

} // namespace tarako
} // namespace ns3
