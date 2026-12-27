#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "StationSimulation.h"
#include "DispatcherGameMode.generated.h"

class UTexture2D;
class USoundBase;

UCLASS(Abstract)
class AStationBase : public AGameModeBase
{
    GENERATED_BODY()
public:
    AStationBase();
    virtual void StartPlay() override;
    void RestartStation();
    void ToggleClock();
    void SingleStep();
    bool IsClockPaused() const { return bClockPaused; }
    const Dispatcher::StationSimulation* State() const { return Simulation.Get(); }
    bool ConfirmRoute(int32 Train, int32 Block);
    bool ConfirmOpening(int32 FirstTrain);
    bool SelectStation(int32 Index);
    void OpenCatalog();
    bool SaveSession();
    bool ContinueSession();
    bool CycleSwitch(int32 Index);
    void SetMenu(bool Open);
    bool InMenu() const { return bMenu; }
    bool InCatalog() const { return bCatalog; }
    bool HasResume() const { return SavedIndex != INDEX_NONE; }
    const std::vector<Dispatcher::StationDef>& Stations() const { return Catalog; }
    TMap<FString,int32> Best;
    int32 ActiveIndex = INDEX_NONE;
    FString LoadError, SaveNotice;
    UTexture2D* Portrait(const std::string& Key) const;
    double StepFraction() const;
    double LastStepTime = 0;
    void Cue(Dispatcher::EventKind Kind);
private:
    UPROPERTY() TMap<FString,TObjectPtr<UTexture2D>> Portraits;
    UPROPERTY() TMap<FString,TObjectPtr<USoundBase>> Cues;
    void ReadSlots();
    std::vector<Dispatcher::StationDef> Catalog;
    int32 SavedIndex = INDEX_NONE, LastSlot = 1;
    int64 Generation = 0;
    FString SavedSnapshot;
    bool bCatalog = true, bMenu = false, bResumeClock = false;
    void StepStation();
    TUniquePtr<Dispatcher::StationSimulation> Simulation;
    FTimerHandle Clock;

    bool bClockPaused = true;
};

UCLASS()
class ADispatcherGameMode final : public AStationBase
{
    GENERATED_BODY()
public:
    ADispatcherGameMode();
};
