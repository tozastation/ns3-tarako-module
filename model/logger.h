/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_LOGGER_H
#define TARAKO_LOGGER_H

#include "ns3/node_info.h"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace ns3 {
namespace tarako {

class TarakoLogger
{
public:
  // [C++のお作法] 大きなコンテナ (unordered_map) と文字列は必ず const 参照で受け取り、
  // 呼び出し時の丸ごとコピーを防ぐ。また状態を持たないため static にできる。
  static void WriteLog (const std::unordered_map<uint32_t, NodeInfo>& node_map,
                        const std::string& log_path);
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_LOGGER_H */
