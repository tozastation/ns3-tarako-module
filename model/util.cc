/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */

#include <random>
#include <vector>
#include <string>
#include <tuple>

#include "csv.h"
#include "const.h"
#include "util.h"
#include <chrono>
#include <sstream>
#include <iomanip>
#include <iostream>

namespace ns3 {
namespace tarako {


GarbageBoxStatus TarakoUtil::GetGarbageBoxStatus(GarbageBoxSensor* gs, unsigned int add, unsigned int max_volume)
{
    if (gs->current_volume == 0) 
    {
        gs->current_volume = gs->current_volume + add;
        return GarbageBoxStatus::EMPTY;
    }
    else if (0 < gs->current_volume && gs->current_volume < max_volume) 
    {
        gs->current_volume = gs->current_volume + add;
        return GarbageBoxStatus::FILLED;
    } 
    else
    {
        gs->current_volume = 0;
        return GarbageBoxStatus::FULL;
    } 
}

int TarakoUtil::CreateRandomInt(int begin, int end)
{
    std::random_device rd;
	std::mt19937 mt(rd());
	std::uniform_int_distribution<int> dice(begin,end);
    return dice(mt);
}

double TarakoUtil::ConvertStringToDouble(std::string value)
{
    return stod(value);
}

bool TarakoUtil::IsSupportedGarbageBoxType(std::string value)
{
    if (!value.empty() && value.back() == '\r')
    {
        value.pop_back();
    }
    if (value == "○")
    {
        return true;
    }
    if (value.empty())
    {
        return false;
    }
    try
    {
        return std::stoi(value) != 0;
    }
    catch (const std::exception&)
    {
        return false;
    }
}

namespace {
bool IsNumericField(const std::string& s)
{
    if (s.empty())
    {
        return false;
    }
    try
    {
        size_t pos = 0;
        (void)std::stod(s, &pos);
        return pos == s.size();
    }
    catch (const std::exception&)
    {
        return false;
    }
}
} // namespace

std::vector<GarbageBox> TarakoUtil::GetGarbageBox(std::string csv_file)
{
    std::vector<std::vector<std::string>> data;
    std::vector<GarbageBox> g_boxes;
    Csv objCsv(csv_file);
    if (!objCsv.getCsv(data)) {
        throw 1;
    }
    unsigned int start_row = 0;
    if (!data.empty() && data[0].size() > static_cast<size_t>(TarakoConst::LATITUDE) &&
        !IsNumericField(data[0][TarakoConst::LATITUDE])) {
        start_row = 1;
    }
    for (unsigned int row = start_row; row < data.size(); row++) {
        std::vector<std::string> rec = data[row];
        if (rec.size() <= static_cast<size_t>(TarakoConst::RESOURCE)) {
            continue;
        }
        GarbageBox g_box;

        g_box.id            = rec[TarakoConst::ID];
        g_box.latitude      = stod(rec[TarakoConst::LATITUDE]);
        g_box.longitude     = stod(rec[TarakoConst::LONGITUDE]);
        g_box.burnable      = TarakoUtil::IsSupportedGarbageBoxType(rec[TarakoConst::BURNABLE]);
        g_box.incombustible = TarakoUtil::IsSupportedGarbageBoxType(rec[TarakoConst::INCOMBUSTIBLE]);
        g_box.resource      = TarakoUtil::IsSupportedGarbageBoxType(rec[TarakoConst::RESOURCE]);
 
        g_boxes.push_back(g_box);
    }
    return g_boxes;
}

std::vector<std::string> TarakoUtil::GetPairGarbageBox(std::string csv_file, std::string belong_to)
{
    std::vector<std::vector<std::string>> data;
    std::vector<std::string> result;
    Csv objCsv(csv_file);
    if (!objCsv.getCsv(data)) {
        throw 1;
    }
    for (unsigned int row = 0; row < data.size(); row++) {
        std::vector<std::string> rec = data[row];
        if (rec.empty()) {
            continue;
        }
        std::string base = rec[0];
        if (base == belong_to) {
            for (size_t i = 1; i < rec.size(); ++i) {
                std::string v = rec[i];
                if (!v.empty() && v.back() == '\r') {
                    v.pop_back();
                }
                if (!v.empty() && base != v) {
                    result.push_back(v);
                }
            }
            break;
        }
    }
    return result;
}


std::string TarakoUtil::GetFirstLeader(std::vector<std::tuple<int, std::string>> group_addrs, int my_lora_addr, std::string my_ble_addr) {
    int         nwk_addr = my_lora_addr;
    std::string ble_addr = my_ble_addr;
    for(auto item: group_addrs) {
        if (nwk_addr>std::get<0>(item)) {
            nwk_addr = std::get<0>(item);
            ble_addr = std::get<1>(item);
        }
    }
    return ble_addr;
}

std::string TarakoUtil::GetNextGroupLeader(std::vector<std::tuple<std::string, double>> nodes)
{
    if (nodes.empty())
    {
        return "";
    }
    std::string next_group_leader = std::get<0>(nodes.at(0));
    double lowest_energy_consumption = std::get<1>(nodes.at(0));
    for (auto& node: nodes)
    {
        double e_v = std::get<1>(node);
        if (lowest_energy_consumption > e_v)
        {
            lowest_energy_consumption = e_v;
            next_group_leader = std::get<0>(node);
        }
    }
    return next_group_leader;
}

bool TarakoUtil::IsMultipleNode(tarako::GarbageBox g_box)
{
    int count = 0;
    if (g_box.burnable) count++;
    if (g_box.incombustible) count++;
    if (g_box.resource) count++;
    
    return count > 1;
}

std::string TarakoUtil::GetCurrentTimeStamp()
{
    auto now = std::chrono::system_clock::now();
    auto now_c = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(localtime(&now_c), "%Y%m%d_%H%M%S");
    return ss.str();
}

}
}