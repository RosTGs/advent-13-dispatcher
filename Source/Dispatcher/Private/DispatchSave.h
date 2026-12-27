#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "DispatchSave.generated.h"

UCLASS()
class UDispatchSave final : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 DayId = 13;
    UPROPERTY() int32 SchemaVersion = 1;
    UPROPERTY() int64 Generation = 0;
    UPROPERTY() FString StationId;
    UPROPERTY() FString Snapshot;
    UPROPERTY() TMap<FString, int32> BestByStation;
};
