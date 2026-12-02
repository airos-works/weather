// Native test of the touch layout, with a stand-in for air/OS Mobile.
//
// It answers Mobile Kit's prepare request as MobileShell does, launches a
// disposable Weather (its own settings directory and an explicit test city,
// so no location permission or IP lookup), and drives what the shell drives:
// a phone at launch, a tablet after a resize, the desktop again and the phone
// again at run time. Screenshots go to /tmp/weather-mobile-live-*.png.
//
//   make build/Weather build/mobile_test
//   build/mobile_test build/Weather
//
// It refuses to run while Weather or MobileShell is running. While it runs,
// other applications that open a Mobile Kit window would also go mobile.
// It needs the network for the forecast and for one city search.
#include <Application.h>
#include <BitmapStream.h>
#include <Entry.h>
#include <File.h>
#include <Roster.h>
#include <Screen.h>
#include <TranslationDefs.h>
#include <TranslatorRoster.h>
#include <Window.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace {
const char* kShell = "application/x-vnd.airOS-MobileShell";
const char* kWeather = "application/x-vnd.airos-Weather";
const int32 kNoBorder = 19, kTitled = 1;	// B_NO_BORDER_WINDOW_LOOK, B_TITLED_WINDOW_LOOK
// On a 1920 x 1080 screen: an upright phone, a landscape tablet, a desktop window.
const BRect kPhone(60, 60, 449, 903), kTablet(60, 60, 1339, 859), kDesktop(120, 80, 1099, 929);

void Require(bool ok, const std::string& what)
{
    if (!ok) throw std::runtime_error(what);
}

class Shell : public BApplication {
public:
    explicit Shell(const char* weather) : BApplication(kShell), fWeather(weather) {}
    ~Shell() override { if (fWorker.joinable()) fWorker.join(); }

    void ReadyToRun() override { fWorker = std::thread([this] { Drive(); }); }

    void MessageReceived(BMessage* message) override
    {
        if (message->what != 'mVpr') {
            BApplication::MessageReceived(message);
            return;
        }
        // The work area: the window fills it, borderless.
        ++fPrepared;
        BMessage reply(B_REPLY);
        reply.AddRect("area", kPhone);
        message->SendReply(&reply);
    }

    int result = 1;

private:
    BMessage State()
    {
        BMessage request(B_GET_PROPERTY), reply;
        request.AddSpecifier("WeatherState");
        Require(fTarget.SendMessage(&request, &reply, 1000000, 2000000) == B_OK, "WeatherState");
        return reply;
    }

    BMessage Wait(const char* what, std::function<bool(const BMessage&)> done, int seconds = 30)
    {
        BMessage state;
        for (int i = 0; i < seconds * 10; ++i) {
            state = State();
            if (done(state)) return state;
            snooze(100000);
        }
        BRect frame = Frame();
        fprintf(stderr, "state: mobile=%d tablet=%d locations_visible=%d valid=%d rows=%d frame=%g,%g,%g,%g\n",
            Bool(state, "mobile"), Bool(state, "tablet"), Bool(state, "locations_visible"), Bool(state, "valid"),
            (int)Int(state, "location_rows"), frame.left, frame.top, frame.right, frame.bottom);
        throw std::runtime_error(std::string("timed out: ") + what);
    }

    // To the main window, through the application's scripting.
    void ToWindow(BMessage& message)
    {
        message.AddSpecifier("Window", "Weather");
        Require(fTarget.SendMessage(&message) == B_OK, "message to the window");
    }

    BMessage Property(const char* property)
    {
        BMessage request(B_GET_PROPERTY), reply;
        request.AddSpecifier(property);
        request.AddSpecifier("Window", "Weather");
        Require(fTarget.SendMessage(&request, &reply, 1000000, 2000000) == B_OK, property);
        return reply;
    }

    void SetLook(int32 look)
    {
        BMessage set(B_SET_PROPERTY);
        set.AddInt32("data", look);
        set.AddSpecifier("Look");
        ToWindow(set);
    }

    void SetFrame(BRect frame)
    {
        BMessage set(B_SET_PROPERTY);
        set.AddRect("data", frame);
        set.AddSpecifier("Frame");
        ToWindow(set);
    }

    void Present(bool mobile)
    {
        BMessage change('mVch');
        change.AddBool("mobile", mobile);
        ToWindow(change);
    }

    BRect Frame() { return Property("Frame").FindRect("result"); }

    // The touch layout exactly fills the window, never held larger.
    void RequireFits(const BMessage& state, const char* where)
    {
        BRect frame = Frame(), layout = state.FindRect("mobile_frame");
        Require(layout.Width() == frame.Width() && layout.Height() == frame.Height(),
            std::string("touch layout fills the window: ") + where);
    }

    void Capture(const char* name)
    {
        snooze(500000);
        BRect frame = Frame();
        BBitmap* bitmap = nullptr;
        Require(BScreen().GetBitmap(&bitmap, false, &frame) == B_OK, "screen capture");
        std::string path = std::string("/tmp/weather-mobile-live-") + name + ".png";
        BBitmapStream stream(bitmap);
        BFile file(path.c_str(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
        Require(BTranslatorRoster::Default()->Translate(&stream, nullptr, nullptr, &file, B_PNG_FORMAT) == B_OK,
            "PNG export");
        std::cout << "  " << path << std::endl;
    }

    static bool Bool(const BMessage& m, const char* name) { return m.GetBool(name, false); }
    static int32 Int(const BMessage& m, const char* name) { return m.GetInt32(name, -1); }

    void Checks()
    {
        // Launch: Mobile Kit asks the shell before the first Show().
        auto state = Wait("the forecast in the phone layout", [](const BMessage& s) {
            return Bool(s, "valid") && Bool(s, "mobile");
        });
        Require(Bool(state, "isolated_settings"), "disposable settings");
        Require(fPrepared == 1, "one prepare request at launch");
        Require(!Bool(state, "tablet") && !Bool(state, "locations_visible"), "phone forecast page");
        Require(Frame() == kPhone, "window fills the shell's area");
        Require(Property("Look").GetInt32("result", -1) == kNoBorder, "borderless in the shell");
        BRect viewport = state.FindRect("viewport");
        Require(viewport.Width() < kPhone.Width() && viewport.Height() < kPhone.Height(), "forecast between bars");
        Require(state.GetFloat("content_height", 0) > viewport.Height() + 1, "phone forecast scrolls");
        Require(Bool(state, "stacked"), "one column on a phone");
        RequireFits(state, "phone at launch");
        std::cout << "phone at launch: " << viewport.Width() + 1 << " x " << viewport.Height() + 1
            << " forecast, scale " << state.GetFloat("mobile_scale", 0) << std::endl;
        Capture("phone");

        // Locations is a page of its own; the app opens it as it would the
        // desktop's Locations window.
        Require(fTarget.SendMessage('locs') == B_OK, "open Locations");
        Wait("the Locations page", [](const BMessage& s) { return Bool(s, "locations_visible"); });
        BMessage search('srch');
        search.AddString("query", "London");
        Require(fTarget.SendMessage(&search) == B_OK, "search");
        // Headers for results, your location and saved; ten results, My
        // location and the test city.
        state = Wait("ten search results in the table", [](const BMessage& s) {
            return Int(s, "search_results") == 10 && Int(s, "location_rows") == 15;
        });
        Capture("locations");
        Require(fTarget.SendMessage('clrS') == B_OK, "clear the search");
        Wait("an empty search", [](const BMessage& s) {
            return Int(s, "search_results") == 0 && Int(s, "location_rows") == 4;
        });
        BMessage back('shLc');
        back.AddBool("show", false);
        ToWindow(back);
        Wait("the forecast page again", [](const BMessage& s) { return !Bool(s, "locations_visible"); });

        // The shell gives a tablet's work area: the sidebar appears and the
        // forecast takes two columns.
        SetFrame(kTablet);
        state = Wait("the tablet layout", [](const BMessage& s) {
            return Bool(s, "tablet") && Bool(s, "locations_visible");
        });
        snooze(500000);	// measure after the new layout, not during it
        state = State();
        Require(Frame() == kTablet, "tablet frame");
        viewport = state.FindRect("viewport");
        Require(viewport.Width() < kTablet.Width() * .8f, "sidebar beside the forecast");
        Require(viewport.Height() < kTablet.Height() - 30, "app bar above the tablet forecast");
        RequireFits(state, "tablet");
        Require(!Bool(state, "stacked"), "two columns on a tablet");
        std::cout << "tablet: " << viewport.Width() + 1 << " x " << viewport.Height() + 1 << " forecast" << std::endl;
        Capture("tablet");

        // Units from the touch layout's segmented control set, not toggle.
        BMessage units('unit');
        units.AddBool("fahrenheit", true);
        Require(fTarget.SendMessage(&units) == B_OK, "units");
        Wait("Fahrenheit", [](const BMessage& s) { return Bool(s, "fahrenheit"); });
        Require(fTarget.SendMessage(&units) == B_OK, "units again");
        snooze(300000);
        Require(Bool(State(), "fahrenheit"), "setting Fahrenheit twice keeps it");
        Capture("tablet-fahrenheit");
        units.ReplaceBool("fahrenheit", false);
        Require(fTarget.SendMessage(&units) == B_OK, "units");
        Wait("Celsius", [](const BMessage& s) { return !Bool(s, "fahrenheit"); });

        // Straight from a tablet's area to a phone's: the tablet layout is
        // wider than a phone, so the form follows the window, not the view.
        SetFrame(kPhone);
        state = Wait("the phone layout from the tablet", [](const BMessage& s) {
            return Bool(s, "mobile") && !Bool(s, "tablet") && !Bool(s, "locations_visible");
        });
        viewport = state.FindRect("viewport");
        Require(viewport.Width() < kPhone.Width() && Bool(state, "stacked"), "phone forecast inside the window");
        snooze(300000);
        RequireFits(State(), "phone from the tablet");
        SetFrame(kTablet);
        Wait("the tablet layout again", [](const BMessage& s) { return Bool(s, "tablet"); });

        // The shell quits: desktop controls, look and frame return.
        Present(false);
        SetLook(kTitled);
        SetFrame(kDesktop);
        state = Wait("the desktop layout", [](const BMessage& s) { return !Bool(s, "mobile"); });
        snooze(300000);
        Require(Frame() == kDesktop, "desktop frame restored");
        state = State();
        viewport = state.FindRect("viewport");
        Require(viewport.Width() > kDesktop.Width() * .9f, "desktop forecast fills the window");
        Require(Bool(state, "valid"), "forecast kept across presentations");
        Capture("desktop");

        // And the shell starts again with Weather running.
        SetLook(kNoBorder);
        Present(true);
        SetFrame(kPhone);
        state = Wait("the phone layout again", [](const BMessage& s) {
            return Bool(s, "mobile") && !Bool(s, "tablet") && !Bool(s, "locations_visible");
        });
        Require(Frame() == kPhone, "phone frame at run time");
        snooze(300000);
        state = State();
        viewport = state.FindRect("viewport");
        Require(viewport.Width() < kPhone.Width(), "phone forecast inside the window again");
        RequireFits(state, "phone again");
        Require(Int(state, "saved_locations") == 1, "saved locations kept");
        Capture("phone-again");
        std::cout << "PASS: launch in the shell (phone), Locations page and search, tablet sidebar and two "
            "columns, units, tablet to phone and back, desktop and back to the phone" << std::endl;
        result = 0;
    }

    void Drive()
    {
        std::string settings = "/tmp/weather-mobile-test-" + std::to_string(getpid());
        try {
            mkdir(settings.c_str(), 0700);
            setenv("WEATHER_SETTINGS_DIR", settings.c_str(), 1);
            entry_ref ref;
            Require(get_ref_for_path(fWeather, &ref) == B_OK, "Weather executable");
            const char* args[] = {"--location", "-42.88", "147.33", "Hobart, Tasmania"};
            team_id team = -1;
            Require(be_roster->Launch(&ref, 4, args, &team) == B_OK, "launch Weather");
            fTarget = BMessenger(kWeather, team);
            for (int i = 0; i < 50 && !fTarget.IsValid(); ++i) {
                snooze(100000);
                fTarget = BMessenger(kWeather, team);
            }
            Require(fTarget.IsValid(), "Weather running");
            Checks();
        } catch (const std::exception& e) {
            std::cerr << "FAIL: " << e.what() << std::endl;
        }
        if (fTarget.IsValid()) {
            fTarget.SendMessage(B_QUIT_REQUESTED);
            for (int i = 0; i < 50 && fTarget.IsValid(); ++i) snooze(100000);
        }
        unlink((settings + "/settings").c_str());
        rmdir(settings.c_str());
        PostMessage(B_QUIT_REQUESTED);
    }

    const char* fWeather;
    BMessenger fTarget;
    std::atomic<int> fPrepared{0};
    std::thread fWorker;
};
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: mobile_test path/to/Weather\n");
        return 2;
    }
    if (be_roster->IsRunning(kWeather) || be_roster->IsRunning(kShell)) {
        fprintf(stderr, "Quit Weather and MobileShell first.\n");
        return 2;
    }
    Shell shell(argv[1]);
    shell.Run();
    return shell.result;
}
