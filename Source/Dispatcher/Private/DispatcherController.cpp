#include "DispatcherController.h"
#include "DispatcherGameMode.h"
#include "StationPanel.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"

void ADispatcherController::SetupInputComponent()
{
    Super::SetupInputComponent();
    auto* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!Input) return;
    Controls = NewObject<UInputMappingContext>(this, TEXT("IMC_Dispatcher"));
    auto Bind = [this, Input](FName Name, FKey Key, void (ADispatcherController::*Handler)())
    {
        auto* Action = NewObject<UInputAction>(Controls, Name);
        Controls->MapKey(Action, Key);
        Input->BindAction(Action, ETriggerEvent::Started, this, Handler);
    };
    Bind(TEXT("IA_Menu"), EKeys::Escape, &ADispatcherController::Menu);
    Bind(TEXT("IA_ConfirmRoute"), EKeys::Enter, &ADispatcherController::Confirm);
    Bind(TEXT("IA_PauseClock"), EKeys::SpaceBar, &ADispatcherController::PauseClock);
}

void ADispatcherController::ReceivedPlayer()
{
    Super::ReceivedPlayer();
    if (HasActorBegunPlay()) AttachDesk();
}

void ADispatcherController::BeginPlay()
{
    Super::BeginPlay();
    AttachDesk();
}

void ADispatcherController::AttachDesk()
{
    if (!GetLocalPlayer() || !Controls || Panel.IsValid()) return;
    if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        if (Controls) Subsystem->AddMappingContext(Controls, 0);
    bShowMouseCursor = true;
    SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    if (auto* Viewport = GetWorld()->GetGameViewport())
    {
        Panel = SNew(SStationPanel).Controller(this);
        Viewport->AddViewportWidgetContent(Panel.ToSharedRef(), 10);
    }
}

void ADispatcherController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        if (Controls) Subsystem->RemoveMappingContext(Controls);
    if (Panel.IsValid() && GetWorld() && GetWorld()->GetGameViewport())
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Panel.ToSharedRef());
    Panel.Reset();
    Super::EndPlay(Reason);
}

AStationBase* ADispatcherController::Station() const
{
    return GetWorld() ? GetWorld()->GetAuthGameMode<AStationBase>() : nullptr;
}

void ADispatcherController::PickTrain(int32 Index)
{
    bOpeningPreview = false;
    SelectedTrain = Index;
    SelectedBlock = INDEX_NONE;
    Notice = TEXT("Выберите следующий участок схемы.");
}

void ADispatcherController::PickBlock(int32 Index)
{
    bOpeningPreview = false;
    auto* Mode = Station();
    if (Mode && Mode->State() && Mode->State()->CanPlan(SelectedTrain, Index))
    {
        SelectedBlock = Index;
        const auto& Sim = *Mode->State();
        const int Holder = Sim.Blocks()[Index].owner;
        const auto& Def = Sim.Definition();
        Notice = FString(UTF8_TO_TCHAR(Def.trips[SelectedTrain].title.c_str())) +
            TEXT(" → ") + UTF8_TO_TCHAR(Def.blocks[Index].label.c_str());
        if (Holder >= 0)
            Notice += FString(TEXT(" · занимает ")) + UTF8_TO_TCHAR(Def.trips[Holder].title.c_str());
        Notice += TEXT(" · Enter — подать заявку");
    }
    else
    {
        SelectedBlock = INDEX_NONE;
        Notice = TEXT("Выберите состав и смежный участок впереди.");
    }
}

void ADispatcherController::PreviewOpening(int32 Choice)
{
    auto* Mode = Station();
    const auto* Sim = Mode ? Mode->State() : nullptr;
    if (!Sim || !Sim->CanChooseOrder() || Choice < 0 || Choice > 1) return;
    if (!Mode->IsClockPaused()) Mode->ToggleClock();
    const auto& Def = Sim->Definition();
    const auto& Pair = Def.opening;
    SelectedTrain = Pair.trains[Choice];
    SelectedBlock = Pair.block;
    bOpeningPreview = true;
    Notice = FString(UTF8_TO_TCHAR(Def.trips[SelectedTrain].title.c_str())) + TEXT(" → ") +
        UTF8_TO_TCHAR(Def.trips[Pair.trains[1 - Choice]].title.c_str()) + TEXT(" · Enter — обе заявки");
}

void ADispatcherController::Confirm()
{
    auto* Mode = Station();
    if (!Mode || Mode->InMenu()) return;
    if (bOpeningPreview)
    {
        if (!Mode->ConfirmOpening(SelectedTrain)) return;
        Notice = TEXT("Очередь принята. Space — запустить часы или «Такт +1» для первого резерва.");
    }
    else if (Mode->ConfirmRoute(SelectedTrain, SelectedBlock))
        Notice = TEXT("Заявка в очереди. Решение на следующем такте.");
    else return;
    SelectedBlock = INDEX_NONE;
    bOpeningPreview = false;
}

void ADispatcherController::PauseClock()
{
    if (bOpeningPreview) ClearSelection();
    if (Station()) Station()->ToggleClock();
}

void ADispatcherController::Restart()
{
    if (Station()) Station()->RestartStation();
    ClearSelection();
}

void ADispatcherController::ClearSelection()
{
    bOpeningPreview = false;
    SelectedBlock = SelectedTrain = INDEX_NONE;
    Notice.Empty();
}

void ADispatcherController::Menu()
{
    if (auto* Mode=Station()) Mode->SetMenu(!Mode->InMenu());
}
