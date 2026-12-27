#include "StationSimulation.h"
#include <algorithm>
#include <tuple>
#include <utility>

namespace Dispatcher
{
bool ExitArrivalRule::ShouldDeliver(const TripDef&, const TrainState& train, int tick) const
{
    return train.heading == train.target && tick >= train.readyAt;
}

bool TurnbackRule::ShouldDeliver(const TripDef&, const TrainState& train, int tick) const
{
    return train.turned && train.heading == train.target && tick >= train.readyAt;
}

StationSimulation::StationSimulation(StationDef definition)
    : station(std::move(definition)), blocks(station.blocks.size()), trains(station.trips.size())
{
    for (const auto& sw : station.switches) switches.push_back({sw.branches.front()});
    for (int i = 0; i < static_cast<int>(trains.size()); ++i) trains[i].target = station.trips[i].target;
    SpawnDue();
}

void StationSimulation::SpawnDue()
{
    for (int i = 0; i < static_cast<int>(trains.size()); ++i)
    {
        const auto& trip = station.trips[i];
        auto& train = trains[i];
        if (train.position != NoIndex || train.deliveredAt != NoIndex || trip.spawnTick > tick)
            continue;
        const int entry = trip.startBlock;
        if (blocks[entry].phase != Phase::Free)
        {
            train.waitingBlock = entry;
            continue;
        }
        const auto& block = station.blocks[entry];
        blocks[entry] = {Phase::Occupied, i};
        train.position = entry;
        train.heading = block.a == trip.startNode ? block.b : block.a;
        train.readyAt = tick + block.time;
        train.waitingBlock = NoIndex;
        events.push_back({EventKind::Spawn, i, entry});
    }
}

bool StationSimulation::CanPlan(int trainId, int blockId) const
{
    if (result != Outcome::Running || trainId < 0 || trainId >= static_cast<int>(trains.size())
        || blockId < 0 || blockId >= static_cast<int>(blocks.size()))
        return false;
    const auto& train = trains[trainId];
    const auto& block = station.blocks[blockId];
    return train.position != NoIndex && train.position != blockId && train.reservation == NoIndex
        && tick >= train.dwellUntil && train.heading != train.target && (block.a == train.heading || block.b == train.heading);
}

int StationSimulation::PendingBlock(int train) const
{
    for (const auto& command : pending)
        if (command.train == train) return command.block;
    return NoIndex;
}

bool StationSimulation::CanChooseOrder() const
{
    const auto& choice = station.opening;
    return tick == 0 && choice.block != NoIndex && pending.empty() &&
        CanPlan(choice.trains[0], choice.block) && CanPlan(choice.trains[1], choice.block);
}

int StationSimulation::QueuePlace(int train) const
{
    const auto item = std::find_if(pending.begin(), pending.end(),
        [train](const Command& command) { return command.train == train; });
    if (item == pending.end()) return 0;
    int place = 1;
    for (const auto& other : pending)
        if (other.block == item->block && std::tie(other.sequence, station.trips[other.train].id) <
            std::tie(item->sequence, station.trips[item->train].id)) ++place;
    return place;
}

bool StationSimulation::QueueOpening(int firstTrain)
{
    const auto& choice = station.opening;
    if (!CanChooseOrder() || (firstTrain != choice.trains[0] && firstTrain != choice.trains[1]))
        return false;
    const int second = choice.trains[firstTrain == choice.trains[0] ? 1 : 0];
    // Both paths are validated against the same tick. The save journal keeps two regular orders.
    const auto sequence = NextOrderNumber();
    return QueueCommand(firstTrain, choice.block, sequence) &&
           QueueCommand(second, choice.block, sequence + 1);
}

bool StationSimulation::QueueCommand(int train, int block, std::uint64_t sequence)
{
    if (!CanPlan(train, block))
        return false;
    auto previous = std::find_if(pending.begin(), pending.end(), [train](const Command& c){ return c.train == train; });
    if (previous == pending.end())
        pending.push_back({train, block, sequence});
    else if (previous->block != block)
        *previous = {train, block, sequence};
    else return true;
    journal.push_back({tick, 0, train, block, sequence});
    return true;
}

bool StationSimulation::SetSwitch(int index, int block)
{
    if (result != Outcome::Running || index < 0 || index >= static_cast<int>(switches.size())) return false;
    const auto& branches = station.switches[index].branches;
    if (std::find(branches.begin(), branches.end(), block) == branches.end()) return false;
    auto& state = switches[index];
    journal.push_back({tick, 1, index, block, 0});
    if (state.owner != NoIndex)
        state.deferred = block == state.selected ? NoIndex : block;
    else if (state.selected != block)
    {
        state.selected = block;
        events.push_back({EventKind::SwitchChanged, NoIndex, block});
    }
    return true;
}

void StationSimulation::Release(int train, int block)
{
    blocks[block] = {};
    events.push_back({EventKind::Release, train, block});
    for (auto& sw : switches)
    {
        if (sw.owner != train || sw.lockedBlock != block) continue;
        sw.owner = sw.lockedBlock = NoIndex;
        if (sw.deferred == NoIndex) continue;
        sw.selected = sw.deferred;
        sw.deferred = NoIndex;
        events.push_back({EventKind::SwitchChanged, NoIndex, sw.selected});
    }
}

bool StationSimulation::TryReserve(const Command& command)
{
    auto& block = blocks[command.block];
    auto& train = trains[command.train];
    int controlling = NoIndex;
    for (int i = 0; i < static_cast<int>(switches.size()); ++i)
    {
        const auto& sw = station.switches[i];
        if (sw.node == train.heading && std::find(sw.branches.begin(), sw.branches.end(), command.block) != sw.branches.end())
            controlling = i;
    }
    if (block.phase != Phase::Free || (controlling != NoIndex && switches[controlling].owner != NoIndex && switches[controlling].owner != command.train))
    {
        if (train.waitingBlock != command.block)
            events.push_back({EventKind::Conflict, command.train, command.block});
        train.waitingBlock = command.block;
        return false;
    }
    if (controlling != NoIndex)
    {
        auto& sw = switches[controlling];
        if (sw.selected != command.block) events.push_back({EventKind::SwitchChanged, command.train, command.block});
        sw.selected = sw.lockedBlock = command.block;
        sw.owner = command.train;
    }
    block = {Phase::Reserved, command.train};
    train.reservation = command.block;
    train.grantedAt = tick;
    train.waitingBlock = NoIndex;
    events.push_back({EventKind::Reserved, command.train, command.block});
    return true;
}

void StationSimulation::Advance(int i)
{
    auto& train = trains[i];
    if (train.position == NoIndex || tick < train.readyAt)
        return;
    const int old = train.position;
    const auto& trip = station.trips[i];
    if (trip.returnTarget != NoIndex && !train.turned && train.heading == train.target)
    {
        train.turned = true;
        train.target = trip.returnTarget;
        train.dwellUntil = tick + trip.dwell;
        const auto& edge = station.blocks[old];
        train.heading = edge.a == train.heading ? edge.b : edge.a;
        train.readyAt = train.dwellUntil + edge.time;
        events.push_back({EventKind::Dwell, i, old});
        return;
    }
    const ArrivalRuleBase& rule = trip.returnTarget == NoIndex ? static_cast<const ArrivalRuleBase&>(arrival) : static_cast<const ArrivalRuleBase&>(turnback);
    if (rule.ShouldDeliver(trip, train, tick))
    {
        Release(i, old);
        train.position = NoIndex;
        train.deliveredAt = tick;
        events.push_back({EventKind::Goal, i, old});
        return;
    }
    if (train.reservation == NoIndex || tick <= train.grantedAt)
        return;
    const int next = train.reservation;
    const auto& edge = station.blocks[next];
    blocks[next] = {Phase::Occupied, i};
    Release(i, old);
    train.heading = edge.a == train.heading ? edge.b : edge.a;
    train.position = next;
    train.readyAt = tick + edge.time;
    train.reservation = NoIndex;
    events.push_back({EventKind::Enter, i, next});
}

void StationSimulation::Step()
{
    if (result != Outcome::Running)
        return;
    ++tick;
    events.clear();
    SpawnDue();
    std::sort(pending.begin(), pending.end(), [this](const Command& a, const Command& b)
    {
        return std::tie(a.sequence, station.trips[a.train].id) < std::tie(b.sequence, station.trips[b.train].id);
    });
    std::vector<Command> waiting;
    for (const auto& command : pending)
        if (!TryReserve(command))
            waiting.push_back(command);
    pending.swap(waiting);
    for (int i = 0; i < static_cast<int>(trains.size()); ++i)
        Advance(i);
    if (std::all_of(trains.begin(), trains.end(), [](const TrainState& t){ return t.deliveredAt != NoIndex; }))
        result = Outcome::Delivered;
    else if (tick >= station.timeLimit)
        result = Outcome::TimedOut;
}

std::uint64_t StationSimulation::NextOrderNumber() const
{
    std::uint64_t highest = 0;
    for (const auto& input : journal)
        if (input.type == 0) highest = std::max(highest, input.sequence + 1);
    return highest;
}

int StationSimulation::WaitingPoint(int train) const
{
    if (train<0 || train>=static_cast<int>(trains.size())) return NoIndex;
    const auto& state=trains[train];
    if (state.waitingBlock==NoIndex || blocks[state.waitingBlock].phase!=Phase::Free) return NoIndex;
    for (int i=0;i<static_cast<int>(switches.size());++i)
    {
        const auto& point=station.switches[i];
        if (switches[i].owner>=0 && switches[i].owner!=train && point.node==state.heading &&
            std::find(point.branches.begin(),point.branches.end(),state.waitingBlock)!=point.branches.end()) return i;
    }
    return NoIndex;
}

int StationSimulation::TotalDelay() const
{
    int total = 0;
    for (int i = 0; i < static_cast<int>(trains.size()); ++i)
    {
        const int end = trains[i].deliveredAt == NoIndex ? tick : trains[i].deliveredAt;
        total += std::max(0, end - station.trips[i].dueTick);
    }
    return total;
}
}
