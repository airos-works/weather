#include "DesktopForecast.h"

#include <CardLayout.h>
#include <LayoutBuilder.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TabView.h>
#include <algorithm>

namespace weather {
namespace {

class ForecastLabel : public BStringView {
public:
    using BStringView::BStringView;

    BSize MinSize() override
    {
        BSize size = BStringView::MinSize();
        // Layout rounds frames to pixels. Preserve the full advance of days,
        // headings and readings even when their bold or plain font is fractional.
        if (ExplicitMinSize().width == B_SIZE_UNSET)
            size.width = ceilf(StringWidth(Text())) + 1;
        return size;
    }

    bool GetToolTipAt(BPoint point, BToolTip** tip) override
    {
        if (StringWidth(Text()) <= Bounds().Width()) {
            *tip = nullptr;
            return false;
        }
        return BStringView::GetToolTipAt(point, tip);
    }
};

BStringView* Label(const char* name, const char* text = "", bool bold = false)
{
    auto* view = new ForecastLabel(name, text);
    if (bold) view->SetFont(be_bold_font);
    view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
    view->SetTruncation(B_TRUNCATE_END);
    return view;
}

void Value(BStringView* view, const std::string& value)
{
    if (value == view->Text()) return;
    view->SetText(value.c_str());
    view->SetToolTip(value.c_str());
}

}

class ConditionIcon : public BView {
public:
    ConditionIcon(const Artwork& art, float em)
        : BView("condition icon", B_WILL_DRAW), fArt(art)
    {
        const float side = ceilf(em * be_plain_font->Size());
        SetExplicitMinSize(BSize(side, side));
        SetExplicitMaxSize(BSize(side, side));
        SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
    }

    void SetCondition(int code, bool day)
    {
        fImage = fArt.Get(code, day);
        Invalidate();
    }

    void Draw(BRect) override
    {
        if (fImage) {
            PushState();
            SetDrawingMode(B_OP_ALPHA);
            SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
            DrawBitmap(fImage, fImage->Bounds(), Bounds());
            PopState();
        }
    }
private:
    const Artwork& fArt;
    BBitmap* fImage = nullptr;
};

class ForecastPlot : public BView {
public:
    ForecastPlot(const ScreenState& state, bool hourly)
        : BView(hourly ? "hourly plot" : "rain plot", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
          fState(state), fHourly(hourly)
    {
        const float em = be_plain_font->Size();
        SetExplicitMinSize(BSize(20 * em, 11 * em));
        SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
    }

    void Draw(BRect) override
    {
        Palette p{};
        p.background = p.card = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
        p.ink = p.muted = ui_color(B_DOCUMENT_TEXT_COLOR);
        p.edge = mix_color(p.background, p.ink, 75);
        p.temperature = p.ink;
        p.rain = p.background.IsDark() ? rgb_color{116, 200, 242, 255} : rgb_color{28, 95, 151, 255};
        const float scale = be_plain_font->Size() / 12;
        BRect r(0, 0, Bounds().Width() / scale, Bounds().Height() / scale);
        PushState();
        SetScale(scale);
        SetLowColor(p.background);
        if (fHourly) DrawHourlyPlot(this, r, fState, time(nullptr), p, 30);
        else DrawRainPlot(this, BRect(15, 23, r.right - 15, r.bottom - 28), fState.forecast, time(nullptr), p);
        PopState();
    }

    void MessageReceived(BMessage* message) override
    {
        BView::MessageReceived(message);
        if (message->what == B_COLORS_UPDATED) Invalidate();
    }

private:
    const ScreenState& fState;
    bool fHourly;
};

DesktopForecast::DesktopForecast(const Artwork& art)
    : BGroupView("desktop forecast", B_VERTICAL)
{
    SetExplicitMinSize(BSize(be_plain_font->Size() * 28, B_SIZE_UNSET));
    SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
    fCity = Label("location", "", true);
    fReading = Label("current conditions");
    BFont reading(be_plain_font);
    reading.SetSize(reading.Size() * 1.6f);
    fReading->SetFont(&reading);
    fFeels = Label("feels like");
    fWeather = Label("wind humidity pressure");
    fIcon = new ConditionIcon(art, 5);
    fStatus = Label("forecast status");
    for (auto* text : {fCity, fReading, fFeels, fWeather, fStatus}) {
        text->SetExplicitMinSize(BSize(0, B_SIZE_UNSET));
    }

    auto* tabs = new BTabView("forecast periods", B_WIDTH_FROM_LABEL);
    tabs->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
    auto* week = new BGroupView("7 days", B_VERTICAL);
    auto grid = BLayoutBuilder::Grid<>(B_USE_DEFAULT_SPACING, B_USE_HALF_ITEM_SPACING);
    const char* headings[] = {"Day", "Conditions", "Rain", "Low", "High"};
    for (int i = 0; i < 5; ++i) {
        auto* heading = Label("column heading", headings[i], true);
        if (i >= 2) heading->SetAlignment(B_ALIGN_RIGHT);
        grid.Add(heading, i == 0 ? 0 : i + 1, 0);
    }
    grid.Add(new BSeparatorView(B_HORIZONTAL), 0, 1, 6, 1);
    for (int col = 0; col < 6; ++col) grid.SetColumnWeight(col, col == 2 ? 1 : 0);
    for (size_t i = 0; i < fDays.size(); ++i) {
        auto& row = fDays[i];
        row = {new ConditionIcon(art, 1.8f), Label("day"), Label("conditions"),
            Label("rain chance"), Label("low"), Label("high")};
        row.condition->SetExplicitMinSize(BSize(4 * be_plain_font->Size(), B_SIZE_UNSET));
        row.chance->SetAlignment(B_ALIGN_RIGHT);
        row.low->SetAlignment(B_ALIGN_RIGHT);
        row.high->SetAlignment(B_ALIGN_RIGHT);
        grid.Add(row.day, 0, i + 2).Add(row.icon, 1, i + 2).Add(row.condition, 2, i + 2)
            .Add(row.chance, 3, i + 2).Add(row.low, 4, i + 2).Add(row.high, 5, i + 2);
    }
    fWeekEmpty = Label("daily availability");
    week->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
    BLayoutBuilder::Group<>(week).SetInsets(B_USE_WINDOW_SPACING)
        .Add(grid.View()).Add(fWeekEmpty).AddGlue();
    auto* hourly = new BGroupView("24 hours", B_VERTICAL);
    fHourly = new ForecastPlot(fState, true);
    BLayoutBuilder::Group<>(hourly).SetInsets(B_USE_WINDOW_SPACING)
        .Add(Label("hourly legend", "Temperature and chance of precipitation")).Add(fHourly);
    auto* rain = new BGroupView("Precipitation", B_VERTICAL);
    fRainSummary = Label("rain forecast");
    fRainSummary->SetExplicitMinSize(BSize(0, B_SIZE_UNSET));
    fRain = new ForecastPlot(fState, false);
    BLayoutBuilder::Group<>(rain).SetInsets(B_USE_WINDOW_SPACING)
        .Add(fRainSummary).Add(fRain);
    tabs->AddTab(week);
    tabs->AddTab(hourly);
    tabs->AddTab(rain);

    // The card layout keeps the window usable while the first forecast is
    // loading and restores the same selected tab when another city is shown.
    auto* pages = new BCardView("forecast pages");
    pages->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
    fPages = pages->CardLayout();
    auto* placeholder = new BGroupView("empty forecast", B_VERTICAL);
    BLayoutBuilder::Group<>(this).SetInsets(B_USE_WINDOW_SPACING)
        .AddGroup(B_HORIZONTAL)
            .Add(fIcon, 0)
            .AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING)
                .Add(fCity).Add(fReading).Add(fFeels)
            .End()
        .End()
        .Add(fWeather)
        .AddCards(pages).Add(tabs).Add(placeholder).End()
        .Add(fStatus);
}

void DesktopForecast::SetState(const ScreenState& state)
{
    fState = state;
    const auto& f = state.forecast;
    const time_t now = time(nullptr);
    Value(fCity, state.location.Valid() ? state.location.name : "Weather");
    fIcon->SetCondition(f.valid ? f.code : -1, f.daylight);
    if (f.valid) {
        std::string unit = state.fahrenheit ? "F" : "C";
        std::string temperature = std::isfinite(f.temperature) ? Temperature(f.temperature, state.fahrenheit) + unit : "—";
        Value(fReading, temperature + "  " + Condition(f.code));
        Value(fFeels, "Feels like " + Temperature(f.feels, state.fahrenheit) + " · " + RainSummary(f, now));
        Value(fWeather, "Wind " + Number(state.fahrenheit ? f.wind / 1.609344 : f.wind, state.fahrenheit ? " mph" : " km/h")
            + "     Humidity " + Number(f.humidity, "%") + "     Pressure " + Number(f.pressure, " hPa"));
    } else {
        Value(fReading, !state.location.Valid() ? "Choose a location" : state.busy ? "Getting forecast…" : "Forecast unavailable");
        Value(fFeels, !state.location.Valid() ? "Choose a city in Locations or use My location." : "");
        Value(fWeather, "");
    }
    Value(fRainSummary, RainSummary(f, now) + " · Next 2 hours");
    fPages->SetVisibleItem(f.valid ? 0 : 1);
    for (size_t i = 0; i < fDays.size(); ++i) {
        auto& row = fDays[i];
        if (i >= f.days.size()) {
            for (auto* field : {row.day, row.condition, row.chance, row.low, row.high}) Value(field, "");
            if (!row.icon->IsHidden(row.icon)) row.icon->Hide();
            continue;
        }
        const auto& d = f.days[i];
        if (row.icon->IsHidden(row.icon)) row.icon->Show();
        row.icon->SetCondition(d.code, true);
        bool today = LocalTime(d.time, f.offset, "%F") == LocalTime(now, f.offset, "%F");
        Value(row.day, today ? "Today" : LocalTime(d.time, f.offset, "%a %d"));
        Value(row.condition, Condition(d.code));
        Value(row.chance, Number(d.probability, "%"));
        Value(row.low, Temperature(d.low, state.fahrenheit));
        Value(row.high, Temperature(d.high, state.fahrenheit));
    }
    Value(fWeekEmpty, f.days.empty() ? "Daily forecast unavailable" : "");
    if (f.days.empty() && fWeekEmpty->IsHidden(fWeekEmpty)) fWeekEmpty->Show();
    if (!f.days.empty() && !fWeekEmpty->IsHidden(fWeekEmpty)) fWeekEmpty->Hide();
    std::string status = state.status;
    if (f.valid) {
        if (!status.empty()) status += " · ";
        if (Stale(f, now)) status += "Stale forecast · ";
        status += "Updated " + LocalTime(f.fetched, f.offset, "%H:%M") + " " + f.timezone;
    }
    if (state.location.approximate) {
        if (!status.empty()) status += " · ";
        status += "Approximate location from your public IP";
    }
    Value(fStatus, status);
    fHourly->Invalidate();
    fRain->Invalidate();
}
}
