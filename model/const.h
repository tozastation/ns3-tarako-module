/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_CONST_H
#define TARAKO_CONST_H

#include <cstddef>
#include <cstdint>

namespace ns3 {
namespace tarako {

// [C++のお作法] 状態を持たない定数群は class ではなく namespace + constexpr で定義する。
// これにより不要なインスタンス化を防ぎ、ヘッダのみでのコンパイル時定数展開が可能になる。
// （旧コードでは未使用の "ns3/timer.h" の include や SIMURATION_TIME のタイポもあったため整理）
namespace TarakoConst {

// Garbage Box Option
constexpr uint32_t INTERVAL = 10;
constexpr uint32_t GARBAGE_BOX_VOLUME = 70; // UNIT: L
constexpr int RANDOM_VALUE_RANGE_BEGIN = 1;
constexpr int RANDOM_VALUE_RANGE_END = 6;

// CSV Column Indices
constexpr size_t ID = 0;
constexpr size_t LATITUDE = 1;
constexpr size_t LONGITUDE = 2;
constexpr size_t BURNABLE = 3;
constexpr size_t INCOMBUSTIBLE = 4;
constexpr size_t RESOURCE = 5;

// Group Option Defaults
constexpr bool EnableGrouping = true;
constexpr bool EnablePairingGroup = true;
constexpr bool EnableEqualization = true;
constexpr int SIMULATION_TIME = 24;    // Hours
constexpr int ACTIVATION_INTERVAL = 10; // Seconds

// Co-located garbage boxes at the same station are offset in meters (Cartesian coordinates)
// [ns-3のお作法] MobilityModel はメートル単位で距離計算するため、同一ステーション内の
// 複数ノードのオフセットも度(degree)ではなくメートル(m)で定義する。
constexpr double CO_LOCATED_NODE_OFFSET_M = 1.0;

// BLE Energy Cost per packet (unified between GL election & CSV aggregation)
constexpr double BLE_TX_ENERGY_PER_PACKET = 0.0006;
constexpr double BLE_RX_ENERGY_PER_PACKET = 0.0006;

} // namespace TarakoConst
} // namespace tarako
} // namespace ns3

#endif /* TARAKO_CONST_H */
