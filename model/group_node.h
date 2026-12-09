#ifndef GROUP_NODE_HPP
#define GROUP_NODE_HPP

#include <string>
#include <vector>

#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/timer.h"
#include "ns3/position-allocator.h"
#include "ns3/lora-net-device.h"
#include "garbage_station.h"
#include <ns3/lr-wpan-net-device.h>

namespace ns3 {
namespace tarako {
    enum TarakoNodeStatus: int {
        group_leader = 1,
        group_member = 2,
        only_lorawan = 3
    };

    class TarakoNodeData
    {
        public:
        // Basic Info
        int id;
        std::string belong_to;
        
        ns3::Vector3D position;
        ns3::Time activate_time;
        ns3::Time conn_interval;
        double total_energy_consumption;
        // Group Info
        TarakoNodeStatus current_status;
        std::string leader_node_addr;
        std::vector<std::tuple<int, std::string>> group_node_addrs;
        bool EnableGrouping;
        bool EnableEqualization; 
        // LoRaWAN
        int lora_network_addr;
        double lora_energy_consumption;
        std::vector<double> stack_lora_ec;
        std::vector<Ptr<Packet>> sent_packets_by_lora;
        std::vector<Ptr<Packet>> received_packets_by_lora;
        // BLE
        std::string ble_network_addr;
        double ble_energy_consumption;
        std::vector<Ptr<Packet>> sent_packets_by_ble;
        std::vector<Ptr<Packet>> received_packets_by_ble;
        std::vector<std::tuple<std::string, Ptr<Packet>>> buffered_packets;
        // Net Device Object
        Ptr<lorawan::LoraNetDevice> lora_net_device;
        Ptr<ns3::LrWpanNetDevice> lr_wpan_net_device;
        // Sensor
        tarako::GarbageBoxSensor sensor;
        TarakoNodeData();
        std::string ToString();
    };

    struct TarakoGroupLeaderPayload {
        std::vector<std::tuple<std::string, GarbageBoxStatus>> node_infos;
    };

    struct TarakoGroupMemberPayload {
        GarbageBoxStatus status;
        double lora_energy_consumption;
        int cnt_ble;
    };

    struct TarakoGroupDownlink {
        ns3::Mac16Address next_leader_id;
    };

    // Pure serialization / deserialization helpers (avoid raw memcpy of non-POD structs)
    std::vector<uint8_t> SerializeLeaderPayload(const TarakoGroupLeaderPayload& payload);
    bool DeserializeLeaderPayload(const uint8_t* data, size_t size, TarakoGroupLeaderPayload& out);

    std::vector<uint8_t> SerializeMemberPayload(const TarakoGroupMemberPayload& payload);
    bool DeserializeMemberPayload(const uint8_t* data, size_t size, TarakoGroupMemberPayload& out);

    std::vector<uint8_t> SerializeDownlink(const TarakoGroupDownlink& downlink);
    bool DeserializeDownlink(const uint8_t* data, size_t size, TarakoGroupDownlink& out);

    // Unified energy calculation helpers
    double CalcBleEnergy(size_t tx_packets, size_t rx_packets);
    double CalcTotalNodeEnergy(double lora_energy, size_t ble_tx_packets, size_t ble_rx_packets);

    // Lightweight timeline event recorder for topology/collision animation
    struct TarakoSimEvent {
        double time_s;
        std::string type;      // BLE_GM_TX, BLE_DL_TX, BLE_RX, LORA_TX, ROLE_GL, ROLE_GM
        int node_id;
        std::string src_ble;
        std::string dst_ble;
        std::string detail;
    };

    void ClearSimEvents();
    void RecordSimEvent(const std::string& type, int node_id, const std::string& src_ble,
                        const std::string& dst_ble, const std::string& detail = "");
    const std::vector<TarakoSimEvent>& GetSimEvents();
}
}
#endif