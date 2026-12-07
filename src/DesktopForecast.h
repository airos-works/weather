#pragma once

#include "Render.h"
#include <GroupView.h>
#include <array>

class BStringView;
class BCardLayout;

namespace weather {

class ConditionIcon;
class ForecastPlot;

class DesktopForecast : public BGroupView {
public:
    explicit DesktopForecast(const Artwork& art);
    void SetState(const ScreenState& state);

private:
    ScreenState fState;
    BStringView *fCity, *fReading, *fFeels, *fWeather, *fRainSummary, *fStatus;
    ConditionIcon* fIcon;
    BCardLayout* fPages;
    ForecastPlot *fHourly, *fRain;
    BStringView* fWeekEmpty;
    struct DayRow {
        ConditionIcon* icon;
        BStringView *day, *condition, *chance, *low, *high;
    };
    std::array<DayRow, 7> fDays;
};

}
