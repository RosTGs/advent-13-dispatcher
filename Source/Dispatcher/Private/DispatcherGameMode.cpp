#include "DispatcherGameMode.h"
#include "DispatcherController.h"
#include "DispatchSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include <algorithm>
#include "Engine/Texture2D.h"
#include "Sound/SoundBase.h"

AStationBase::AStationBase()
{
    DefaultPawnClass = nullptr;
    HUDClass = nullptr;
}

ADispatcherGameMode::ADispatcherGameMode()
{
    PlayerControllerClass = ADispatcherController::StaticClass();
}

void AStationBase::StartPlay()
{
    FString Json;
    const FString Path = FPaths::ProjectContentDir() / TEXT("StationData/Stations.json");

    std::string Error;
    if (!FFileHelper::LoadFileToString(Json, *Path) || !Dispatcher::LoadCatalog(TCHAR_TO_UTF8(*Json), Catalog, Error))
    {
        LoadError = FString::Printf(TEXT("Проверьте таблицу %s (%s)"), *Path, UTF8_TO_TCHAR(Error.c_str()));
        UE_LOG(LogTemp, Error, TEXT("%s"), *LoadError);
        Super::StartPlay();
        return;
    }
    for (const auto& def : Catalog)
    {
        const FString Key=UTF8_TO_TCHAR(def.artKey.c_str());
        if (!Portraits.Contains(Key) && !Key.Contains(TEXT("/")) && !Key.Contains(TEXT("\\")))
        {
            const FString AssetPath = FString::Printf(TEXT("/Game/Dispatcher/Portraits/%s.%s"), *Key, *Key);
            Portraits.Add(Key, LoadObject<UTexture2D>(nullptr, *AssetPath));
        }
    }
    for (const TCHAR* Key : {TEXT("Lever"),TEXT("Ticket"),TEXT("WheelSoft"),TEXT("Arrival"),TEXT("Tap")})
        Cues.Add(Key,LoadObject<USoundBase>(nullptr,*FString::Printf(TEXT("/Game/Dispatcher/Audio/%s.%s"),Key,Key)));
    ReadSlots();
    Super::StartPlay();
}

bool AStationBase::SelectStation(int32 Index)
{
    if (Index<0 || Index>=static_cast<int32>(Catalog.size())) return false;
    GetWorldTimerManager().ClearTimer(Clock);
    ActiveIndex=Index; bCatalog=false; bMenu=false; bClockPaused=true;
    LoadError.Empty();
    Simulation = MakeUnique<Dispatcher::StationSimulation>(Catalog[Index]);
    GetWorldTimerManager().SetTimer(Clock, this, &AStationBase::StepStation, Simulation->Definition().tickSeconds, true);
    GetWorldTimerManager().PauseTimer(Clock);
    return true;
}

void AStationBase::RestartStation()
{
    SelectStation(ActiveIndex);
}

void AStationBase::OpenCatalog()
{
    GetWorldTimerManager().ClearTimer(Clock);
    Simulation.Reset();
    bMenu=false;
    bCatalog=true;
    bClockPaused=true;
}

void AStationBase::SetMenu(bool Open)
{
    if (!Simulation || bMenu==Open) return;
    if (Open)
    {
        bResumeClock = !bClockPaused;
        if (bResumeClock) ToggleClock();
        bMenu=true;
    }
    else
    {
        bMenu=false;
        if (bResumeClock) ToggleClock();
    }
}

bool AStationBase::CycleSwitch(int32 Index)
{
    if (!Simulation || bMenu || Index<0 || Index>=static_cast<int32>(Simulation->Switches().size())) return false;
    const auto& sw=Simulation->Switches()[Index];
    const auto& branches=Simulation->Definition().switches[Index].branches;
    const int current=sw.deferred<0 ? sw.selected : sw.deferred;
    const auto found=std::find(branches.begin(),branches.end(),current);
    bool changed=Simulation->SetSwitch(Index,branches[(found-branches.begin()+1)%branches.size()]);
    if (changed && sw.deferred<0) Cue(Dispatcher::EventKind::SwitchChanged);
    return changed;
}

void AStationBase::StepStation()
{
    Simulation->Step();
    LastStepTime=FPlatformTime::Seconds();
    for (const auto& event : Simulation->Events()) Cue(event.kind);
    if (Simulation->Result() != Dispatcher::Outcome::Running)
    {
        GetWorldTimerManager().PauseTimer(Clock);
        bClockPaused = true;
        if (Simulation->Result()==Dispatcher::Outcome::Delivered)
        {
            const FString Key=UTF8_TO_TCHAR(Simulation->Definition().id.c_str());
            const int Delay=Simulation->TotalDelay();
            if (!Best.Contains(Key) || Delay<Best[Key]) Best.Add(Key,Delay);
            SaveSession();
        }
    }
}

void AStationBase::SingleStep()
{
    if (Simulation && bClockPaused && !bMenu && Simulation->Result()==Dispatcher::Outcome::Running)
        StepStation();
}

void AStationBase::ToggleClock()
{
    if (!Simulation || bMenu || Simulation->Result() != Dispatcher::Outcome::Running) return;
    bClockPaused = !bClockPaused;
    if (bClockPaused) GetWorldTimerManager().PauseTimer(Clock);
    else GetWorldTimerManager().UnPauseTimer(Clock);
}

bool AStationBase::ConfirmRoute(int32 Train, int32 Block)
{
    return Simulation && !bMenu && Simulation->QueueCommand(Train, Block, Simulation->NextOrderNumber());
}

bool AStationBase::ConfirmOpening(int32 FirstTrain)
{
    return Simulation && !bMenu && Simulation->QueueOpening(FirstTrain);
}

namespace
{
FString SlotName(int Index) { return Index == 0 ? TEXT("Advent13_CPP_A") : TEXT("Advent13_CPP_B"); }
}

void AStationBase::ReadSlots()
{
    bool damaged=false;
    for (int slot=0;slot<2;++slot)
    {
        if (!UGameplayStatics::DoesSaveGameExist(SlotName(slot),0)) continue;
        auto* save=Cast<UDispatchSave>(UGameplayStatics::LoadGameFromSlot(SlotName(slot),0));
        if (!save || save->SchemaVersion!=1 || save->DayId!=13 || save->Generation<1) { damaged=true; continue; }
        int index=INDEX_NONE;
        for (int i=0;i<static_cast<int>(Catalog.size());++i)
            if (save->StationId==UTF8_TO_TCHAR(Catalog[i].id.c_str())) index=i;
        if (index==INDEX_NONE || !Dispatcher::StationSimulation(Catalog[index]).Restore(TCHAR_TO_UTF8(*save->Snapshot)))
        { damaged=true; continue; }
        bool valid=true;
        for (const auto& item : save->BestByStation)
        {
            bool matched=false;
            for (const auto& def : Catalog)
                if (item.Key==UTF8_TO_TCHAR(def.id.c_str()) && item.Value>=0 && item.Value<=def.timeLimit*static_cast<int>(def.trips.size())) matched=true;
            valid &= matched;
        }
        if (!valid) { damaged=true; continue; }
        if (save->Generation<=Generation) continue;
        Generation=save->Generation; SavedIndex=index; LastSlot=slot;
        SavedSnapshot=save->Snapshot; Best=save->BestByStation;
    }
    if (damaged) SaveNotice=HasResume() ? TEXT("Доступна проверенная резервная копия.") : TEXT("Откройте станцию для новой смены.");
}

bool AStationBase::SaveSession()
{
    if (!Simulation) return false;
    auto* save=NewObject<UDispatchSave>();
    save->Generation=Generation+1;
    save->StationId=UTF8_TO_TCHAR(Simulation->Definition().id.c_str());
    save->Snapshot=UTF8_TO_TCHAR(Simulation->Save().c_str());
    save->BestByStation=Best;
    const int slot=1-LastSlot;
    if (!UGameplayStatics::SaveGameToSlot(save,SlotName(slot),0))
    { SaveNotice=TEXT("Запись требует повтора. Смена открыта."); return false; }
    LastSlot=slot; Generation=save->Generation; SavedIndex=ActiveIndex; SavedSnapshot=save->Snapshot;
    SaveNotice=TEXT("Смена сохранена."); return true;
}

bool AStationBase::ContinueSession()
{
    if (!HasResume() || !SelectStation(SavedIndex)) return false;
    if (Simulation->Restore(TCHAR_TO_UTF8(*SavedSnapshot))) return true;
    OpenCatalog();
    SaveNotice=TEXT("Выберите станцию для новой смены.");
    return false;
}

UTexture2D* AStationBase::Portrait(const std::string& Key) const
{
    const auto* found=Portraits.Find(UTF8_TO_TCHAR(Key.c_str()));
    return found ? found->Get() : nullptr;
}

double AStationBase::StepFraction() const
{
    if (!Simulation || Simulation->Result()!=Dispatcher::Outcome::Running) return 0;
    return FMath::Clamp(GetWorldTimerManager().GetTimerElapsed(Clock)/Simulation->Definition().tickSeconds,0.,1.);
}

void AStationBase::Cue(Dispatcher::EventKind Kind)
{
    using E=Dispatcher::EventKind;
    const TCHAR* name=nullptr;
    switch (Kind)
    {
    case E::Reserved: name=TEXT("Ticket"); break;
    case E::Enter: name=TEXT("WheelSoft"); break;
    case E::Goal: name=TEXT("Arrival"); break;
    case E::Conflict: name=TEXT("Tap"); break;
    case E::SwitchChanged: name=TEXT("Lever"); break;
    default: return;
    }
    if (auto* sound=Cues.Find(name); sound && sound->Get()) UGameplayStatics::PlaySound2D(this,sound->Get(),0.65f);
}
