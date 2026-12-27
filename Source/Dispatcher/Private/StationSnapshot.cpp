#include "StationSimulation.h"
#include "rapidjson/document.h"
#include "rapidjson/stringbuffer.h"
#include "rapidjson/writer.h"
#include <utility>

namespace Dispatcher
{
std::string StationSimulation::Save() const
{
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> out(buffer);
    out.StartObject();
    out.Key("schema"); out.Int(1);
    out.Key("station"); out.String(station.id.c_str());
    out.Key("revision"); out.Int(station.revision);
    out.Key("tick"); out.Int(tick);
    out.Key("outcome"); out.Int(static_cast<int>(result));
    out.Key("blocks"); out.StartArray();
    for (const auto& b : blocks)
    {
        out.StartArray(); out.Int(static_cast<int>(b.phase)); out.Int(b.owner); out.EndArray();
    }
    out.EndArray();
    out.Key("trains"); out.StartArray();
    for (int i = 0; i < static_cast<int>(trains.size()); ++i)
    {
        const auto& t = trains[i];
        out.StartArray(); out.String(station.trips[i].id.c_str()); out.Int(t.position); out.Int(t.heading);
        out.Int(t.readyAt); out.Int(t.reservation); out.Int(t.grantedAt); out.Int(t.deliveredAt);
        out.Int(t.waitingBlock); out.Int(t.target); out.Int(t.dwellUntil); out.Bool(t.turned);
        out.Int(station.trips[i].dueTick); out.EndArray();
    }
    out.EndArray();
    out.Key("queue"); out.StartArray();
    for (const auto& c : pending)
    {
        out.StartArray(); out.Int(c.train); out.Int(c.block); out.Uint64(c.sequence); out.EndArray();
    }
    out.EndArray();
    out.Key("switches"); out.StartArray();
    for (const auto& sw : switches)
    {
        out.StartArray(); out.Int(sw.selected); out.Int(sw.deferred); out.Int(sw.owner); out.Int(sw.lockedBlock); out.EndArray();
    }
    out.EndArray();
    out.Key("inputs"); out.StartArray();
    for (const auto& c : journal)
    {
        out.StartArray(); out.Int(c.tick); out.Int(c.type); out.Int(c.subject); out.Int(c.block); out.Uint64(c.sequence); out.EndArray();
    }
    out.EndArray(); out.EndObject();
    return buffer.GetString();
}

bool StationSimulation::Restore(const std::string& json)
{
    rapidjson::Document d;
    d.Parse(json.c_str());
    if (d.HasParseError() || !d.IsObject() || !d.HasMember("tick") || !d["tick"].IsInt() ||
        d["tick"].GetInt() < 0 || d["tick"].GetInt() > station.timeLimit || !d.HasMember("inputs") ||
        !d["inputs"].IsArray()) return false;
    StationSimulation replay(station);
    auto stepTo = [&](int target)
    {
        if (target < replay.tick || target > d["tick"].GetInt()) return false;
        while (replay.tick < target)
        {
            if (replay.result != Outcome::Running) return false;
            replay.Step();
        }
        return true;
    };
    for (const auto& c : d["inputs"].GetArray())
    {
        if (!c.IsArray() || c.Size() != 5 || !c[0].IsInt() || !c[1].IsInt() || !c[2].IsInt() ||
            !c[3].IsInt() || !c[4].IsUint64() || !stepTo(c[0].GetInt())) return false;
        if (c[1].GetInt() == 0)
        {
            if (!replay.QueueCommand(c[2].GetInt(), c[3].GetInt(), c[4].GetUint64())) return false;
        }
        else if (c[1].GetInt() != 1 || !replay.SetSwitch(c[2].GetInt(), c[3].GetInt())) return false;
    }
    if (!stepTo(d["tick"].GetInt()) || replay.Save() != json) return false;
    *this = std::move(replay);
    return true;
}
}
