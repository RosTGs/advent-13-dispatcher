#pragma once

#include "Widgets/SCompoundWidget.h"

class ADispatcherController;
class SStationPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SStationPanel) {}
        SLATE_ARGUMENT(ADispatcherController*, Controller)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
};
