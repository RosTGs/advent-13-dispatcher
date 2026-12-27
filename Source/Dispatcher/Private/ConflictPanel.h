#pragma once
#include "StationSimulation.h"

namespace Dispatcher
{
// Derived from the current dispatch state. Restoring a shift redraws the same panel.
enum class ConflictStage { Hidden, Choose, Preview, Queued, Reserved, Occupied };
struct ConflictPanel
{
    ConflictStage stage = ConflictStage::Hidden;
    int leader = NoIndex;
    bool CanSelect() const { return stage == ConflictStage::Choose || stage == ConflictStage::Preview; }
};

inline bool NeedsExit(const StationSimulation& sim, int block)
{
    const auto& track = sim.Blocks()[block];
    if (sim.Result() != Outcome::Running || track.phase != Phase::Occupied || track.owner == NoIndex) return false;
    const auto& train = sim.Trains()[track.owner];
    return train.heading != train.target && train.reservation == NoIndex && sim.PendingBlock(track.owner) == NoIndex;
}

inline ConflictPanel DescribeConflict(const StationSimulation& sim, int picked = NoIndex,
                                      int planned = NoIndex, bool preview = false)
{
    const auto& pair = sim.Definition().opening;
    if (pair.block == NoIndex || sim.Result() != Outcome::Running) return {};
    if (sim.CanChooseOrder())
    {
        if (preview && (picked == pair.trains[0] || picked == pair.trains[1]))
            return {ConflictStage::Preview, picked};
        if (picked == NoIndex && planned == NoIndex) return {ConflictStage::Choose, NoIndex};
        return {};
    }
    if (planned >= 0) return {};
    const int a = pair.trains[0], b = pair.trains[1];
    if (sim.TickNumber() == 0 && sim.PendingBlock(a) == pair.block && sim.PendingBlock(b) == pair.block)
        return {ConflictStage::Queued, sim.QueuePlace(a) < sim.QueuePlace(b) ? a : b};
    const auto& track = sim.Blocks()[pair.block];
    if (track.owner != a && track.owner != b) return {};
    const int waiting = track.owner == a ? b : a;
    if (sim.Trains()[waiting].waitingBlock != pair.block) return {};
    return {track.phase == Phase::Reserved ? ConflictStage::Reserved : ConflictStage::Occupied, track.owner};
}
}
