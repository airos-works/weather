// Exercise the desktop's real views in app_server. --theme switches and
// restores the system appearance on a disposable desktop.
#include "DesktopForecast.h"

#include <Application.h>
#include <Autolock.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <Screen.h>
#include <StringView.h>
#include <TabView.h>
#include <Window.h>
#include <dlfcn.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace weather;

static void Require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

// A preferred-size check misses ellipses introduced by final frame rounding.
static void CheckLabelWidths(BView* parent, bool narrow)
{
    for (int32 i = 0; BView* child = parent->ChildAt(i); ++i) {
        auto* label = dynamic_cast<BStringView*>(child);
        if (label && !label->IsHidden() && label->Text() && *label->Text()) {
            bool flexible = std::string(label->Name()) == "conditions";
            if ((!narrow || !flexible) && label->StringWidth(label->Text()) > label->Bounds().Width())
                throw std::runtime_error(std::string("clipped label: ") + label->Text());
        }
        CheckLabelWidths(child, narrow);
    }
}

class TestApp : public BApplication {
public:
    TestApp(bool theme)
        : BApplication("application/x-vnd.airos-WeatherLayoutTests"),
          fTheme(theme), fArt(BPath("resources/icons").Path()) {}

    void ReadyToRun() override
    {
        fWindow = new BWindow(BRect(40, 80, 660, 620), "Weather layout regression",
            B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS);
        fView = new DesktopForecast(fArt);
        BLayoutBuilder::Group<>(fWindow, B_VERTICAL, 0).Add(fView);
        fWindow->Show();
        fWorker = std::thread([this] { Check(); });
    }

    ~TestApp() override { if (fWorker.joinable()) fWorker.join(); }
    int result = 1;

private:
    void CheckAppearance(BView* plot)
    {
        using Set = void (*)(bool);
        using Get = bool (*)();
        auto get = reinterpret_cast<Get>(dlsym(RTLD_DEFAULT, "_Z12ui_dark_modev"));
        auto set = reinterpret_cast<Set>(dlsym(RTLD_DEFAULT, "_Z16set_ui_dark_modeb"));
        Require(get && set, "Screen appearance API");
        struct Restore { Set set; bool original; ~Restore() { set(original); } } restore{set, get()};
        for (bool dark : {!restore.original, restore.original}) {
            set(dark);
            snooze(350000);
            BAutolock lock(fWindow);
            Require(lock.IsLocked(), "window lock");
            // Check a blank margin inside the plot, including the actual
            // visible background after the appearance notification.
            BRect pixel = plot->ConvertToScreen(BRect(3, 3, 3, 3));
            BBitmap* bitmap = nullptr;
            Require(BScreen(fWindow).GetBitmap(&bitmap, false, &pixel) == B_OK, "capture chart");
            std::unique_ptr<BBitmap> image(bitmap);
            auto* bytes = static_cast<const uint8*>(image->Bits());
            rgb_color color = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
            Require(bytes[0] == color.blue && bytes[1] == color.green && bytes[2] == color.red,
                "chart uses the current document background");
            Require(color.IsDark() == dark, "document appearance changed");
        }
    }

    void Check()
    {
        try {
            ScreenState state;
            std::ifstream file("tests/forecast.json");
            std::string body((std::istreambuf_iterator<char>(file)), {}), error;
            Require(ParseForecast(body, state.forecast, error), "fixture forecast");
            state.location = {"Hobart, Tasmania", -42.88, 147.33, false};
            // Bring the sample times onto today's axes.
            auto delta = time(nullptr) - state.forecast.currentTime;
            state.forecast.currentTime += delta;
            for (auto& h : state.forecast.hours) h.time += delta;
            for (auto& d : state.forecast.days) d.time += delta;
            for (auto& r : state.forecast.rain) r.time += delta;
            state.forecast.fetched = time(nullptr);

            BTabView* tabs;
            BStringView* reading;
            {
                BAutolock lock(fWindow);
                fView->SetState({});
                reading = dynamic_cast<BStringView*>(fView->FindView("current conditions"));
                Require(reading && std::string(reading->Text()) == "Choose a location", "first-run guidance");
                ScreenState failed;
                failed.location = state.location;
                fView->SetState(failed);
                Require(std::string(reading->Text()) == "Forecast unavailable", "failed request");
                fView->SetState(state);
                tabs = dynamic_cast<BTabView*>(fView->FindView("forecast periods"));
                Require(tabs && tabs->CountTabs() == 3 && !tabs->IsHidden(), "forecast tabs");
            }
            for (float width : {400.f, 620.f, 940.f}) {
                for (int tab = 0; tab < 3; ++tab) {
                    {
                        BAutolock lock(fWindow);
                        fWindow->ResizeTo(width, 560);
                        tabs->Select(tab);
                    }
                    snooze(70000);
                    BAutolock lock(fWindow);
                    Require(fWindow->Bounds().Width() == width, "window can resize to requested width");
                    auto* page = tabs->ViewForTab(tab);
                    BRect content = page->ConvertToScreen(page->Bounds());
                    BRect frame = fView->ConvertToScreen(fView->Bounds());
                    Require(!page->IsHidden() && frame.Contains(content), "selected page fits");
                    CheckLabelWidths(page, width == 400.f);
                    Require(content.Width() > width * .8f, "tab page uses available width");
                }
            }
            BView* plot;
            {
                BAutolock lock(fWindow);
                state.fahrenheit = true;
                fView->SetState(state);
                Require(std::string(reading->Text()).find("°F") != std::string::npos, "display units");
                Require(tabs->Selection() == 2, "update preserves the selected tab");
                plot = tabs->ViewForTab(2)->FindView("rain plot");
                Require(plot && !plot->IsHidden(), "precipitation chart visible");
            }
            if (fTheme) CheckAppearance(plot);
            std::cout << "PASS: empty, unavailable and populated forecasts, three tabs at three sizes, units"
                << (fTheme ? ", live appearance and chart pixels" : "") << std::endl;
            result = 0;
        } catch (const std::exception& e) {
            std::cerr << "FAIL: " << e.what() << std::endl;
        }
        if (fWindow->Lock()) fWindow->Quit();
        PostMessage(B_QUIT_REQUESTED);
    }

    bool fTheme;
    Artwork fArt;
    BWindow* fWindow;
    DesktopForecast* fView;
    std::thread fWorker;
};

int main(int argc, char** argv)
{
    TestApp app(argc > 1 && std::string(argv[1]) == "--theme");
    app.Run();
    return app.result;
}
