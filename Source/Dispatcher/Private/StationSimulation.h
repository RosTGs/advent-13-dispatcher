#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Dispatcher
{
inline constexpr int NoIndex = -1;
struct NodeDef { std::string id; float x, y; std::string label{}; };
struct BlockDef { std::string id; int a, b, time; std::string label{}; };
struct TripDef { std::string id, title; int spawnTick, startBlock, startNode, target, dueTick; int returnTarget = NoIndex, dwell = 0; };
struct SignalDef { std::string id; int node, block; };
struct SwitchDef { int node; std::vector<int> branches; };
struct SwitchState { int selected, deferred = NoIndex, owner = NoIndex, lockedBlock = NoIndex; };
struct OpeningChoice
{
    int block = NoIndex;
    int trains[2] = {NoIndex, NoIndex};
};
struct StationDef
{
    std::string id, title, brief, artKey;
    int revision = 0, timeLimit = 0;
    double tickSeconds = 1;
    std::vector<SignalDef> signals;
    std::vector<SwitchDef> switches;
    std::vector<NodeDef> nodes;
    std::vector<BlockDef> blocks;
    std::vector<TripDef> trips;
    OpeningChoice opening;
};

bool LoadCatalog(const std::string& json, std::vector<StationDef>& catalog, std::string& error);

enum class Phase { Free, Reserved, Occupied };
enum class Outcome { Running, Delivered, TimedOut };
enum class EventKind { Spawn, Reserved, Conflict, Enter, Release, Goal, Dwell, SwitchChanged };
struct BlockState { Phase phase = Phase::Free; int owner = NoIndex; };
struct TrainState
{
    int position = NoIndex, heading = NoIndex, readyAt = 0;
    int reservation = NoIndex, grantedAt = 0, deliveredAt = NoIndex;
    int waitingBlock = NoIndex, target = NoIndex, dwellUntil = NoIndex;
    bool turned = false;
};
struct Event { EventKind kind; int train, block; };
struct Command { int train, block; std::uint64_t sequence; };

class ArrivalRuleBase
{
public:
    virtual ~ArrivalRuleBase() = default;
    virtual bool ShouldDeliver(const TripDef& trip, const TrainState& train, int tick) const = 0;
};
class ExitArrivalRule final : public ArrivalRuleBase
{
public:
    bool ShouldDeliver(const TripDef& trip, const TrainState& train, int tick) const override;
};

class TurnbackRule final : public ArrivalRuleBase
{
public:
    bool ShouldDeliver(const TripDef& trip, const TrainState& train, int tick) const override;
};

class StationSimulation
{
public:
    explicit StationSimulation(StationDef definition);
    const StationDef& Definition() const { return station; }
    const std::vector<BlockState>& Blocks() const { return blocks; }
    const std::vector<TrainState>& Trains() const { return trains; }
    const std::vector<Event>& Events() const { return events; }
    int TickNumber() const { return tick; }
    Outcome Result() const { return result; }
    int TotalDelay() const;
    int WaitingPoint(int train) const;
    int PendingBlock(int train) const;
    int QueuePlace(int train) const;
    bool CanChooseOrder() const;
    bool QueueOpening(int firstTrain);
    bool CanPlan(int train, int block) const;
    bool QueueCommand(int train, int block, std::uint64_t sequence);
    bool SetSwitch(int index, int block);
    const std::vector<SwitchState>& Switches() const { return switches; }
    std::string Save() const;
    bool Restore(const std::string& data);
    std::uint64_t NextOrderNumber() const;
    void Step();

private:
    void Release(int train, int block);
    void SpawnDue();
    bool TryReserve(const Command& command);
    void Advance(int train);
    StationDef station;
    std::vector<BlockState> blocks;
    std::vector<TrainState> trains;
    std::vector<Command> pending;
    std::vector<Event> events;
    ExitArrivalRule arrival;
    TurnbackRule turnback;
    struct Input { int tick, type, subject, block; std::uint64_t sequence; };
    std::vector<Input> journal;
    std::vector<SwitchState> switches;
    int tick = 0;
    Outcome result = Outcome::Running;
};
}
