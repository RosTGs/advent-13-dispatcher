#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraphSchema_K2.h"
#include "Engine/DataTable.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet2/StructureEditorUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"
#include "UserDefinedStructure/UserDefinedStructEditorData.h"

namespace
{
const FString DefinitionFolder = TEXT("/Game/Dispatcher/Definitions/");

FEdGraphPinType Column(FName Category, UObject* Type = nullptr, bool Array = false)
{
    FEdGraphPinType Pin;
    Pin.PinCategory = Category;
    Pin.PinSubCategoryObject = Type;
    if (Category == UEdGraphSchema_K2::PC_Real) Pin.PinSubCategory = UEdGraphSchema_K2::PC_Double;
    Pin.ContainerType = Array ? EPinContainerType::Array : EPinContainerType::None;
    return Pin;
}

bool WriteDefinition(UObject* Object)
{
    const auto Path = FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    Object->MarkPackageDirty();
    return UPackage::SavePackage(Object->GetOutermost(), Object, *Path, Args);
}

struct ColumnDef { const TCHAR* Name; FEdGraphPinType Type; };

UUserDefinedStruct* MakeDefinition(const TCHAR* Name, std::initializer_list<ColumnDef> Columns)
{
    const FString Pkg = DefinitionFolder + Name;
    if (auto* Existing = LoadObject<UUserDefinedStruct>(nullptr, *(Pkg + TEXT(".") + Name),
                                                        nullptr, LOAD_NoWarn | LOAD_Quiet))
        return Existing;
    auto* Struct = FStructureEditorUtils::CreateUserDefinedStruct(CreatePackage(*Pkg), Name, RF_Public | RF_Standalone);
    if (!Struct) return nullptr;
    bool First = true;
    for (const auto& Field : Columns)
    {
        if (!First && !FStructureEditorUtils::AddVariable(Struct, Field.Type)) return nullptr;
        const FGuid Id = FStructureEditorUtils::GetVarDesc(Struct).Last().VarGuid;
        if (First && !FStructureEditorUtils::ChangeVariableType(Struct, Id, Field.Type)) return nullptr;
        if (!FStructureEditorUtils::RenameVariable(Struct,Id,Field.Name)) return nullptr;
        First = false;
    }
    FStructureEditorUtils::CompileStructure(Struct);
    if (Struct->Status != UDSS_UpToDate) return nullptr;
    FAssetRegistryModule::AssetCreated(Struct);
    return WriteDefinition(Struct) ? Struct : nullptr;
}

void BuildStationTable()
{
    const auto S=Column(UEdGraphSchema_K2::PC_String);
    const auto I=Column(UEdGraphSchema_K2::PC_Int);
    const auto R=Column(UEdGraphSchema_K2::PC_Real);
    auto* Node=MakeDefinition(TEXT("S_Node"),{{TEXT("id"),S},{TEXT("label"),S},{TEXT("x"),R},{TEXT("y"),R},{TEXT("kind"),S}});
    auto* Block=MakeDefinition(TEXT("S_Block"),{{TEXT("id"),S},{TEXT("label"),S},{TEXT("a"),S},{TEXT("b"),S},{TEXT("time"),I}});
    auto* Switch=MakeDefinition(TEXT("S_Switch"),{{TEXT("node"),S},{TEXT("branches"),Column(UEdGraphSchema_K2::PC_String,nullptr,true)}});
    auto* Signal=MakeDefinition(TEXT("S_Signal"),{{TEXT("id"),S},{TEXT("entry"),S},{TEXT("block"),S}});
    auto* Trip=MakeDefinition(TEXT("S_Trip"),{{TEXT("id"),S},{TEXT("title"),S},{TEXT("spawnTick"),I},{TEXT("start"),S},
        {TEXT("target"),S},{TEXT("dueTick"),I},{TEXT("rule"),S},{TEXT("returnTarget"),S},{TEXT("dwell"),I}});
    if (!Node || !Block || !Switch || !Signal || !Trip) { UE_LOG(LogTemp, Error, TEXT("Dispatcher: station field schema")); return; }
    auto List=[](UUserDefinedStruct* Type){return Column(UEdGraphSchema_K2::PC_Struct,Type,true);};
    auto* Station=MakeDefinition(TEXT("S_StationDef"),{{TEXT("stationId"),S},{TEXT("revision"),I},{TEXT("title"),S},{TEXT("artKey"),S},
        {TEXT("brief"),S},{TEXT("tickSeconds"),R},{TEXT("timeLimit"),I},{TEXT("nodes"),List(Node)},{TEXT("blocks"),List(Block)},
        {TEXT("switches"),List(Switch)},{TEXT("signals"),List(Signal)},{TEXT("trips"),List(Trip)}});
    if (!Station) { UE_LOG(LogTemp, Error, TEXT("Dispatcher: station schema")); return; }
    const FString Name = TEXT("DT_Stations");
    const FString Pkg = DefinitionFolder + Name;
    auto* Table=LoadObject<UDataTable>(nullptr,*(Pkg+TEXT(".")+Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
    if (!Table)
    {
        Table=NewObject<UDataTable>(CreatePackage(*Pkg),*Name,RF_Public|RF_Standalone);
        FAssetRegistryModule::AssetCreated(Table);
    }
    Table->RowStruct=Station;
    Table->bIgnoreMissingFields=true;
    FString Json;
    if (!FFileHelper::LoadFileToString(Json,*(FPaths::ProjectContentDir()/TEXT("StationData/Stations.json"))))
    { UE_LOG(LogTemp,Error,TEXT("Dispatcher: stations source")); return; }
    const auto Issues=Table->CreateTableFromJSONString(Json);
    if (Issues.Num())
    {
        for (const auto& Issue : Issues) UE_LOG(LogTemp,Error,TEXT("Dispatcher data: %s"),*Issue);
        return;
    }
    if (!WriteDefinition(Table)) UE_LOG(LogTemp,Error,TEXT("Dispatcher: table save"));
}

FAutoConsoleCommand MakeTableCommand(TEXT("Dispatcher.BuildStationTable"), TEXT("Import day 13 station data into Blueprint struct assets"),
                                      FConsoleCommandDelegate::CreateStatic(&BuildStationTable));
}
#endif
