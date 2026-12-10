/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
#include "ns3/group_node.h"

#include "ns3/const.h"

namespace ns3 {
namespace tarako {

double
CalcBleEnergy (size_t tx_packets, size_t rx_packets)
{
  return static_cast<double> (tx_packets) * TarakoConst::BLE_TX_ENERGY_PER_PACKET
       + static_cast<double> (rx_packets) * TarakoConst::BLE_RX_ENERGY_PER_PACKET;
}

double
CalcTotalNodeEnergy (double lora_energy, size_t ble_tx_packets, size_t ble_rx_packets)
{
  return lora_energy + CalcBleEnergy (ble_tx_packets, ble_rx_packets);
}

} // namespace tarako
} // namespace ns3
