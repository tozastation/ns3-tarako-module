/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */

#include "ns3/boolean.h"
#include "ns3/command-line.h"
#include "ns3/core-module.h"
#include "ns3/node-container.h"
#include "ns3/simulator.h"
#include "ns3/tarako-helper.h"

using namespace ns3;
using namespace ns3::tarako;

int
main (int argc, char* argv[])
{
  bool verbose = false;

  CommandLine cmd;
  cmd.AddValue ("verbose", "Tell application to log if true", verbose);
  cmd.Parse (argc, argv);

  if (verbose)
    {
      LogComponentEnable ("TarakoApplication", LOG_LEVEL_INFO);
    }

  NodeContainer nodes;
  nodes.Create (1);

  TarakoHelper helper;
  helper.SetAttribute ("EnableGrouping", BooleanValue (false));
  helper.SetAttribute ("ActivationTime", TimeValue (Seconds (1)));
  helper.SetAttribute ("ConnectionInterval", TimeValue (Seconds (10)));
  ApplicationContainer apps = helper.Install (nodes);
  helper.AssignStreams (apps, 1);

  apps.Start (Seconds (0));
  apps.Stop (Seconds (25));

  Simulator::Stop (Seconds (30));
  Simulator::Run ();
  Simulator::Destroy ();
  return 0;
}
