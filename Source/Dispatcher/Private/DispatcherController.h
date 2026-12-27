#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DispatcherController.generated.h"

class AStationBase;
class SWidget;
class UInputMappingContext;

UCLASS()
class ADispatcherController final : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void ReceivedPlayer() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupInputComponent() override;
    AStationBase* Station() const;
    void PickTrain(int32 Index);
    void PickBlock(int32 Index);
    void PreviewOpening(int32 Choice);
    void Confirm();
    void PauseClock();
    void Restart();
    void Menu();
    void ClearSelection();
    int32 CatalogPage = 0;
    int32 SelectedTrain = INDEX_NONE;
    int32 SelectedBlock = INDEX_NONE;
    bool bOpeningPreview = false;
    FString Notice;
private:
    void AttachDesk();
    UPROPERTY() TObjectPtr<UInputMappingContext> Controls;
    TSharedPtr<SWidget> Panel;
};
