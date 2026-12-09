/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */

#include "ns3/csv.h"
#include "ns3/const.h"
#include "ns3/garbage_station.h"
#include "ns3/group_node.h"
#include "ns3/tracer.h"
#include "ns3/util.h"
#include "ns3/test.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <tuple>
#include <vector>

using namespace ns3;
using namespace ns3::tarako;

namespace {

std::string WriteTempCsv(const std::string& filename, const std::string& content)
{
  std::string path = "/tmp/" + filename;
  std::ofstream ofs(path, std::ios::binary);
  ofs << content;
  ofs.close();
  return path;
}

} // namespace

class GarbageBoxStatusTestCase : public TestCase
{
public:
  GarbageBoxStatusTestCase () : TestCase ("Verify GarbageBoxStatus transitions (EMPTY -> FILLED -> FULL)") {}
private:
  virtual void DoRun (void)
  {
    GarbageBoxSensor sensor{0};
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetGarbageBoxStatus (&sensor, 30, 70), GarbageBoxStatus::EMPTY,
                           "Initial volume 0 should return EMPTY");
    NS_TEST_ASSERT_MSG_EQ (sensor.current_volume, 30u, "Volume should increment by 30");

    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetGarbageBoxStatus (&sensor, 40, 70), GarbageBoxStatus::FILLED,
                           "Volume 30 (<70) should return FILLED");
    NS_TEST_ASSERT_MSG_EQ (sensor.current_volume, 70u, "Volume should reach 70");

    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetGarbageBoxStatus (&sensor, 10, 70), GarbageBoxStatus::FULL,
                           "Volume 70 (>=70) should return FULL");
    NS_TEST_ASSERT_MSG_EQ (sensor.current_volume, 0u, "Volume should reset to 0 after FULL");
  }
};

class IsMultipleNodeTestCase : public TestCase
{
public:
  IsMultipleNodeTestCase () : TestCase ("Verify IsMultipleNode requires 2 or more garbage types") {}
private:
  virtual void DoRun (void)
  {
    GarbageBox none{"G0", 0, 0, false, false, false};
    GarbageBox single{"G1", 0, 0, true, false, false};
    GarbageBox two{"G2", 0, 0, true, true, false};
    GarbageBox three{"G3", 0, 0, true, true, true};

    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (none), false, "0 types is not multiple");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (single), false, "1 type is not multiple");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (two), true, "2 types is multiple");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsMultipleNode (three), true, "3 types is multiple");
  }
};

class LeaderSelectionTestCase : public TestCase
{
public:
  LeaderSelectionTestCase () : TestCase ("Verify GetFirstLeader and GetNextGroupLeader") {}
private:
  virtual void DoRun (void)
  {
    std::vector<std::tuple<int, std::string>> peers = {
      std::make_tuple (1866, "00:03"),
      std::make_tuple (1864, "00:01")
    };
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetFirstLeader (peers, 1865, "00:02"), "00:01",
                           "Lowest LoRa address among peers should be selected");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetFirstLeader (peers, 1863, "00:00"), "00:00",
                           "Self should be selected when self has the lowest LoRa address");

    std::vector<std::tuple<std::string, double>> energies = {
      std::make_tuple ("00:01", 0.50),
      std::make_tuple ("00:02", 0.12),
      std::make_tuple ("00:03", 0.30)
    };
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetNextGroupLeader (energies), "00:02",
                           "Node with lowest energy consumption should become next leader");
    std::vector<std::tuple<std::string, double>> empty_nodes;
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::GetNextGroupLeader (empty_nodes), "",
                           "Empty candidate list should safely return empty string");
  }
};

class CsvAndUtilParseTestCase : public TestCase
{
public:
  CsvAndUtilParseTestCase () : TestCase ("Verify CSV parsing with CRLF and LF, header and headerless files") {}
private:
  virtual void DoRun (void)
  {
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("1"), true, "\"1\" should be true");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("1\r"), true, "\"1\\r\" should be true");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("○"), true, "\"○\" should be true");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType ("0"), false, "\"0\" should be false");
    NS_TEST_ASSERT_MSG_EQ (TarakoUtil::IsSupportedGarbageBoxType (""), false, "empty should be false");

    // Headerless CRLF CSV (like test_copy.csv): first row GS002 must NOT be dropped
    std::string map_path = WriteTempCsv (
      "tarako_test_map.csv",
      "GS002,34.993315,136.967541,1,1,1\r\n"
      "GS013,34.994942,136.966953,1,0,0\r\n");
    auto boxes = TarakoUtil::GetGarbageBox (map_path);
    std::remove (map_path.c_str ());
    NS_TEST_ASSERT_MSG_EQ (boxes.size (), 2u, "Both rows in headerless CSV should be parsed");
    NS_TEST_ASSERT_MSG_EQ (boxes[0].id, "GS002", "First row GS002 must be preserved");
    NS_TEST_ASSERT_MSG_EQ (boxes[0].resource, true, "CRLF at end of line must not break last column");
    NS_TEST_ASSERT_MSG_EQ (boxes[1].id, "GS013", "Second row should be GS013");
    NS_TEST_ASSERT_MSG_EQ (boxes[1].incombustible, false, "0 column should be false");

    // Headered LF CSV: header row should be skipped
    std::string hdr_path = WriteTempCsv (
      "tarako_test_map_hdr.csv",
      "id,lat,lon,burnable,incombustible,resource\n"
      "GS003,34.994744,136.971769,1,0,1\n");
    auto hdr_boxes = TarakoUtil::GetGarbageBox (hdr_path);
    std::remove (hdr_path.c_str ());
    NS_TEST_ASSERT_MSG_EQ (hdr_boxes.size (), 1u, "Header row should be skipped");
    NS_TEST_ASSERT_MSG_EQ (hdr_boxes[0].id, "GS003", "Data row should be GS003");

    // Pair CSV (CRLF and LF): first row GS003,GS025 must be found intact without trailing char truncation
    std::string pair_path = WriteTempCsv (
      "tarako_test_pair.csv",
      "GS003,GS025\r\n"
      "GS005,GS013,GS014\n");
    auto pairs_first = TarakoUtil::GetPairGarbageBox (pair_path, "GS003");
    auto pairs_second = TarakoUtil::GetPairGarbageBox (pair_path, "GS005");
    std::remove (pair_path.c_str ());
    NS_TEST_ASSERT_MSG_EQ (pairs_first.size (), 1u, "First row GS003 should have 1 pair");
    NS_TEST_ASSERT_MSG_EQ (pairs_first[0], "GS025", "GS025 must not have its last character truncated");
    NS_TEST_ASSERT_MSG_EQ (pairs_second.size (), 2u, "GS005 should have 2 pairs");
    NS_TEST_ASSERT_MSG_EQ (pairs_second[0], "GS013", "First pair of GS005 should be GS013");
    NS_TEST_ASSERT_MSG_EQ (pairs_second[1], "GS014", "Second pair of GS005 should be GS014");
  }
};

class PayloadCodecTestCase : public TestCase
{
public:
  PayloadCodecTestCase () : TestCase ("Verify Leader, Member, and Downlink payload serialization round-trip") {}
private:
  virtual void DoRun (void)
  {
    TarakoGroupLeaderPayload gl_in;
    gl_in.node_infos.emplace_back ("00:02", GarbageBoxStatus::EMPTY);
    gl_in.node_infos.emplace_back ("00:03", GarbageBoxStatus::FULL);
    auto gl_bytes = SerializeLeaderPayload (gl_in);
    TarakoGroupLeaderPayload gl_out;
    NS_TEST_ASSERT_MSG_EQ (DeserializeLeaderPayload (gl_bytes.data (), gl_bytes.size (), gl_out), true,
                           "Leader payload should deserialize cleanly");
    NS_TEST_ASSERT_MSG_EQ (gl_out.node_infos.size (), 2u, "Should decode 2 entries");
    NS_TEST_ASSERT_MSG_EQ (std::get<0> (gl_out.node_infos[0]), "00:02", "First addr should match");
    NS_TEST_ASSERT_MSG_EQ (std::get<1> (gl_out.node_infos[0]), GarbageBoxStatus::EMPTY, "First status should match");
    NS_TEST_ASSERT_MSG_EQ (std::get<0> (gl_out.node_infos[1]), "00:03", "Second addr should match");
    NS_TEST_ASSERT_MSG_EQ (std::get<1> (gl_out.node_infos[1]), GarbageBoxStatus::FULL, "Second status should match");
    // Truncated buffer should fail safely
    NS_TEST_ASSERT_MSG_EQ (DeserializeLeaderPayload (gl_bytes.data (), 2, gl_out), false,
                           "Truncated leader payload must fail safely");

    TarakoGroupMemberPayload gm_in{GarbageBoxStatus::FILLED, 0.1234, 7};
    auto gm_bytes = SerializeMemberPayload (gm_in);
    TarakoGroupMemberPayload gm_out{};
    NS_TEST_ASSERT_MSG_EQ (DeserializeMemberPayload (gm_bytes.data (), gm_bytes.size (), gm_out), true,
                           "Member payload should deserialize cleanly");
    NS_TEST_ASSERT_MSG_EQ (gm_out.status, GarbageBoxStatus::FILLED, "GM status should match");
    NS_TEST_ASSERT_MSG_EQ_TOL (gm_out.lora_energy_consumption, 0.1234, 1e-9, "GM LoRa energy should match");
    NS_TEST_ASSERT_MSG_EQ (gm_out.cnt_ble, 7, "GM BLE count should match");

    TarakoGroupDownlink dl_in{Mac16Address ("00:05")};
    auto dl_bytes = SerializeDownlink (dl_in);
    TarakoGroupDownlink dl_out{};
    NS_TEST_ASSERT_MSG_EQ (DeserializeDownlink (dl_bytes.data (), dl_bytes.size (), dl_out), true,
                           "Downlink should deserialize cleanly");
    NS_TEST_ASSERT_MSG_EQ (dl_out.next_leader_id, Mac16Address ("00:05"), "Next leader address should match");
  }
};

class EnergyCalculationTestCase : public TestCase
{
public:
  EnergyCalculationTestCase () : TestCase ("Verify unified BLE and total node energy calculations") {}
private:
  virtual void DoRun (void)
  {
    double ble = CalcBleEnergy (10, 5);
    NS_TEST_ASSERT_MSG_EQ_TOL (ble, 15 * TarakoConst::BLE_TX_ENERGY_PER_PACKET, 1e-12,
                               "BLE energy should sum TX and RX packet costs");
    double total = CalcTotalNodeEnergy (1.25, 10, 5);
    NS_TEST_ASSERT_MSG_EQ_TOL (total, 1.25 + ble, 1e-12,
                               "Total energy should equal LoRaWAN + BLE energy");
  }
};

class LeaderAggregationAndEqualizationTestCase : public TestCase
{
public:
  LeaderAggregationAndEqualizationTestCase ()
    : TestCase ("Verify HandleLeaderReceive buffering, clearing, BLE counting, and EnableEqualization") {}
private:
  Ptr<Packet> MakeGmPacket (GarbageBoxStatus st, double lora_e, int ble_cnt)
  {
    TarakoGroupMemberPayload gm{st, lora_e, ble_cnt};
    auto bytes = SerializeMemberPayload (gm);
    return Create<Packet> (bytes.data (), bytes.size ());
  }

  virtual void DoRun (void)
  {
    // Case 1: Equalization OFF -> sends LoRaWAN aggregate, clears buffer, stays leader (no BLE downlink)
    TarakoNodeData leader;
    leader.id = 1;
    leader.ble_network_addr = "00:01";
    leader.leader_node_addr = "00:01";
    leader.current_status = TarakoNodeStatus::group_leader;
    leader.EnableGrouping = true;
    leader.EnableEqualization = false;
    leader.lora_energy_consumption = 1.0;
    leader.conn_interval = Minutes (10);
    leader.group_node_addrs = {
      std::make_tuple (1865, "00:02"),
      std::make_tuple (1866, "00:03")
    };

    // 1st GM packet: buffered only
    HandleLeaderReceive (&leader, "00:02", MakeGmPacket (GarbageBoxStatus::EMPTY, 0.1, 2));
    NS_TEST_ASSERT_MSG_EQ (leader.received_packets_by_ble.size (), 1u, "GL must count BLE RX");
    NS_TEST_ASSERT_MSG_EQ (leader.buffered_packets.size (), 1u, "1st GM packet should be buffered");
    NS_TEST_ASSERT_MSG_EQ (leader.sent_packets_by_lora.size (), 0u, "Should not send before all GMs arrive");

    // 2nd GM packet: triggers aggregate send and buffer clear
    HandleLeaderReceive (&leader, "00:03", MakeGmPacket (GarbageBoxStatus::FILLED, 0.05, 1));
    NS_TEST_ASSERT_MSG_EQ (leader.received_packets_by_ble.size (), 2u, "GL must count 2nd BLE RX");
    NS_TEST_ASSERT_MSG_EQ (leader.sent_packets_by_lora.size (), 1u, "Aggregate LoRaWAN packet should be sent");
    NS_TEST_ASSERT_MSG_EQ (leader.buffered_packets.size (), 0u, "Buffer must be cleared after aggregate send");
    NS_TEST_ASSERT_MSG_EQ (leader.current_status, TarakoNodeStatus::group_leader,
                           "With EnableEqualization=false, leader must remain group_leader");
    NS_TEST_ASSERT_MSG_EQ (leader.sent_packets_by_ble.size (), 0u,
                           "With EnableEqualization=false, no BLE downlink should be sent");

    // Case 2: Equalization ON -> selects lowest-energy node (00:03), sends BLE downlink to 2 peers, steps down
    leader.EnableEqualization = true;
    HandleLeaderReceive (&leader, "00:02", MakeGmPacket (GarbageBoxStatus::EMPTY, 0.20, 2));
    HandleLeaderReceive (&leader, "00:03", MakeGmPacket (GarbageBoxStatus::FULL, 0.05, 1));
    NS_TEST_ASSERT_MSG_EQ (leader.sent_packets_by_lora.size (), 2u, "2nd aggregate LoRaWAN packet should be sent");
    NS_TEST_ASSERT_MSG_EQ (leader.buffered_packets.size (), 0u, "Buffer must be cleared again");
    NS_TEST_ASSERT_MSG_EQ (leader.sent_packets_by_ble.size (), 2u, "GL must count BLE downlink TX to both peers");
    NS_TEST_ASSERT_MSG_EQ (leader.current_status, TarakoNodeStatus::group_member,
                           "Old leader must step down to group_member");
    NS_TEST_ASSERT_MSG_EQ (leader.leader_node_addr, "00:03",
                           "Lowest energy candidate 00:03 must become next leader");
    Simulator::Destroy ();
  }
};

class MemberDownlinkTransitionTestCase : public TestCase
{
public:
  MemberDownlinkTransitionTestCase ()
    : TestCase ("Verify HandleMemberReceive promotes target GM and updates other GM leader_node_addr") {}
private:
  virtual void DoRun (void)
  {
    TarakoGroupDownlink dl{Mac16Address ("00:03")};
    auto dl_bytes = SerializeDownlink (dl);
    Ptr<Packet> dl_pkt = Create<Packet> (dl_bytes.data (), dl_bytes.size ());

    TarakoNodeData gm_promoted;
    gm_promoted.ble_network_addr = "00:03";
    gm_promoted.leader_node_addr = "00:01";
    gm_promoted.current_status = TarakoNodeStatus::group_member;

    HandleMemberReceive (&gm_promoted, "00:01", dl_pkt);
    NS_TEST_ASSERT_MSG_EQ (gm_promoted.current_status, TarakoNodeStatus::group_leader,
                           "Selected member must become group_leader");
    NS_TEST_ASSERT_MSG_EQ (gm_promoted.leader_node_addr, "00:03",
                           "New leader should point leader_node_addr to itself");
    NS_TEST_ASSERT_MSG_EQ (gm_promoted.received_packets_by_ble.size (), 1u,
                           "GM must count received downlink BLE packet");

    TarakoNodeData gm_other;
    gm_other.ble_network_addr = "00:02";
    gm_other.leader_node_addr = "00:01";
    gm_other.current_status = TarakoNodeStatus::group_member;

    HandleMemberReceive (&gm_other, "00:01", dl_pkt);
    NS_TEST_ASSERT_MSG_EQ (gm_other.current_status, TarakoNodeStatus::group_member,
                           "Non-selected member must stay group_member");
    NS_TEST_ASSERT_MSG_EQ (gm_other.leader_node_addr, "00:03",
                           "Non-selected member must update leader_node_addr to 00:03");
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
  AddTestCase (new PayloadCodecTestCase, TestCase::QUICK);
  AddTestCase (new EnergyCalculationTestCase, TestCase::QUICK);
  AddTestCase (new LeaderAggregationAndEqualizationTestCase, TestCase::QUICK);
  AddTestCase (new MemberDownlinkTransitionTestCase, TestCase::QUICK);
}

static TarakoTestSuite tarakoTestSuite;
