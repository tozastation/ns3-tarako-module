/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/tarako-helper.h"

namespace ns3 {
namespace tarako {

TarakoHelper::TarakoHelper ()
{
  m_factory.SetTypeId (TarakoApplication::GetTypeId ());
}

void
TarakoHelper::SetAttribute (const std::string& name, const AttributeValue& value)
{
  m_factory.Set (name, value);
}

ApplicationContainer
TarakoHelper::Install (Ptr<Node> node) const
{
  return ApplicationContainer (InstallPriv (node));
}

ApplicationContainer
TarakoHelper::Install (const NodeContainer& nodes) const
{
  ApplicationContainer apps;
  for (auto it = nodes.Begin (); it != nodes.End (); ++it)
    {
      apps.Add (InstallPriv (*it));
    }
  return apps;
}

Ptr<TarakoApplication>
TarakoHelper::InstallPriv (Ptr<Node> node) const
{
  Ptr<TarakoApplication> app = m_factory.Create<TarakoApplication> ();
  node->AddApplication (app);
  return app;
}

int64_t
TarakoHelper::AssignStreams (const ApplicationContainer& apps, int64_t stream) const
{
  int64_t current = stream;
  for (uint32_t i = 0; i < apps.GetN (); ++i)
    {
      Ptr<TarakoApplication> app = apps.Get (i)->GetObject<TarakoApplication> ();
      if (app != nullptr)
        {
          current += app->AssignStreams (current);
        }
    }
  return current - stream;
}

} // namespace tarako
} // namespace ns3
