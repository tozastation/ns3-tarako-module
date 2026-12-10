/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/util.h"

#include "ns3/assert.h"
#include "ns3/const.h"
#include "ns3/csv.h"
#include "ns3/geographic-positions.h"

#include <chrono>
#include <cmath>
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

std::string
StripQuotesAndCr (const std::string& s)
{
  size_t start = 0;
  size_t end = s.size ();
  while (end > start && (s[end - 1] == '\r' || s[end - 1] == ' '))
    {
      --end;
    }
  while (start < end && s[start] == ' ')
    {
      ++start;
    }
  if (end - start >= 2 && s[start] == '"' && s[end - 1] == '"')
    {
      ++start;
      --end;
    }
  return s.substr (start, end - start);
}

bool
IsNumericField (const std::string& s)
{
  const std::string cleaned = StripQuotesAndCr (s);
  if (cleaned.empty ())
    {
      return false;
    }
  try
    {
      size_t pos = 0;
      (void) std::stod (cleaned, &pos);
      return pos == cleaned.size ();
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

  if (data.empty ())
    {
      return g_boxes;
    }

  // [自治体データ対応] 6列の簡易CSV (ID,lat,lon,burn,incomb,res) と、
  // 10列の東浦町公式オープンデータCSV ("自治体コード","ID","名称","地区名","緯度","経度","区分","もえる","もえない","資源")
  // の両方を自動判別してパースする。
  const bool is_official_10col = (data[0].size () >= 10);
  const size_t col_id = is_official_10col ? 1 : TarakoConst::ID;
  const size_t col_lat = is_official_10col ? 4 : TarakoConst::LATITUDE;
  const size_t col_lon = is_official_10col ? 5 : TarakoConst::LONGITUDE;
  const size_t col_burn = is_official_10col ? 7 : TarakoConst::BURNABLE;
  const size_t col_incomb = is_official_10col ? 8 : TarakoConst::INCOMBUSTIBLE;
  const size_t col_res = is_official_10col ? 9 : TarakoConst::RESOURCE;

  size_t start_row = 0;
  if (data[0].size () > col_lat && !IsNumericField (data[0][col_lat]))
    {
      start_row = 1;
    }

  g_boxes.reserve (data.size () - start_row);
  for (size_t row = start_row; row < data.size (); ++row)
    {
      // [C++のお作法] 行ベクタを値コピーせず const auto& で参照する。
      const auto& rec = data[row];
      if (rec.size () <= col_res)
        {
          continue;
        }
      const std::string lat_str = StripQuotesAndCr (rec[col_lat]);
      const std::string lon_str = StripQuotesAndCr (rec[col_lon]);
      if (!IsNumericField (lat_str) || !IsNumericField (lon_str))
        {
          continue;
        }
      GarbageBox g_box;
      g_box.id = StripQuotesAndCr (rec[col_id]);
      g_box.latitude = std::stod (lat_str);
      g_box.longitude = std::stod (lon_str);
      g_box.burnable = TarakoUtil::IsSupportedGarbageBoxType (StripQuotesAndCr (rec[col_burn]));
      g_box.incombustible =
          TarakoUtil::IsSupportedGarbageBoxType (StripQuotesAndCr (rec[col_incomb]));
      g_box.resource = TarakoUtil::IsSupportedGarbageBoxType (StripQuotesAndCr (rec[col_res]));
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

Vector
TarakoUtil::GeographicToEnu (double latitude,
                             double longitude,
                             double altitude_m,
                             double origin_lat,
                             double origin_lon)
{
  // [ns-3のお作法] 自治体スケール（数 km 四方）で ns3::Building (z = 0..height) と
  // 組み合わせる場合、地球中心座標 (ECEF) ではなく基準点を原点 (0,0,0) とする
  // ENU 局所平面直交座標（メートル）を使うことで、建物の高さ方向 (Z) が正しく一致する。
  constexpr double kMetersPerDegLat = 111320.0;
  constexpr double kPi = 3.14159265358979323846;
  const double cos_lat0 = std::cos (origin_lat * kPi / 180.0);
  const double x_east_m = (longitude - origin_lon) * kMetersPerDegLat * cos_lat0;
  const double y_north_m = (latitude - origin_lat) * kMetersPerDegLat;
  return Vector (x_east_m, y_north_m, altitude_m);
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
