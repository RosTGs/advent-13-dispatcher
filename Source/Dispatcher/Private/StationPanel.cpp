#include "StationPanel.h"
#include "ConflictPanel.h"
#include "Engine/Texture2D.h"
#include "DispatcherController.h"
#include "DispatcherGameMode.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SLeafWidget.h"

namespace
{
using namespace Dispatcher;
const FLinearColor Paper(.871367f,.938686f,.938686f);
const FLinearColor Muted(.417885f,.590619f,.623960f);
const FLinearColor Mint(.181164f,.887923f,.571125f);
const FLinearColor Amber(1.f,.617207f,.191202f);
const FLinearColor Shared(.174647f,.760525f,.973445f);
const FLinearColor Card(.028426f,.061246f,.080220f);
const FLinearColor Selected(.045186f,.158961f,.141263f);
const FLinearColor Surface(.019382f,.049707f,.068478f);
const FLinearColor Rim(.095307f,.177888f,.219526f);
const FLinearColor Busy(.144128f,.076185f,.023153f);
FString Display(const std::string& Text) { return UTF8_TO_TCHAR(Text.c_str()); }
FVector2f NodePoint(const NodeDef& N) { return {38 + 553 * N.x, 137 + 218 * N.y}; }

FString Goal(const StationDef& Def)
{
    const auto split = Def.brief.find(". ");
    return Display(split == std::string::npos ? Def.brief : Def.brief.substr(split + 2));
}

class SStationDesk : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SStationDesk) {}
        SLATE_ARGUMENT(ADispatcherController*, Controller)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args) { Owner = Args._Controller; SetCanTick(false); ForceVolatile(true); }
    FVector2D ComputeDesiredSize(float) const override { return {1000, 560}; }

    int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
        int32 Layer, const FWidgetStyle&, bool) const override
    {
        const auto Box = [&](float X,float Y,float W,float H,FLinearColor Color)
        {
            FSlateDrawElement::MakeBox(Out, Layer++, G.ToPaintGeometry(FVector2f(W,H), FSlateLayoutTransform(FVector2f(X,Y))),
                FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
        };
        const auto Label = [&](float X,float Y,const FString& Value,int Size,FLinearColor Color)
        {
            FSlateDrawElement::MakeText(Out,Layer++,G.ToPaintGeometry(FSlateLayoutTransform(FVector2f(X,Y))), Value,
                FCoreStyle::GetDefaultFontStyle("Regular",Size),ESlateDrawEffect::None,Color);
        };
        const auto Line = [&](FVector2f A,FVector2f B,float Width,FLinearColor Color)
        {
            FSlateDrawElement::MakeLines(Out,Layer++,G.ToPaintGeometry(),TArray<FVector2f>{A,B},
                ESlateDrawEffect::None, Color, true, Width);
        };
        const auto* Mode = Owner.IsValid() ? Owner->Station() : nullptr;
        const FLinearColor Background(.014f,.028f,.041f);
        if (Mode && Mode->InMenu() && Mode->State())
        {
            // Centre cut-out for the physical signal on the dispatch desk.
            Box(0,0,1000,155,Background); Box(0,405,1000,155,Background);
            Box(0,155,375,250,Background); Box(625,155,375,250,Background);
        }
        else Box(0,0,1000,560,Background);
        const auto* Sim = Mode ? Mode->State() : nullptr;
        const auto Portrait=[&](const std::string& key,float x,float y,float size)
        {
            if (auto* image=Mode->Portrait(key))
            {
                FSlateBrush brush;
                brush.SetResourceObject(image);
                brush.DrawAs=ESlateBrushDrawType::Image;
                FSlateDrawElement::MakeBox(Out,Layer++,G.ToPaintGeometry(FVector2f(size,size),FSlateLayoutTransform(FVector2f(x,y))),&brush);
            }
        };
        if (Mode && Mode->InCatalog() && Mode->LoadError.IsEmpty())
        {
            Label(28,17,TEXT("Диспетчер"),27,Paper);
            Label(30,66,TEXT("Выберите станцию · доставьте все составы с наименьшей задержкой"),14,Muted);
            if (Mode->HasResume()) Label(735,27,TEXT("▶  Продолжить смену"),16,Mint);
            const auto& stations=Mode->Stations();
            for (int k=0;k<4;++k)
            {
                int i=Owner->CatalogPage*4+k;
                if (i>=static_cast<int>(stations.size())) break;
                const auto& d=stations[i];
                float x=26+(k%2)*484, y=111+(k/2)*165;
                Box(x,y,464,152,{.026f,.061f,.077f});
                Portrait(d.artKey,x+8,y+8,136);
                Label(x+154,y+9,Display(d.title),17,Paper);
                int split=d.brief.find(". ")==std::string::npos ? -1 : static_cast<int>(d.brief.find(". "));
                const FString desc=Display(split<0 ? d.brief : d.brief.substr(0,split));
                Label(x+154,y+46,desc,12,d.opening.block >= 0 ? Shared : Muted);
                for (const auto& edge : d.blocks)
                {
                    const auto& a=d.nodes[edge.a]; const auto& b=d.nodes[edge.b];
                    const bool SharedTrack = d.opening.block >= 0 && &edge == &d.blocks[d.opening.block];
                    Line({x+160+136*a.x,y+76+39*a.y},{x+160+136*b.x,y+76+39*b.y},SharedTrack ? 4 : 2,SharedTrack ? Shared : Mint);
                }
                auto best=Mode->Best.Find(Display(d.id));
                if (best) Label(x+154,y+120,FString::Printf(TEXT("Лучшая задержка · %d"),*best),11,Amber);
            }
            Label(28,455,Mode->SaveNotice,13,Mint);
            Label(245,506,TEXT("Игровой замысел · Ростислав     Концепт · Лилит с ImageGen"),10,Muted);
            if (Owner->CatalogPage>0) Label(31,497,TEXT("← Назад"),14,Paper);
            if ((Owner->CatalogPage+1)*4<static_cast<int>(stations.size())) Label(830,497,TEXT("Далее →"),14,Paper);
            return Layer;
        }
        if (!Sim) { Label(30,30,Mode ? Mode->LoadError : TEXT("Открываем станцию…"),16,Paper); return Layer; }
        const auto& Def = Sim->Definition();
        if (Mode->InMenu())
        {
            Label(44,58,TEXT("Смена на паузе"),28,Paper);
            Label(46,106,Display(Def.title),16,Mint);
            Label(46,165,TEXT("Цвета схемы"),18,Paper);
            Box(46,232,26,5,Shared); Label(87,220,TEXT("Общий участок"),14,Paper);
            Box(46,278,26,5,Mint); Label(87,266,TEXT("Резерв пути"),14,Paper);
            Box(46,324,26,5,Amber); Label(87,312,TEXT("Поезд на участке"),14,Paper);
            Label(386,417,TEXT("Указатель · продолжить"),13,Mint);
            const TCHAR* options[]={TEXT("Продолжить"),TEXT("Сохранить и выйти"),TEXT("В каталог"),TEXT("Начать заново")};
            for (int i=0;i<4;++i) { Box(660,157+i*63,290,42,Card); Label(670,164+i*63,options[i],14,Mint); }
            Label(46,482,Mode->SaveNotice,13,Amber);
            return Layer;
        }
        Portrait(Def.artKey,22,9,61);
        Label(96,14,Display(Def.title),23,Paper);
        Label(98,49,Goal(Def),11,Muted);
        Label(650,23,FString::Printf(TEXT("Такт %d / %d"),Sim->TickNumber(),Def.timeLimit),15,Paper);
        Label(832,23,Mode->IsClockPaused() ? TEXT("Ⅱ  Пауза") : TEXT("▶  Ход"),15,Amber);
        const auto& Opening = Def.opening;
        const bool Choice = Sim->CanChooseOrder();
        Box(20,84,600,312,Card);
        FString Focus = TEXT("Схема участков");
        if (Opening.block >= 0)
        {
            const auto& State = Sim->Blocks()[Opening.block];
            Focus = Display(Def.blocks[Opening.block].label);
            if (State.owner >= 0)
            {
                const FString Leader = Display(Def.trips[State.owner].title);
                if (NeedsExit(*Sim,Opening.block))
                    Focus += TEXT(" · ") + Leader + TEXT(" → задайте выход");
                else
                {
                    Focus += State.phase == Phase::Reserved ? TEXT(" · резерв · ") : TEXT(" · на участке · ");
                    Focus += Leader;
                }
            }
            else Focus += Choice ? TEXT(" · общий участок") : TEXT(" · свободно");
        }
        Label(34,94,Focus,13,Opening.block >= 0 ? Shared : Muted);
        Label(420,96,TEXT("/// резерв    ▪ состав"),11,Muted);
        for (int i=0; i<static_cast<int>(Def.blocks.size()); ++i)
        {
            const auto& Edge = Def.blocks[i];
            const auto& State = Sim->Blocks()[i];
            const auto A = NodePoint(Def.nodes[Edge.a]), B = NodePoint(Def.nodes[Edge.b]);
            const bool Common = Opening.block == i;
            if (Common) Line(A,B,13,{.028f,.19f,.26f});
            const auto Rail = State.phase == Phase::Occupied ? Amber :
                State.phase == Phase::Reserved ? Mint : Common ? Shared : Muted;
            Line(A,B,Common ? 6 : 4,Rail);
            if (State.phase == Phase::Reserved)
            {
                const FVector2f Along = (B - A).GetSafeNormal();
                const FVector2f Mark = 4.f * (Along + FVector2f(-Along.Y, Along.X));
                for (int j = 1; j < 12; ++j)
                {
                    const FVector2f Center = FMath::Lerp(A, B, j / 12.f);
                    Line(Center - Mark, Center + Mark, 2, Mint);
                }
            }
            if (Owner->SelectedBlock == i)
                for (int j=0; j<16; j+=2)
                    Line(FMath::Lerp(A,B,j/16.f),FMath::Lerp(A,B,(j+1)/16.f),6,Mint);
            auto Mid = (A+B)*0.5f;
            FString Caption = Display(Edge.label);
            if (State.phase == Phase::Occupied)
            {
                const auto& train=Sim->Trains()[State.owner];
                const float progress=FMath::Clamp(static_cast<float>(1.+(Sim->TickNumber()+Mode->StepFraction()-train.readyAt)/Edge.time),0.08f,.92f);
                const auto loc=train.heading==Edge.b ? FMath::Lerp(A,B,progress) : FMath::Lerp(B,A,progress);
                Box(loc.X-12,loc.Y-7,24,14,{.014f,.028f,.041f});
                Box(loc.X-10,loc.Y-5,20,10,Amber);
                Box(loc.X-6,loc.Y-3,4,5,Card);
                Box(loc.X+2,loc.Y-3,4,5,Card);
            }
            if (FPlatformTime::Seconds()-Mode->LastStepTime<.55)
                for (const auto& event : Sim->Events())
                    if (event.block==i && event.kind==EventKind::Conflict)
                        Line(A,B,2,FLinearColor(1.f,.27f,.14f));
            Label(Mid.X-22,Mid.Y+9,Caption,10,Common ? Shared : Paper);
        }
        for (const auto& Node : Def.nodes)
        {
            auto P = NodePoint(Node);
            Box(P.X-5,P.Y-5,10,10,Paper);
            Label(FMath::Clamp(P.X-22.f,22.f,545.f),P.Y+12,Display(Node.label),10,Muted);
        }
        for (const auto& signal : Def.signals)
        {
            const auto pt=NodePoint(Def.nodes[signal.node]);
            const auto phase=Sim->Blocks()[signal.block].phase;
            Box(pt.X-7,pt.Y-7,14,14,phase==Phase::Free ? Mint : Amber);
            Box(pt.X-2,pt.Y-2,4,4,Paper);
        }
        for (int k=0;k<static_cast<int>(Def.switches.size());++k)
        {
            const auto& sw=Def.switches[k]; const auto& state=Sim->Switches()[k];
            const auto pt=NodePoint(Def.nodes[sw.node]);
            Box(pt.X-7,pt.Y-7,14,14,state.deferred>=0 ? Amber : Mint);
            FString Branch = Display(Def.blocks[state.selected].label);
            if (state.deferred >= 0) Branch += TEXT(" → ") + Display(Def.blocks[state.deferred].label);
            Label(pt.X-28,pt.Y-29,Branch,10,state.deferred>=0 ? Amber : Paper);
        }
        Label(648,86,TEXT("Отправления"),16,Paper);
        Label(842,91,FString::Printf(TEXT("Задержка %d"),Sim->TotalDelay()),12,Amber);
        for (int i=0; i<static_cast<int>(Def.trips.size()); ++i)
        {
            float Y = 120.f + i * 88.f;
            const auto& Trip = Def.trips[i];
            const auto& Train = Sim->Trains()[i];
            const bool Picked = Owner->SelectedTrain == i;
            Box(642,Y,336,80,Picked ? Selected : Card);
            Box(642,Y,4,80,Train.deliveredAt>=0 ? Mint : Train.waitingBlock>=0 ? Amber : Picked ? Shared : Muted);
            Label(655,Y+3,Display(Trip.title) + TEXT("  →  ") + Display(Def.nodes[Train.target].label),15,Paper);
            const int Delay = FMath::Max(0,(Train.deliveredAt>=0 ? Train.deliveredAt : Sim->TickNumber()) - Trip.dueTick);
            FString Due = FString::Printf(TEXT("Срок %d"),Trip.dueTick);
            if (Delay>0) Due += FString::Printf(TEXT("   +%d"),Delay);
            Label(655,Y+30,Due,11,Delay>0 ? Amber : Muted);
            const int Place = Sim->QueuePlace(i);
            if (Place) Label(833,Y+30,FString::Printf(TEXT("В очереди · %d"),Place),11,Shared);
            FString Status;
            if (Train.deliveredAt != NoIndex) Status = FString::Printf(TEXT("Прибыл · такт %d"),Train.deliveredAt);
            else if (Train.waitingBlock != NoIndex)
            {
                int Holder = Sim->Blocks()[Train.waitingBlock].owner;
                Status = TEXT("Ждёт ") + Display(Def.blocks[Train.waitingBlock].label);
                const int point=Sim->WaitingPoint(i);
                if (point>=0)
                {
                    Holder=Sim->Switches()[point].owner;
                    Status=TEXT("Стрелка ")+Display(Def.nodes[Def.switches[point].node].label);
                }
                if (Holder != NoIndex) Status += TEXT(" · ") + Display(Def.trips[Holder].title);
            }
            else if (Train.dwellUntil>Sim->TickNumber()) Status=FString::Printf(TEXT("Стоянка до такта %d"),Train.dwellUntil);
            else if (Train.reservation != NoIndex) Status = TEXT("Резерв · ") + Display(Def.blocks[Train.reservation].label);
            else if (Place) Status = TEXT("Заявка · ") + Display(Def.blocks[Sim->PendingBlock(i)].label);
            else if (Train.position != NoIndex) Status = (Sim->Result()==Outcome::TimedOut ? TEXT("Ожидает путь · ") : TEXT("На участке ")) + Display(Def.blocks[Train.position].label);
            else Status = TEXT("В очереди на вход");
            Label(655,Y+49,Status,12,Train.waitingBlock != NoIndex ? Amber : Paper);
        }
        // Figma "Диспетчер / Очерёдность", 958 × 77. All track marks are live primitives.
        const auto Strip = DescribeConflict(*Sim,Owner->SelectedTrain,Owner->SelectedBlock,Owner->bOpeningPreview);
        Box(20,405,958,77,Rim);
        Box(21,406,956,75,Surface);
        if (Strip.stage != ConflictStage::Hidden)
        {
            const bool Ask = Strip.stage == ConflictStage::Choose;
            const bool Queued = Strip.stage == ConflictStage::Queued;
            const bool Reserved = Strip.stage == ConflictStage::Reserved;
            const bool InUse = Strip.stage == ConflictStage::Occupied;
            const bool Waiting = InUse || Reserved;
            const auto Signal = Ask || InUse ? Amber : Queued ? Shared : Mint;
            const TCHAR* Heading = Ask ? TEXT("ОБЩИЙ УЧАСТОК") : Queued ? TEXT("ОЧЕРЕДЬ") :
                Reserved ? TEXT("РЕЗЕРВ") : InUse ? TEXT("ЗАНЯТО") : TEXT("ВЫБОР");
            FString Tip = Ask ? TEXT("Кто пройдёт первым?") : Queued ?
                (Mode->IsClockPaused() ? TEXT("Space  ·  Запустить часы") : TEXT("Заявки приняты")) :
                TEXT("Enter  ·  Подать обе заявки");
            if (Waiting)
            {
                const int Other = Opening.trains[Strip.leader == Opening.trains[0] ? 1 : 0];
                Tip = Display(Def.trips[Other].title) + TEXT(" ждёт освобождения");
            }
            Box(35,417,6,54,Signal);
            Label(55,417,Display(Def.blocks[Opening.block].label).ToUpper()+TEXT("    /    ")+Heading,14,Signal);
            Box(55,444,306,1,Rim);
            Label(55,450,Tip,12,Paper);
            Box(375,417,1,54,Rim); Box(518,417,1,54,Rim);
            Box(389,442,50,4,Shared); Box(396,439,10,10,Paper); Box(438,426,4,36,Shared);
            for (int k = 0; k < 2; ++k)
            {
                const int Index = Opening.trains[k];
                const auto& Trip = Def.trips[Index];
                const bool First = Strip.leader == Index;
                const auto Highlight = First ? Signal : Ask || Waiting ? Shared : Muted;
                const float X = 533 + 221 * k, Y = 426 + 32 * k;
                Box(442,Y,53,4,Highlight);
                Box(494,Y-3,10,10,First ? Signal : Muted);
                const int Border = First ? 2 : 1;
                Box(X,417,210,54,First ? Signal : Rim);
                Box(X+Border,417+Border,210-2*Border,54-2*Border,First ? (InUse ? Busy : Selected) : Card);
                Box(X,417,4,54,Highlight);
                Label(X+19,431,Display(Trip.title),15,Paper);
                const FString Badge = Ask ? FString::Printf(TEXT("Срок %d"),Trip.dueTick) :
                    FString(Waiting ? (First ? (Reserved ? TEXT("Резерв") : TEXT("На пути")) : TEXT("Ждёт")) :
                        First ? TEXT("Первый") : TEXT("Второй"));
                Label(X+126,434,Badge,12,Ask ? Amber : Highlight);
            }
        }
        else if (Sim->Result() == Outcome::Running)
        {
            FString Feedback = Owner->Notice;
            if (Sim->TickNumber() > 0 && Owner->SelectedBlock < 0)
            {
                Feedback = TEXT("Выберите состав и следующий участок. Enter — подать заявку.");
                for (int i=0; i<static_cast<int>(Def.trips.size()); ++i)
                {
                    const auto& State = Sim->Trains()[i];
                    if (State.waitingBlock < 0) continue;
                    const int Point = Sim->WaitingPoint(i);
                    const int Holder = Point >= 0 ? Sim->Switches()[Point].owner : Sim->Blocks()[State.waitingBlock].owner;
                    Feedback = Display(Def.trips[i].title) + TEXT(" ждёт · ") + Display(Def.blocks[State.waitingBlock].label);
                    if (Holder >= 0) Feedback += TEXT(" · первым идёт ") + Display(Def.trips[Holder].title);
                    else Feedback += TEXT(" · повтор заявки на следующем такте");
                    if (i == Owner->SelectedTrain) break;
                }
            }
            if (Feedback.IsEmpty()) Feedback = Goal(Def);
            Label(34,414,Feedback,14,Mint);
            Label(34,449,TEXT("Состав → участок → Enter     ·     Space — часы     ·     «Такт +1» — один шаг в паузе"),12,Muted);
        }
        else
        {
            Label(34,411,Sim->Result()==Outcome::Delivered ? TEXT("Все составы прибыли") : TEXT("Время станции истекло"),18,Paper);
            Label(34,449,FString::Printf(TEXT("Суммарная задержка · %d     |     «Сначала» — другой порядок     |     Esc — меню"),Sim->TotalDelay()),13,Amber);
        }
        const auto Button = [&](float X,float W,const TCHAR* Caption)
        {
            Box(X,500,W,42,Card);
            Label(X+10,507,Caption,14,Mint);
        };
        Button(24,162,TEXT("Меню · Esc"));
        if (Mode->IsClockPaused() && Sim->Result()==Outcome::Running) Button(415,125,TEXT("Такт +1"));
        Button(642,151,TEXT("Сначала"));
        if (Sim->Result()==Outcome::Running) Button(807,170,TEXT("Часы · Space"));
        return Layer;
    }

    FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& Event) override
    {
        if (!Owner.IsValid() || Event.GetEffectingButton()!=EKeys::LeftMouseButton) return FReply::Unhandled();
        auto* Mode = Owner->Station();
        if (!Mode) return FReply::Unhandled();
        FVector2f P(G.AbsoluteToLocal(Event.GetScreenSpacePosition()));
        if (Mode->InCatalog())
        {
            Owner->ClearSelection();
            if (P.Y<70 && P.X>=720) Mode->ContinueSession();
            else if (P.Y>=490 && P.X<145 && Owner->CatalogPage>0) --Owner->CatalogPage;
            else if (P.Y>=490 && P.X>810 && (Owner->CatalogPage+1)*4<static_cast<int>(Mode->Stations().size())) ++Owner->CatalogPage;
            else for (int k=0;k<4;++k)
            {
                float x=26+(k%2)*484,y=111+(k/2)*165;
                if (P.X>=x && P.X<x+464 && P.Y>=y && P.Y<y+152) Mode->SelectStation(Owner->CatalogPage*4+k);
            }
            return FReply::Handled();
        }
        const auto* Sim=Mode->State();
        if (!Sim) return FReply::Unhandled();
        if (Mode->InMenu())
        {
            if (P.X>=375 && P.X<625 && P.Y>=155 && P.Y<405)
                Mode->SetMenu(false);
            else if (P.X>=660 && P.X<950 && P.Y>=157 && P.Y<409)
            {
                const int index=static_cast<int>((P.Y-157)/63);
                if (FMath::Fmod(P.Y-157.f,63.f)<42)
                {
                    if (index==0) Mode->SetMenu(false);
                    if (index==1 && Mode->SaveSession()) Mode->OpenCatalog();
                    if (index==2) Mode->OpenCatalog();
                    if (index==3) Owner->Restart();
                }
            }
            return FReply::Handled();
        }
        if (P.Y>=500 && P.Y<542)
        {
            if (P.X>=24 && P.X<186) Owner->Menu();
            else if (P.X>=415 && P.X<540 && Mode->IsClockPaused())
            {
                if (Owner->bOpeningPreview) Owner->ClearSelection();
                Mode->SingleStep();
            }
            else if (P.X>=642 && P.X<793) Owner->Restart();
            else if (P.X>=807 && P.X<977) Owner->PauseClock();
            return FReply::Handled();
        }
        if (Sim->Result()!=Outcome::Running) return FReply::Handled();
        if (DescribeConflict(*Sim,Owner->SelectedTrain,Owner->SelectedBlock,Owner->bOpeningPreview).CanSelect() && P.Y>=417 && P.Y<471)
        {
            if (P.X>=533 && P.X<743) Owner->PreviewOpening(0);
            if (P.X>=754 && P.X<964) Owner->PreviewOpening(1);
            return FReply::Handled();
        }
        const auto& Def = Sim->Definition();
        if (P.X>=642 && P.X<978 && P.Y>=120 && P.Y<384)
        {
            const int Row = static_cast<int>((P.Y-120)/88);
            if (Row<static_cast<int>(Def.trips.size()) && P.Y-120-88*Row < 80) Owner->PickTrain(Row);
        }
        else
        {
            for (int k=0;k<static_cast<int>(Def.switches.size());++k)
            {
                if ((P-NodePoint(Def.nodes[Def.switches[k].node])).Size()>11) continue;
                if (Owner->bOpeningPreview) Owner->ClearSelection();
                if (Mode->CycleSwitch(k))
                {
                    const auto& sw=Sim->Switches()[k];
                    const int branch=sw.deferred>=0 ? sw.deferred : sw.selected;
                    if (Sim->CanPlan(Owner->SelectedTrain,branch)) Owner->PickBlock(branch);
                    Owner->Notice=sw.deferred>=0 ? TEXT("Перевод после освобождения · ")+Display(Def.blocks[sw.lockedBlock].label) :
                        TEXT("Стрелка · ")+Display(Def.blocks[sw.selected].label)+(Owner->SelectedBlock==branch ? TEXT(" · Enter для заявки") : TEXT(""));
                }
                return FReply::Handled();
            }
            for (const auto& signal : Def.signals)
            {
                if ((P-NodePoint(Def.nodes[signal.node])).Size()>10) continue;
                if (Owner->bOpeningPreview) Owner->ClearSelection();
                int train=Sim->Blocks()[signal.block].owner;
                if (train!=NoIndex) Owner->PickTrain(train);
                else Owner->Notice=TEXT("Вход свободен · ")+Display(Def.blocks[signal.block].label);
                return FReply::Handled();
            }
            float Nearest=20.f;
            int Found=INDEX_NONE;
            for (int i=0;i<static_cast<int>(Def.blocks.size());++i)
            {
                const auto& Block = Def.blocks[i];
                auto A=NodePoint(Def.nodes[Block.a]), B=NodePoint(Def.nodes[Block.b]), AB=B-A;
                float T=FMath::Clamp(FVector2f::DotProduct(P-A,AB)/FMath::Max(1.f,AB.SizeSquared()),0.f,1.f);
                float Distance=(P-(A+T*AB)).Size();
                if (Distance<Nearest) { Nearest=Distance; Found=i; }
            }
            if (Found!=INDEX_NONE)
            {
                if (Owner->bOpeningPreview) Owner->ClearSelection();
                const auto& State=Sim->Blocks()[Found];
                if (State.phase==Phase::Occupied && !Sim->CanPlan(Owner->SelectedTrain,Found)) Owner->PickTrain(State.owner);
                else Owner->PickBlock(Found);
            }
        }
        return FReply::Handled();
    }
private:
    TWeakObjectPtr<ADispatcherController> Owner;
};
}

void SStationPanel::Construct(const FArguments& Args)
{
    ChildSlot
    [
        SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
        [
            SNew(SBox).WidthOverride(1000).HeightOverride(560)
            [ SNew(SStationDesk).Controller(Args._Controller) ]
        ]
    ];
}
