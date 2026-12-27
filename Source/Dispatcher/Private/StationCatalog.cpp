#include "StationSimulation.h"
#include "rapidjson/document.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace Dispatcher
{
namespace
{
using Value = rapidjson::Value;
const Value* Field(const Value& row, const char* name)
{
    if (!row.IsObject()) return nullptr;
    const auto member = row.FindMember(name);
    return member == row.MemberEnd() ? nullptr : &member->value;
}
std::string Text(const Value& row, const char* name)
{
    const auto* field = Field(row, name);
    return field && field->IsString() ? std::string(field->GetString(), field->GetStringLength()) : std::string();
}
int Number(const Value& row, const char* name)
{
    const auto* field = Field(row, name);
    return field && field->IsInt() ? field->GetInt() : -1;
}
double Decimal(const Value& row, const char* name)
{
    const auto* field = Field(row, name);
    return field && field->IsNumber() ? field->GetDouble() : -1;
}
bool Reachable(const StationDef& station, const TripDef& trip)
{
    const auto& entry = station.blocks[trip.startBlock];
    std::set<int> seen{entry.a == trip.startNode ? entry.b : entry.a};
    std::vector<int> frontier(seen.begin(), seen.end());
    while (!frontier.empty())
    {
        int node = frontier.back();
        frontier.pop_back();
        if (node == trip.target) return true;
        for (const auto& block : station.blocks)
        {
            if (&block == &entry || (node != block.a && node != block.b)) continue;
            int next = node == block.a ? block.b : block.a;
            if (seen.insert(next).second) frontier.push_back(next);
        }
    }
    return false;
}

// A pair of simultaneous arrivals has exactly one shared onward track.
OpeningChoice FindOpening(const StationDef& station)
{
    OpeningChoice choice;
    int joiningNode = NoIndex;
    int count = 0;
    for (int i = 0; i < static_cast<int>(station.trips.size()); ++i)
    {
        const auto& trip = station.trips[i];
        if (trip.spawnTick != 0) continue;
        if (count == 2) return {};
        const auto& entry = station.blocks[trip.startBlock];
        const int node = entry.a == trip.startNode ? entry.b : entry.a;
        if (node == trip.target || (count && node != joiningNode)) return {};
        joiningNode = node;
        choice.trains[count++] = i;
    }
    if (count != 2 || station.trips[choice.trains[0]].startBlock == station.trips[choice.trains[1]].startBlock)
        return {};
    for (int b = 0; b < static_cast<int>(station.blocks.size()); ++b)
    {
        const auto& edge = station.blocks[b];
        if (edge.a != joiningNode && edge.b != joiningNode) continue;
        if (std::any_of(station.signals.begin(), station.signals.end(),
                        [b](const SignalDef& signal) { return signal.block == b; })) continue;
        if (choice.block != NoIndex) return {};
        choice.block = b;
    }
    return choice;
}

std::string Parse(const Value& row, StationDef& station)
{
    station.id = Text(row, "stationId");
    station.title = Text(row, "title");
    station.brief = Text(row, "brief");
    station.artKey = Text(row, "artKey");
    station.revision = Number(row, "revision");
    station.timeLimit = Number(row, "timeLimit");
    station.tickSeconds = Decimal(row, "tickSeconds");
    if (station.id.empty() || station.id != Text(row,"Name") || station.title.empty() || station.revision < 1
        || station.timeLimit < 1 || station.timeLimit > 100000 || station.tickSeconds < 0.05 || station.tickSeconds > 60)
        return "station header";
    for (auto name : {"nodes", "blocks", "signals", "switches", "trips"})
        if (!Field(row,name) || !Field(row,name)->IsArray()) return name;

    std::map<std::string, int> nodes, blocks;
    for (const auto& node : row["nodes"].GetArray())
    {
        const auto id = Text(node,"id");
        double x = Decimal(node,"x"), y = Decimal(node,"y");
        if (id.empty() || nodes.count(id) || x < 0 || x > 1 || y < 0 || y > 1) return "node: " + id;
        nodes.emplace(id, static_cast<int>(station.nodes.size()));
        station.nodes.push_back({id, static_cast<float>(x), static_cast<float>(y), Text(node,"label")});
        if (station.nodes.back().label.empty()) station.nodes.back().label = id;
    }
    for (const auto& block : row["blocks"].GetArray())
    {
        const auto id = Text(block,"id"), a = Text(block,"a"), b = Text(block,"b");
        int time = Number(block,"time");
        if (id.empty() || blocks.count(id) || !nodes.count(a) || !nodes.count(b) || a == b || time < 1 || time > 100000)
            return "block: " + id;
        blocks.emplace(id, static_cast<int>(station.blocks.size()));
        station.blocks.push_back({id, nodes.at(a), nodes.at(b), time, Text(block,"label")});
        if (station.blocks.back().label.empty()) station.blocks.back().label = id;
    }
    std::set<int> switchNodes;
    for (const auto& sw : row["switches"].GetArray())
    {
        const auto node = nodes.find(Text(sw,"node"));
        const auto* branches = Field(sw,"branches");
        if (node == nodes.end() || !switchNodes.insert(node->second).second ||
            !branches || !branches->IsArray() || branches->Size() < 2) return "switch node";
        SwitchDef item{node->second, {}};
        for (const auto& branch : branches->GetArray())
        {
            if (!branch.IsString() || !blocks.count(branch.GetString())) return "switch branch";
            int index = blocks.at(branch.GetString());
            const auto& b = station.blocks[index];
            if ((b.a != item.node && b.b != item.node) ||
                std::find(item.branches.begin(),item.branches.end(),index) != item.branches.end()) return "switch incidence";
            item.branches.push_back(index);
        }
        station.switches.push_back(std::move(item));
    }
    std::set<std::string> signals, trips;
    std::map<std::string, int> entries;
    for (const auto& signal : row["signals"].GetArray())
    {
        const auto id = Text(signal,"id"), start = Text(signal,"entry"), block = Text(signal,"block");
        if (id.empty() || !signals.insert(id).second || entries.count(start) || !nodes.count(start) || !blocks.count(block))
            return "signal: " + id;
        const auto& edge = station.blocks[blocks.at(block)];
        if (edge.a != nodes.at(start) && edge.b != nodes.at(start)) return "signal incidence: " + id;
        entries.emplace(start, blocks.at(block));
        station.signals.push_back({id,nodes.at(start),blocks.at(block)});
    }
    for (const auto& trip : row["trips"].GetArray())
    {
        const auto id = Text(trip,"id"), start = Text(trip,"start"), target = Text(trip,"target");
        int spawn = Number(trip,"spawnTick"), due = Number(trip,"dueTick");
        if (id.empty() || !trips.insert(id).second || !entries.count(start) || !nodes.count(target)
            || spawn < 0 || due < spawn || due > station.timeLimit || (Text(trip,"rule") != "Exit" && Text(trip,"rule") != "Turnback"))
            return "trip: " + id;
        TripDef def{id, Text(trip,"title"), spawn, entries.at(start), nodes.at(start), nodes.at(target), due};
        if (def.title.empty() || !Reachable(station, def)) return "trip destination: " + id;
        if (Text(trip,"rule") == "Turnback")
        {
            auto back = nodes.find(Text(trip,"returnTarget"));
            def.dwell = Number(trip,"dwell");
            if (back == nodes.end() || back->second == def.target || def.dwell < 1 || def.dwell > station.timeLimit)
                return "turnback: " + id;
            auto check = def;
            check.target = def.returnTarget = back->second;
            if (def.returnTarget != def.startNode && !Reachable(station,check)) return "return destination: " + id;
        }
        station.trips.push_back(std::move(def));
    }
    station.opening = FindOpening(station);
    return station.trips.empty() ? "empty timetable" : "";
}
}

bool LoadCatalog(const std::string& json, std::vector<StationDef>& catalog, std::string& error)
{
    rapidjson::Document doc;
    doc.Parse<rapidjson::kParseValidateEncodingFlag>(json.c_str());
    if (doc.HasParseError() || !doc.IsArray() || doc.Empty())
    {
        error = "Expected a JSON array of station rows";
        return false;
    }
    std::vector<StationDef> parsed;
    std::set<std::string> ids;
    for (const auto& row : doc.GetArray())
    {
        StationDef station;
        error = Parse(row,station);
        if (!error.empty()) return false;
        if (!ids.insert(station.id).second) { error = "duplicate station: " + station.id; return false; }
        parsed.push_back(std::move(station));
    }
    catalog.swap(parsed);
    return true;
}
}
