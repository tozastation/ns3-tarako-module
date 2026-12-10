/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#ifndef TARAKO_HELPER_H
#define TARAKO_HELPER_H

#include "ns3/application-container.h"
#include "ns3/attribute.h"
#include "ns3/node-container.h"
#include "ns3/object-factory.h"
#include "ns3/tarako-application.h"

#include <string>

namespace ns3 {
namespace tarako {

// [ns-3のお作法] Application の生成・属性設定・Node への一括導入は
// ObjectFactory を内部に持つ Helper クラスとして提供する。
class TarakoHelper
{
public:
  TarakoHelper ();

  void SetAttribute (const std::string& name, const AttributeValue& value);

  ApplicationContainer Install (Ptr<Node> node) const;
  ApplicationContainer Install (const NodeContainer& nodes) const;

  // [ns-3のお作法] コンテナ内の全 TarakoApplication に連続した乱数ストリームを割り当てる。
  int64_t AssignStreams (const ApplicationContainer& apps, int64_t stream) const;

private:
  Ptr<TarakoApplication> InstallPriv (Ptr<Node> node) const;
  ObjectFactory m_factory;
};

} // namespace tarako
} // namespace ns3

#endif /* TARAKO_HELPER_H */
