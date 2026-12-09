/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "group_node.h"
#include "const.h"
#include "ns3/simulator.h"
#include <cstring>

namespace ns3 {
namespace tarako {
    TarakoNodeData::TarakoNodeData()
        : id(0),
          total_energy_consumption(0.0),
          current_status(TarakoNodeStatus::only_lorawan),
          EnableGrouping(false),
          EnableEqualization(false),
          lora_network_addr(0),
          lora_energy_consumption(0.0),
          ble_energy_consumption(0.0),
          sensor{0}
    {}

    std::string TarakoNodeData::ToString()
    {
        std::stringstream ss;
        ss << "    -------------------------------------------------    " << std::endl;
        ss << "id                               : " << this->id << std::endl;
        ss << "lora network addr                : " << this->lora_network_addr << std::endl;
        ss << "ble network addr                 : " << this->ble_network_addr << std::endl;
        ss << "belong to                        : " << this->belong_to << std::endl;
        ss << "position                         : " << this->position << std::endl;
        ss << "current status                   : " << this->current_status << std::endl;
        ss << "activate time                    : " << this->activate_time.GetSeconds() << "s" << std::endl;
        ss << "connection interval              : " << this->conn_interval.GetSeconds() << "s" << std::endl;
        ss << "total energy consumption         : " << this->total_energy_consumption << "A" << std::endl;
        ss << "lorawan energy consumption       : " << this->lora_energy_consumption << "A" << std::endl;
        ss << "ble energy consumption           : " << this->ble_energy_consumption << "A" << std::endl;
        ss << "sent packets by lora number      : " << this->sent_packets_by_lora.size() << std::endl;
        ss << "received packets by lora number  : " << this->received_packets_by_lora.size() << std::endl;
        ss << "sent packets by ble number       : " << this->sent_packets_by_ble.size() << std::endl;
        ss << "received packets by ble number   : " << this->received_packets_by_ble.size() << std::endl;
        ss << "group leader node addr           : " << this->leader_node_addr << std::endl;
        for (auto& node_addr: this->group_node_addrs)
        {
            ss << "lora: " << std::get<0>(node_addr) << ", ";
            ss << "ble: " << std::get<1>(node_addr) << std::endl;
        }
        ss << "    -------------------------------------------------    " << std::endl;
        return ss.str();
    };

    namespace {
        void AppendU32(std::vector<uint8_t>& buf, uint32_t v)
        {
            const uint8_t* p = reinterpret_cast<const uint8_t*>(&v);
            buf.insert(buf.end(), p, p + sizeof(uint32_t));
        }

        bool ReadU32(const uint8_t* data, size_t size, size_t& offset, uint32_t& out)
        {
            if (offset + sizeof(uint32_t) > size) return false;
            std::memcpy(&out, data + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);
            return true;
        }
    } // namespace

    std::vector<uint8_t> SerializeLeaderPayload(const TarakoGroupLeaderPayload& payload)
    {
        std::vector<uint8_t> buf;
        AppendU32(buf, static_cast<uint32_t>(payload.node_infos.size()));
        for (const auto& info : payload.node_infos)
        {
            const std::string& addr = std::get<0>(info);
            uint32_t st = static_cast<uint32_t>(std::get<1>(info));
            AppendU32(buf, static_cast<uint32_t>(addr.size()));
            buf.insert(buf.end(), addr.begin(), addr.end());
            AppendU32(buf, st);
        }
        return buf;
    }

    bool DeserializeLeaderPayload(const uint8_t* data, size_t size, TarakoGroupLeaderPayload& out)
    {
        out.node_infos.clear();
        if (data == nullptr) return false;
        size_t offset = 0;
        uint32_t count = 0;
        if (!ReadU32(data, size, offset, count)) return false;
        for (uint32_t i = 0; i < count; ++i)
        {
            uint32_t addr_len = 0;
            if (!ReadU32(data, size, offset, addr_len)) return false;
            if (offset + addr_len + sizeof(uint32_t) > size) return false;
            std::string addr(reinterpret_cast<const char*>(data + offset), addr_len);
            offset += addr_len;
            uint32_t st_raw = 0;
            if (!ReadU32(data, size, offset, st_raw)) return false;
            out.node_infos.emplace_back(addr, static_cast<GarbageBoxStatus>(st_raw));
        }
        return offset == size;
    }

    std::vector<uint8_t> SerializeMemberPayload(const TarakoGroupMemberPayload& payload)
    {
        std::vector<uint8_t> buf(sizeof(TarakoGroupMemberPayload));
        std::memcpy(buf.data(), &payload, sizeof(TarakoGroupMemberPayload));
        return buf;
    }

    bool DeserializeMemberPayload(const uint8_t* data, size_t size, TarakoGroupMemberPayload& out)
    {
        if (data == nullptr || size < sizeof(TarakoGroupMemberPayload)) return false;
        std::memcpy(&out, data, sizeof(TarakoGroupMemberPayload));
        return true;
    }

    std::vector<uint8_t> SerializeDownlink(const TarakoGroupDownlink& downlink)
    {
        std::vector<uint8_t> buf(2);
        downlink.next_leader_id.CopyTo(buf.data());
        return buf;
    }

    bool DeserializeDownlink(const uint8_t* data, size_t size, TarakoGroupDownlink& out)
    {
        if (data == nullptr || size < 2) return false;
        out.next_leader_id.CopyFrom(data);
        return true;
    }

    double CalcBleEnergy(size_t tx_packets, size_t rx_packets)
    {
        return static_cast<double>(tx_packets) * TarakoConst::BLE_TX_ENERGY_PER_PACKET
             + static_cast<double>(rx_packets) * TarakoConst::BLE_RX_ENERGY_PER_PACKET;
    }

    double CalcTotalNodeEnergy(double lora_energy, size_t ble_tx_packets, size_t ble_rx_packets)
    {
        return lora_energy + CalcBleEnergy(ble_tx_packets, ble_rx_packets);
    }

    namespace {
        std::vector<TarakoSimEvent> g_sim_events;
    } // namespace

    void ClearSimEvents()
    {
        g_sim_events.clear();
    }

    void RecordSimEvent(const std::string& type, int node_id, const std::string& src_ble,
                        const std::string& dst_ble, const std::string& detail)
    {
        g_sim_events.push_back(TarakoSimEvent{
            Simulator::Now().GetSeconds(),
            type,
            node_id,
            src_ble,
            dst_ble,
            detail
        });
    }

    const std::vector<TarakoSimEvent>& GetSimEvents()
    {
        return g_sim_events;
    }
}
}