/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/lora-frame-header.h"
#include "ns3/lorawan-mac-header.h"
#include "ns3/packet.h"
#include "ns3/log.h"
#include "ns3/lr-wpan-mac.h"

#include "payload.h"
#include "util.h"
#include "const.h"
#include "tracer.h"

#include <cstring>
#include <random>
#include <sstream>
#include <unordered_map>
#include <vector>

NS_LOG_COMPONENT_DEFINE ("TarakoTracer");

namespace ns3 {
namespace tarako {
    void OnLoRaWANEnergyConsumptionChange (NodeInfo* node, double oldEnergy, double newEnergy)
    {
        node->energy_consumption = newEnergy;
    }

    void OnPacketRecievedAtNetworkServer (std::unordered_map<int, tarako::NodeInfo>* node_map, Ptr<Packet const> packet)
    {
        lorawan::LorawanMacHeader mHdr;
        lorawan::LoraFrameHeader fHdr;
        Ptr<Packet> myPacket = packet->Copy ();
        myPacket->RemoveHeader (mHdr);
        myPacket->RemoveHeader (fHdr);
        int nwk_addr = int(fHdr.GetAddress().GetNwkAddr());
        node_map->at(nwk_addr).recieved_packets.push_back(myPacket);

        std::vector<uint8_t> buf(myPacket->GetSize());
        myPacket->CopyData(buf.data(), buf.size());
        LoRaWANPayload payload = {};
        if (buf.size() >= sizeof(payload)) {
            std::memcpy(&payload, buf.data(), sizeof(payload));
        }
        std::cout << "[INFO] received packet from: " << nwk_addr << ", payload: " << payload.c << std::endl;
    }

    void OnActivateNode (Ptr<lorawan::LoraNetDevice> device, GarbageBoxSensor* gs, NodeInfo* node, Time interval)
    {
        unsigned int random_value = tarako::TarakoUtil::CreateRandomInt(
            tarako::TarakoConst::RANDOM_VALUE_RANGE_BEGIN,
            tarako::TarakoConst::RANDOM_VALUE_RANGE_END
        );
        GarbageBoxStatus status = tarako::TarakoUtil::GetGarbageBoxStatus(
            gs,
            random_value,
            tarako::TarakoConst::GARBAGE_BOX_VOLUME
        );
        LoRaWANPayload payload = LoRaWANPayload{status};
        Ptr<Packet> new_packet = Create<Packet>((uint8_t *)&payload, sizeof(payload));
        device->Send(new_packet);
        node->sent_packets.push_back(new_packet);
        std::cout << "[INFO] send packet" << std::endl;
        Simulator::Schedule(Seconds(10), &OnActivateNode, device, gs, node, Seconds(10));
    }

    void OnLoRaWANEnergyConsumptionChangeForGroup(tarako::TarakoNodeData* node_data, double oldValue, double newValue)
    {
        node_data->lora_energy_consumption = newValue;
        node_data->stack_lora_ec.push_back(newValue);
    }

    void OnPacketRecievedAtNetworkServerForGroup (std::unordered_map<int, tarako::TarakoNodeData>* node_data_map, Ptr<Packet const> packet)
    {
        lorawan::LorawanMacHeader mHdr = {};
        lorawan::LoraFrameHeader fHdr = {};
        Ptr<Packet> lora_packet = packet->Copy ();
        lora_packet->RemoveHeader (mHdr);
        lora_packet->RemoveHeader (fHdr);

        int nwk_addr = int(fHdr.GetAddress().GetNwkAddr());
        auto& node = node_data_map->at(nwk_addr);
        node.received_packets_by_lora.push_back(lora_packet);

        std::vector<uint8_t> buf(lora_packet->GetSize());
        lora_packet->CopyData(buf.data(), buf.size());

        NS_LOG_INFO("---  OnPacketRecievedAtNetworkServerForGroup ---");
        NS_LOG_INFO("(id)                 : " << node.id);
        NS_LOG_INFO("(lora net addr)      : " << node.lora_network_addr);

        if (node.EnableGrouping && !node.group_node_addrs.empty()) {
            NS_LOG_INFO("(mode)   : " << "grouping");
            TarakoGroupLeaderPayload gl_payload;
            if (DeserializeLeaderPayload(buf.data(), buf.size(), gl_payload)) {
                for (const auto& gm : gl_payload.node_infos) {
                    NS_LOG_INFO("(from)   : " << std::get<0>(gm));
                    NS_LOG_INFO("(status) : " << std::get<1>(gm));
                }
            }
        } else {
            NS_LOG_INFO("(mode)   : " << "only lorawan");
            tarako::LoRaWANPayload lorawan_payload = {};
            if (buf.size() >= sizeof(lorawan_payload)) {
                std::memcpy(&lorawan_payload, buf.data(), sizeof(lorawan_payload));
            }
            NS_LOG_INFO("(status) : " << lorawan_payload.c);
        }
        NS_LOG_INFO("------------------------------------------------");
    }

    void OnActivateNodeForGroup (tarako::TarakoNodeData* node_data)
    {
        unsigned int random_value = tarako::TarakoUtil::CreateRandomInt(
            tarako::TarakoConst::RANDOM_VALUE_RANGE_BEGIN,
            tarako::TarakoConst::RANDOM_VALUE_RANGE_END
        );
        GarbageBoxStatus status = tarako::TarakoUtil::GetGarbageBoxStatus(
            &node_data->sensor,
            random_value,
            tarako::TarakoConst::GARBAGE_BOX_VOLUME
        );
        switch (node_data->current_status)
        {
            case tarako::TarakoNodeStatus::only_lorawan:
            {
                LoRaWANPayload lorawan_payload = LoRaWANPayload{status};
                Ptr<Packet> new_packet = Create<Packet>((uint8_t *)&lorawan_payload, sizeof(lorawan_payload));
                if (node_data->lora_net_device != nullptr) {
                    node_data->lora_net_device->Send(new_packet);
                }
                node_data->sent_packets_by_lora.push_back(new_packet);
                RecordSimEvent("LORA_TX", node_data->id, node_data->ble_network_addr, "GW", "only_lorawan");
                NS_LOG_INFO("---  OnActivateNodeForGroup::only_lorawan ---");
                NS_LOG_INFO("(id)                 : " << node_data->id);
                NS_LOG_INFO("(lora net addr)      : " << node_data->lora_network_addr);
                NS_LOG_INFO("(garbage box status) : " << lorawan_payload.c);
                Simulator::Schedule(node_data->conn_interval, &OnActivateNodeForGroup, node_data);
                break;
            }
            case tarako::TarakoNodeStatus::group_leader:
            {
                NS_LOG_INFO("---  OnActivateNodeForGroup::group_leader ---");
                NS_LOG_INFO("(id)                 : " << node_data->id);
                NS_LOG_INFO("(lora net addr)      : " << node_data->lora_network_addr);
                break;
            }
            case tarako::TarakoNodeStatus::group_member:
            {
                TarakoGroupMemberPayload gm_payload = TarakoGroupMemberPayload{
                    status,
                    node_data->lora_energy_consumption,
                    static_cast<int>(node_data->sent_packets_by_ble.size() + node_data->received_packets_by_ble.size())
                };
                auto gm_bytes = SerializeMemberPayload(gm_payload);
                Ptr<Packet> new_packet = Create<Packet>(gm_bytes.data(), gm_bytes.size());
                auto lr_nwk_addr = Mac16Address(node_data->leader_node_addr.c_str());
                if (node_data->lr_wpan_net_device != nullptr) {
                    node_data->lr_wpan_net_device->Send(new_packet, lr_nwk_addr, 0);
                }
                node_data->sent_packets_by_ble.push_back(new_packet);
                RecordSimEvent("BLE_GM_TX", node_data->id, node_data->ble_network_addr, node_data->leader_node_addr, "sensor");

                NS_LOG_INFO("---  OnActivateNodeForGroup::group_member ---");
                NS_LOG_INFO("(id)                         : " << node_data->id);
                NS_LOG_INFO("(ble net addr)               : " << node_data->ble_network_addr);
                NS_LOG_INFO("(leader net addr)            : " << node_data->leader_node_addr);
                NS_LOG_INFO("(garbage box status)         : " << gm_payload.status);
                Simulator::Schedule(node_data->conn_interval, &OnActivateNodeForGroup, node_data);
                break;
            }
            default:
                break;
        }
    }

    void BuildAggregatedPayloadAndCandidates (
        const tarako::TarakoNodeData& leader_node,
        tarako::TarakoGroupLeaderPayload& out_payload,
        std::vector<std::tuple<std::string, double>>& out_candidates
    )
    {
        out_payload.node_infos.clear();
        out_candidates.clear();

        for (const auto& bp : leader_node.buffered_packets)
        {
            const std::string& sent_from = std::get<0>(bp);
            Ptr<Packet> data_sent = std::get<1>(bp);
            std::vector<uint8_t> buf(data_sent->GetSize());
            data_sent->CopyData(buf.data(), buf.size());

            TarakoGroupMemberPayload gm_payload = {};
            if (DeserializeMemberPayload(buf.data(), buf.size(), gm_payload))
            {
                out_payload.node_infos.emplace_back(sent_from, gm_payload.status);
                double gm_total = CalcTotalNodeEnergy(
                    gm_payload.lora_energy_consumption,
                    static_cast<size_t>(gm_payload.cnt_ble),
                    0
                );
                out_candidates.emplace_back(sent_from, gm_total);
            }
        }

        // Leader's own energy candidate (uses leader's own BLE address)
        double leader_total = CalcTotalNodeEnergy(
            leader_node.lora_energy_consumption,
            leader_node.sent_packets_by_ble.size(),
            leader_node.received_packets_by_ble.size()
        );
        out_candidates.emplace_back(leader_node.ble_network_addr, leader_total);
    }

    void ApplyDownlinkTransition (
        tarako::TarakoNodeData* node_data,
        const tarako::TarakoGroupDownlink& downlink
    )
    {
        std::ostringstream oss;
        oss << downlink.next_leader_id;
        const std::string next_leader_str = oss.str();
        if (next_leader_str.empty()) {
            return;
        }
        if (node_data->ble_network_addr == next_leader_str) {
            node_data->current_status = tarako::TarakoNodeStatus::group_leader;
            node_data->leader_node_addr = node_data->ble_network_addr;
            RecordSimEvent("ROLE_GL", node_data->id, node_data->ble_network_addr, next_leader_str, "promoted");
            NS_LOG_INFO("[UPDATE] Topology: promoted to group_leader (" << node_data->ble_network_addr << ")");
        } else {
            node_data->leader_node_addr = next_leader_str;
            NS_LOG_INFO("[UPDATE] Topology: updated leader to " << next_leader_str);
        }
    }

    void HandleLeaderReceive (
        tarako::TarakoNodeData* node_data,
        const std::string& src_addr,
        Ptr<Packet> packet
    )
    {
        node_data->received_packets_by_ble.push_back(packet->Copy());
        RecordSimEvent("BLE_RX", node_data->id, src_addr, node_data->ble_network_addr, "at_gl");
        node_data->buffered_packets.emplace_back(src_addr, packet->Copy());

        if (node_data->buffered_packets.size() < node_data->group_node_addrs.size()) {
            return;
        }

        TarakoGroupLeaderPayload gl_payload;
        std::vector<std::tuple<std::string, double>> candidates;
        BuildAggregatedPayloadAndCandidates(*node_data, gl_payload, candidates);

        auto gl_bytes = SerializeLeaderPayload(gl_payload);
        Ptr<Packet> lora_pkt = Create<Packet>(gl_bytes.data(), gl_bytes.size());
        if (node_data->lora_net_device != nullptr) {
            node_data->lora_net_device->Send(lora_pkt);
        }
        node_data->sent_packets_by_lora.push_back(lora_pkt);
        RecordSimEvent("LORA_TX", node_data->id, node_data->ble_network_addr, "GW",
                       "agg=" + std::to_string(gl_payload.node_infos.size()));
        node_data->buffered_packets.clear();

        NS_LOG_INFO("----  HandleLeaderReceive.SendAggregatePayload()  ----");
        NS_LOG_INFO("(id)            : " << node_data->id);
        NS_LOG_INFO("(ble net addr)  : " << node_data->ble_network_addr);
        NS_LOG_INFO("(aggregate num) : " << gl_payload.node_infos.size());

        if (!node_data->EnableEqualization) {
            return;
        }

        std::string next_leader_id_str = TarakoUtil::GetNextGroupLeader(candidates);
        if (next_leader_id_str.empty() || next_leader_id_str == node_data->ble_network_addr) {
            return;
        }

        Mac16Address next_leader_id(next_leader_id_str.c_str());
        TarakoGroupDownlink downlink{next_leader_id};
        auto dl_bytes = SerializeDownlink(downlink);

        for (const auto& peer : node_data->group_node_addrs)
        {
            const std::string& peer_ble = std::get<1>(peer);
            Ptr<Packet> dl_pkt = Create<Packet>(dl_bytes.data(), dl_bytes.size());
            if (node_data->lr_wpan_net_device != nullptr) {
                node_data->lr_wpan_net_device->Send(dl_pkt, Mac16Address(peer_ble.c_str()), 0);
            }
            node_data->sent_packets_by_ble.push_back(dl_pkt);
            RecordSimEvent("BLE_DL_TX", node_data->id, node_data->ble_network_addr, peer_ble,
                           "next=" + next_leader_id_str);
        }

        node_data->current_status = tarako::TarakoNodeStatus::group_member;
        node_data->leader_node_addr = next_leader_id_str;
        RecordSimEvent("ROLE_GM", node_data->id, node_data->ble_network_addr, next_leader_id_str, "stepped_down");
        Simulator::Schedule(node_data->conn_interval, &OnActivateNodeForGroup, node_data);
    }

    void HandleMemberReceive (
        tarako::TarakoNodeData* node_data,
        const std::string& src_addr,
        Ptr<Packet> packet
    )
    {
        node_data->received_packets_by_ble.push_back(packet->Copy());
        RecordSimEvent("BLE_RX", node_data->id, src_addr, node_data->ble_network_addr, "at_gm");
        std::vector<uint8_t> buf(packet->GetSize());
        packet->CopyData(buf.data(), buf.size());

        TarakoGroupDownlink downlink = {};
        if (DeserializeDownlink(buf.data(), buf.size(), downlink)) {
            ApplyDownlinkTransition(node_data, downlink);
        }

        NS_LOG_INFO("----  HandleMemberReceive()  ----");
        NS_LOG_INFO("(id)             : " << node_data->id);
        NS_LOG_INFO("(ble net addr)   : " << node_data->ble_network_addr);
        NS_LOG_INFO("(from)           : " << src_addr);
        NS_LOG_INFO("(current status) : " << node_data->current_status);
    }

    void DataIndication (tarako::TarakoNodeData* node_data, McpsDataIndicationParams params, Ptr<Packet> packet)
    {
        std::ostringstream ble_src_addr;
        ble_src_addr << params.m_srcAddr;

        if (node_data->current_status == tarako::TarakoNodeStatus::group_leader) {
            HandleLeaderReceive(node_data, ble_src_addr.str(), packet);
        } else if (node_data->current_status == tarako::TarakoNodeStatus::group_member) {
            HandleMemberReceive(node_data, ble_src_addr.str(), packet);
        }
    }

    void DataConfirm (McpsDataConfirmParams params) {}

}
}
