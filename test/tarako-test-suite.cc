/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */

#include "ns3/const.h"
#include "ns3/csv.h"
#include "ns3/garbage_station.h"
#include "ns3/group_node.h"
#include "ns3/payload.h"
#include "ns3/rng-seed-manager.h"
#include "ns3/simulator.h"
#include "ns3/tarako-application.h"
#include "ns3/tarako-helper.h"
#include "ns3/test.h"
#include "ns3/tracer.h"
#include "ns3/util.h"

#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace ns3;
using namespace ns3::tarako;

namespace {

std::string
WriteTempCsv (const std::string& path, const std::string& content)
{
  std::ofstream ofs (path, std::ios::binary);
  ofs << content;
  ofs.close ();
  return path;
}

void
CollectSimEvent (std::vector<TarakoSimEvent>* out, const TarakoSimEvent& ev)
{
  if (out != nullptr)
    {
      out->push_back (ev);
    }
}

} // namespace

class GarbageBoxStatusTestCase : public TestCase
{
public:
  GarbageBoxStatusTestCase ()
    : TestCase ("Verify GarbageBoxStatus transitions (EMPTY -> FILLED -> FULL)")
  {
  }

private:
  void DoRun () override
  {
    GarbageBoxSensor sensor;
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetGarbageBoxStatus (&sensor, 30, 70),
                           GarbageBoxStatus::EMPTY,
                           "Initial volume 0 should return EMPTY");
    NS_TEST_ASSERT_MSG_EQ (sensor.current_volume, 30u, "Volume should increment by 30");

    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetGarbageBoxStatus (&sensor, 40, 70),
                           GarbageBoxStatus::FILLED,
                           "Volume 30 (<70) should return FILLED");
    NS_TEST_ASSERT_MSG_EQ (sensor.current_volume, 70u, "Volume should reach 70");

    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetGarbageBoxStatus (&sensor, 10, 70),
                           GarbageBoxStatus::FULL,
                           "Volume 70 (>=70) should return FULL");
    NS_TEST_ASSERT_MSG_EQ (sensor.current_volume, 0u, "Volume should reset to 0 after FULL");
  }
};

class IsMultipleNodeTestCase : public TestCase
{
public:
  IsMultipleNodeTestCase ()
    : TestCase ("Verify IsMultipleNode requires 2 or more garbage types")
  {
  }

private:
  void DoRun () override
  {
    GarbageBox none{"G0", 0.0, 0.0, false, false, false};
    GarbageBox single{"G1", 0.0, 0.0, true, false, false};
    GarbageBox two{"G2", 0.0, 0.0, true, true, false};
    GarbageBox three{"G3", 0.0, 0.0, true, true, true};

    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (none), false, "0 types is not multiple");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (single), false, "1 type is not multiple");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (two), true, "2 types is multiple");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (three), true, "3 types is multiple");
  }
};

class LeaderSelectionTestCase : public TestCase
{
public:
  LeaderSelectionTestCase ()
    : TestCase ("Verify GetFirstLeader and GetNextGroupLeader with named structs")
  {
  }

private:
  void DoRun () override
  {
    const std::vector<GroupPeer> peers = {
      GroupPeer{1866, "00:03"},
      GroupPeer{1864, "00:01"}
    };
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetFirstLeader (peers, 1865, "00:02"),
                           "00:01",
                           "Lowest LoRa address among peers should be selected");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetFirstLeader (peers, 1863, "00:00"),
                           "00:00",
                           "Self should be selected when self has the lowest LoRa address");

    const std::vector<LeaderCandidate> candidates = {
      LeaderCandidate{"00:01", 0.50},
      LeaderCandidate{"00:02", 0.12},
      LeaderCandidate{"00:03", 0.30}
    };
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetNextGroupLeader (candidates),
                           "00:02",
                           "Node with lowest energy consumption should become next leader");

    const std::vector<LeaderCandidate> empty_candidates;
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetNextGroupLeader (empty_candidates),
                           "",
                           "Empty candidate list should safely return empty string");
  }
};

class CsvAndUtilParseTestCase : public TestCase
{
public:
  CsvAndUtilParseTestCase ()
    : TestCase ("Verify CSV parsing, LoadPairMap, standard exception, and GeographicToCartesian")
  {
  }

private:
  void DoRun () override
  {
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("1"), true, "\"1\" should be true");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("1\r"), true, "\"1\\r\" should be true");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("○"), true, "\"○\" should be true");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("0"), false, "\"0\" should be false");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType (""), false, "empty should be false");

    // [ns-3のお作法] テストの一時ファイルは /tmp/ を直書きせず CreateTempDirFilename() を使う。
    const std::string map_path = WriteTempCsv (
        CreateTempDirFilename ("tarako_test_map.csv"),
        "GS002,34.993315,136.967541,1,1,1\r\n"
        "GS013,34.994942,136.966953,1,0,0\r\n");
    const auto boxes = TarakoUtil::GetGarbageBox (map_path);
    NS_TEST_ASSERT_MSG_EQ (boxes.size (), 2u, "Both rows in headerless CSV should be parsed");
    NS_TEST_ASSERT_MSG_EQ (boxes[0].id, "GS002", "First row GS002 must be preserved");
    NS_TEST_ASSERT_MSG_EQ (boxes[0].resource, true, "CRLF at end of line must not break last column");
    NS_TEST_ASSERT_MSG_EQ (boxes[1].id, "GS013", "Second row should be GS013");
    NS_TEST_ASSERT_MSG_EQ (boxes[1].incombustible, false, "0 column should be false");

    const std::string hdr_path = WriteTempCsv (
        CreateTempDirFilename ("tarako_test_map_hdr.csv"),
        "id,lat,lon,burnable,incombustible,resource\n"
        "GS003,34.994744,136.971769,1,0,1\n");
    const auto hdr_boxes = TarakoUtil::GetGarbageBox (hdr_path);
    NS_TEST_ASSERT_MSG_EQ (hdr_boxes.size (), 1u, "Header row should be skipped");
    NS_TEST_ASSERT_MSG_EQ (hdr_boxes[0].id, "GS003", "Data row should be GS003");

    // Official 10-column Higashiura CSV (quoted fields)
    const std::string official_path = WriteTempCsv (
        CreateTempDirFilename ("tarako_test_official.csv"),
        "\"地方公共団体コード\",\"ID\",\"名称\",\"地区名\",\"緯度\",\"経度\",\"ゴミカレンダー区分\",\"もえるゴミ\",\"もえないゴミ\",\"資源ごみ\"\r\n"
        "\"234427\",\"GS001\",\"森岡1\",\"森岡\",\"34.993933\",\"136.967872\",\"森岡地区\",\"\",\"○\",\"○\"\r\n");
    const auto official_boxes = TarakoUtil::GetGarbageBox (official_path);
    NS_TEST_ASSERT_MSG_EQ (official_boxes.size (), 1u, "Official 10-col CSV should parse 1 row");
    NS_TEST_ASSERT_MSG_EQ (official_boxes[0].id, "GS001", "Quoted ID should be unquoted");
    NS_TEST_ASSERT_MSG_EQ (official_boxes[0].burnable, false, "Empty quoted burnable should be false");
    NS_TEST_ASSERT_MSG_EQ (official_boxes[0].incombustible, true, "Quoted circle should be true");
    NS_TEST_ASSERT_MSG_EQ (official_boxes[0].resource, true, "Quoted trailing circle should be true");

    const std::string pair_path = WriteTempCsv (
        CreateTempDirFilename ("tarako_test_pair.csv"),
        "GS003,GS025\r\n"
        "GS005,GS013,GS014\n");
    const auto pair_map = TarakoUtil::LoadPairMap (pair_path);
    NS_TEST_ASSERT_MSG_EQ (pair_map.at ("GS003").size (), 1u, "GS003 should have 1 pair");
    NS_TEST_ASSERT_MSG_EQ (pair_map.at ("GS003")[0], "GS025", "GS025 must not be truncated");
    NS_TEST_ASSERT_MSG_EQ (pair_map.at ("GS005").size (), 2u, "GS005 should have 2 pairs");
    NS_TEST_ASSERT_MSG_EQ (pair_map.at ("GS005")[0], "GS013", "First pair of GS005 should be GS013");
    NS_TEST_ASSERT_MSG_EQ (pair_map.at ("GS005")[1], "GS014", "Second pair of GS005 should be GS014");

    // Missing file must throw std::runtime_error (not int literal)
    bool caught_std_exception = false;
    try
      {
        (void) TarakoUtil::GetGarbageBox (CreateTempDirFilename ("nonexistent_tarako.csv"));
      }
    catch (const std::runtime_error&)
      {
        caught_std_exception = true;
      }
    NS_TEST_ASSERT_MSG_EQ (caught_std_exception, true, "Missing CSV must throw std::runtime_error");

    // GeographicToCartesian & GeographicToEnu distance between GS005 and GS013 should be ~52m
    const Vector p1 = TarakoUtil::GeographicToCartesian (34.994912, 136.967521, 1.0);
    const Vector p2 = TarakoUtil::GeographicToCartesian (34.994942, 136.966953, 1.0);
    const double dist_m = CalculateDistance (p1, p2);
    NS_TEST_ASSERT_MSG_GT (dist_m, 40.0, "GS005-GS013 distance in meters should be > 40m");
    NS_TEST_ASSERT_MSG_LT (dist_m, 70.0, "GS005-GS013 distance in meters should be < 70m");

    const Vector e1 = TarakoUtil::GeographicToEnu (34.994912, 136.967521, 1.0, 34.984811, 136.962978);
    const Vector e2 = TarakoUtil::GeographicToEnu (34.994942, 136.966953, 1.0, 34.984811, 136.962978);
    const double enu_dist_m = CalculateDistance (e1, e2);
    NS_TEST_ASSERT_MSG_EQ_TOL (enu_dist_m, dist_m, 1.0, "ENU and ECEF distances should agree within 1m");
    NS_TEST_ASSERT_MSG_EQ_TOL (e1.z, 1.0, 1e-9, "ENU altitude Z should preserve height in meters");
  }
};

class PayloadHeaderCodecTestCase : public TestCase
{
public:
  PayloadHeaderCodecTestCase ()
    : TestCase ("Verify ns3::Header round-trip serialization for all Tarako headers")
  {
  }

private:
  void DoRun () override
  {
    // 1. LoRaWANPayloadHeader
    {
      Ptr<Packet> pkt = Create<Packet> ();
      LoRaWANPayloadHeader in (GarbageBoxStatus::FULL);
      pkt->AddHeader (in);
      LoRaWANPayloadHeader out;
      NS_TEST_ASSERT_MSG_EQ (pkt->RemoveHeader (out), 4u, "LoRaWANPayloadHeader should be 4 bytes");
      NS_TEST_ASSERT_MSG_EQ (out.GetStatus (), GarbageBoxStatus::FULL, "Status should match");
    }

    // 2. TarakoGroupMemberHeader
    {
      Ptr<Packet> pkt = Create<Packet> ();
      TarakoGroupMemberHeader in (GarbageBoxStatus::FILLED, 0.1234, 7u);
      pkt->AddHeader (in);
      TarakoGroupMemberHeader out;
      NS_TEST_ASSERT_MSG_EQ (pkt->RemoveHeader (out), 13u, "MemberHeader should be 13 bytes");
      NS_TEST_ASSERT_MSG_EQ (out.GetStatus (), GarbageBoxStatus::FILLED, "GM status should match");
      NS_TEST_ASSERT_MSG_EQ_TOL (out.GetLoraEnergyConsumption (), 0.1234, 1e-12, "GM LoRa energy should match");
      NS_TEST_ASSERT_MSG_EQ (out.GetBlePacketCount (), 7u, "GM BLE count should match");
    }

    // 3. TarakoGroupLeaderHeader (normal + truncated guard)
    {
      Ptr<Packet> pkt = Create<Packet> ();
      TarakoGroupLeaderHeader in;
      in.AddEntry ("00:02", GarbageBoxStatus::EMPTY);
      in.AddEntry ("00:03", GarbageBoxStatus::FULL);
      pkt->AddHeader (in);

      TarakoGroupLeaderHeader out;
      NS_TEST_ASSERT_MSG_GT (pkt->RemoveHeader (out), 0u, "LeaderHeader should deserialize cleanly");
      NS_TEST_ASSERT_MSG_EQ (out.GetEntries ().size (), 2u, "Should decode 2 entries");
      NS_TEST_ASSERT_MSG_EQ (out.GetEntries ()[0].ble_addr, "00:02", "First addr should match");
      NS_TEST_ASSERT_MSG_EQ (out.GetEntries ()[0].status, GarbageBoxStatus::EMPTY, "First status should match");
      NS_TEST_ASSERT_MSG_EQ (out.GetEntries ()[1].ble_addr, "00:03", "Second addr should match");
      NS_TEST_ASSERT_MSG_EQ (out.GetEntries ()[1].status, GarbageBoxStatus::FULL, "Second status should match");

      // Truncated packet must fail safely (return 0)
      uint8_t truncated[2] = {0, 1};
      Ptr<Packet> bad_pkt = Create<Packet> (truncated, sizeof (truncated));
      TarakoGroupLeaderHeader bad_out;
      NS_TEST_ASSERT_MSG_EQ (bad_pkt->RemoveHeader (bad_out), 0u,
                             "Truncated leader header must fail safely");
    }

    // 4. TarakoGroupDownlinkHeader
    {
      Ptr<Packet> pkt = Create<Packet> ();
      TarakoGroupDownlinkHeader in (Mac16Address ("00:05"));
      pkt->AddHeader (in);
      TarakoGroupDownlinkHeader out;
      NS_TEST_ASSERT_MSG_EQ (pkt->RemoveHeader (out), 2u, "DownlinkHeader should be 2 bytes");
      NS_TEST_ASSERT_MSG_EQ (out.GetNextLeaderAddress (), Mac16Address ("00:05"),
                             "Next leader address should match");
    }
  }
};

class EnergyCalculationTestCase : public TestCase
{
public:
  EnergyCalculationTestCase ()
    : TestCase ("Verify unified BLE and total node energy calculations")
  {
  }

private:
  void DoRun () override
  {
    const double ble = CalcBleEnergy (10, 5);
    NS_TEST_ASSERT_MSG_EQ_TOL (ble,
                               15 * TarakoConst::BLE_TX_ENERGY_PER_PACKET,
                               1e-12,
                               "BLE energy should sum TX and RX packet costs");
    const double total = CalcTotalNodeEnergy (1.25, 10, 5);
    NS_TEST_ASSERT_MSG_EQ_TOL (total,
                               1.25 + ble,
                               1e-12,
                               "Total energy should equal LoRaWAN + BLE energy");
  }
};

class RngReproducibilityTestCase : public TestCase
{
public:
  RngReproducibilityTestCase ()
    : TestCase ("Verify UniformRandomVariable produces reproducible sequences across runs")
  {
  }

private:
  void DoRun () override
  {
    Ptr<UniformRandomVariable> rng1 = CreateObject<UniformRandomVariable> ();
    rng1->SetStream (42);
    Ptr<UniformRandomVariable> rng2 = CreateObject<UniformRandomVariable> ();
    rng2->SetStream (42);

    for (int i = 0; i < 10; ++i)
      {
        const int v1 = TarakoUtil::GetRandomInt (rng1, 1, 6);
        const int v2 = TarakoUtil::GetRandomInt (rng2, 1, 6);
        NS_TEST_ASSERT_MSG_EQ (v1, v2, "Same stream must produce identical random integers");
        NS_TEST_ASSERT_MSG_GT (v1, 0, "Value must be >= 1");
        NS_TEST_ASSERT_MSG_LT (v1, 7, "Value must be <= 6");
      }
  }
};

class LeaderAggregationAndEqualizationTestCase : public TestCase
{
public:
  LeaderAggregationAndEqualizationTestCase ()
    : TestCase ("Verify TarakoApplication GL buffering, clearing, equalization, and SimEvent trace")
  {
  }

private:
  Ptr<Packet> MakeGmPacket (GarbageBoxStatus st, double lora_e, uint32_t ble_cnt)
  {
    Ptr<Packet> pkt = Create<Packet> ();
    TarakoGroupMemberHeader hdr (st, lora_e, ble_cnt);
    pkt->AddHeader (hdr);
    return pkt;
  }

  void DoRun () override
  {
    Ptr<TarakoApplication> leader = CreateObject<TarakoApplication> ();
    leader->SetNodeIndex (1);
    leader->SetBleNetworkAddress ("00:01");
    leader->SetLeaderNodeAddress ("00:01");
    leader->SetCurrentStatus (TarakoNodeStatus::GroupLeader);
    leader->SetEnableGrouping (true);
    leader->SetEnableEqualization (false);
    leader->SetLoraEnergyConsumption (1.0);
    leader->SetConnectionInterval (Minutes (10));
    leader->SetGroupPeers ({
      GroupPeer{1865, "00:02"},
      GroupPeer{1866, "00:03"}
    });

    std::vector<TarakoSimEvent> events;
    leader->TraceConnectWithoutContext ("SimEvent", MakeBoundCallback (&CollectSimEvent, &events));

    // Case 1: Equalization OFF -> sends LoRaWAN aggregate, clears buffer, stays leader
    leader->HandleLeaderReceive ("00:02", MakeGmPacket (GarbageBoxStatus::EMPTY, 0.1, 2));
    NS_TEST_ASSERT_MSG_EQ (leader->GetReceivedBleCount (), 1u, "GL must count BLE RX");
    NS_TEST_ASSERT_MSG_EQ (leader->GetBufferedPacketCount (), 1u, "1st GM packet should be buffered");
    NS_TEST_ASSERT_MSG_EQ (leader->GetSentLoraCount (), 0u, "Should not send before all GMs arrive");

    leader->HandleLeaderReceive ("00:03", MakeGmPacket (GarbageBoxStatus::FILLED, 0.05, 1));
    NS_TEST_ASSERT_MSG_EQ (leader->GetReceivedBleCount (), 2u, "GL must count 2nd BLE RX");
    NS_TEST_ASSERT_MSG_EQ (leader->GetSentLoraCount (), 1u, "Aggregate LoRaWAN packet should be sent");
    NS_TEST_ASSERT_MSG_EQ (leader->GetBufferedPacketCount (), 0u, "Buffer must be cleared after aggregate send");
    NS_TEST_ASSERT_MSG_EQ (leader->GetCurrentStatus (), TarakoNodeStatus::GroupLeader,
                           "With EnableEqualization=false, leader must remain GroupLeader");
    NS_TEST_ASSERT_MSG_EQ (leader->GetSentBleCount (), 0u,
                           "With EnableEqualization=false, no BLE downlink should be sent");

    // Case 2: Equalization ON -> selects lowest-energy node (00:03), sends BLE downlink, steps down
    leader->SetEnableEqualization (true);
    leader->HandleLeaderReceive ("00:02", MakeGmPacket (GarbageBoxStatus::EMPTY, 0.20, 2));
    leader->HandleLeaderReceive ("00:03", MakeGmPacket (GarbageBoxStatus::FULL, 0.05, 1));
    NS_TEST_ASSERT_MSG_EQ (leader->GetSentLoraCount (), 2u, "2nd aggregate LoRaWAN packet should be sent");
    NS_TEST_ASSERT_MSG_EQ (leader->GetBufferedPacketCount (), 0u, "Buffer must be cleared again");
    NS_TEST_ASSERT_MSG_EQ (leader->GetSentBleCount (), 2u, "GL must count BLE downlink TX to both peers");
    NS_TEST_ASSERT_MSG_EQ (leader->GetCurrentStatus (), TarakoNodeStatus::GroupMember,
                           "Old leader must step down to GroupMember");
    NS_TEST_ASSERT_MSG_EQ (leader->GetLeaderNodeAddress (), "00:03",
                           "Lowest energy candidate 00:03 must become next leader");
    NS_TEST_ASSERT_MSG_GT (events.size (), 0u, "SimEvent TraceSource should have emitted events");

    Simulator::Destroy ();
  }
};

class MemberDownlinkTransitionTestCase : public TestCase
{
public:
  MemberDownlinkTransitionTestCase ()
    : TestCase ("Verify TarakoApplication GM downlink promotion and leader address update")
  {
  }

private:
  void DoRun () override
  {
    Ptr<Packet> dl_pkt = Create<Packet> ();
    TarakoGroupDownlinkHeader dl_hdr (Mac16Address ("00:03"));
    dl_pkt->AddHeader (dl_hdr);

    Ptr<TarakoApplication> gm_promoted = CreateObject<TarakoApplication> ();
    gm_promoted->SetBleNetworkAddress ("00:03");
    gm_promoted->SetLeaderNodeAddress ("00:01");
    gm_promoted->SetCurrentStatus (TarakoNodeStatus::GroupMember);

    gm_promoted->HandleMemberReceive ("00:01", dl_pkt);
    NS_TEST_ASSERT_MSG_EQ (gm_promoted->GetCurrentStatus (), TarakoNodeStatus::GroupLeader,
                           "Selected member must become GroupLeader");
    NS_TEST_ASSERT_MSG_EQ (gm_promoted->GetLeaderNodeAddress (), "00:03",
                           "New leader should point leader_node_addr to itself");
    NS_TEST_ASSERT_MSG_EQ (gm_promoted->GetReceivedBleCount (), 1u,
                           "GM must count received downlink BLE packet");

    Ptr<TarakoApplication> gm_other = CreateObject<TarakoApplication> ();
    gm_other->SetBleNetworkAddress ("00:02");
    gm_other->SetLeaderNodeAddress ("00:01");
    gm_other->SetCurrentStatus (TarakoNodeStatus::GroupMember);

    gm_other->HandleMemberReceive ("00:01", dl_pkt);
    NS_TEST_ASSERT_MSG_EQ (gm_other->GetCurrentStatus (), TarakoNodeStatus::GroupMember,
                           "Non-selected member must stay GroupMember");
    NS_TEST_ASSERT_MSG_EQ (gm_other->GetLeaderNodeAddress (), "00:03",
                           "Non-selected member must update leader_node_addr to 00:03");

    Simulator::Destroy ();
  }
};

class TarakoTestSuite : public TestSuite
{
public:
  TarakoTestSuite ();
};

TarakoTestSuite::TarakoTestSuite ()
  : TestSuite ("tarako", UNIT)
{
  AddTestCase (new GarbageBoxStatusTestCase, TestCase::QUICK);
  AddTestCase (new IsMultipleNodeTestCase, TestCase::QUICK);
  AddTestCase (new LeaderSelectionTestCase, TestCase::QUICK);
  AddTestCase (new CsvAndUtilParseTestCase, TestCase::QUICK);
  AddTestCase (new PayloadHeaderCodecTestCase, TestCase::QUICK);
  AddTestCase (new EnergyCalculationTestCase, TestCase::QUICK);
  AddTestCase (new RngReproducibilityTestCase, TestCase::QUICK);
  AddTestCase (new LeaderAggregationAndEqualizationTestCase, TestCase::QUICK);
  AddTestCase (new MemberDownlinkTransitionTestCase, TestCase::QUICK);
}

static TarakoTestSuite tarakoTestSuite;
