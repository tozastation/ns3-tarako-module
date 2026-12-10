/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_GARBAGE_STATION_H
#define TARAKO_GARBAGE_STATION_H

#include <cstdint>
#include <ostream>
#include <string>

namespace ns3 {
namespace tarako {

// [C++のお作法] C++11 以降はスコープ付き列挙体 (enum class) を使う。
// 暗黙の int 変換を防ぎ、名前空間の汚染（EMPTY 等の衝突）を防止できる。
// また基底型を uint8_t に固定することで、パケットシリアライズ時のサイズも明確になる。
enum class GarbageBoxStatus : uint8_t
{
  EMPTY = 0,
  FILLED = 1,
  FULL = 2
};

inline std::ostream&
operator<< (std::ostream& os, GarbageBoxStatus status)
{
  switch (status)
    {
    case GarbageBoxStatus::EMPTY:
      return os << "EMPTY";
    case GarbageBoxStatus::FILLED:
      return os << "FILLED";
    case GarbageBoxStatus::FULL:
      return os << "FULL";
    default:
      return os << "UNKNOWN(" << static_cast<unsigned> (status) << ")";
    }
}

// [C++のお作法] メンバ変数はデフォルト初期化子 (= 0.0, = false) を付与し、
// 未初期化メンバによる未定義動作 (UB) を防ぐ。
struct GarbageBox
{
  std::string id;
  double longitude = 0.0;
  double latitude = 0.0;
  // Garbage Category
  bool burnable = false;
  bool incombustible = false;
  bool resource = false;

  GarbageBox () = default;
  GarbageBox (std::string box_id, double lon, double lat, bool b, bool inc, bool res)
    : id (std::move (box_id)),
      longitude (lon),
      latitude (lat),
      burnable (b),
      incombustible (inc),
      resource (res)
  {
  }
};

// [C++のお作法] 旧コードでは GarbageStation と GarbageBox が完全に同一のフィールドで
// 重複定義されていたため、型エイリアス (using) で統一する。
using GarbageStation = GarbageBox;

struct GarbageBoxSensor
{
  uint32_t current_volume = 0;
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_GARBAGE_STATION_H */
