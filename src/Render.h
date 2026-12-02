#pragma once
#include "Weather.h"
#include <View.h>
#include <Bitmap.h>
#include <map>
#include <memory>
namespace weather {
struct ScreenState {
    Location location;
    Forecast forecast;
    bool fahrenheit=false;
    bool busy=false;        // a forecast or location request is in flight
    bool following=false;   // showing the approximate location, refreshed on start
    bool consent=false;     // approximate location permission granted
    std::string status, panelStatus;
};
class Artwork {
public:
    explicit Artwork(const std::string& directory);
    BBitmap* Get(int code, bool day=true) const;
private:
    std::map<std::string,std::unique_ptr<BBitmap>> fImages;
};
struct Palette {
    bool dark;
    rgb_color background, card, edge, ink, muted, rain, temperature, shadow;
};
Palette PaletteFor(bool dark);
Palette SystemPalette();
struct WeatherLayout {
    bool stacked = false;
    BRect current, rain, hourly, week, outside;
    float height = 0;
};
WeatherLayout LayoutWeather(float width, float viewportHeight, bool forecast, bool status);
// The cards from `top` down, in one column below `breakpoint` wide.
WeatherLayout LayoutCards(float width, float viewportHeight, bool forecast, float top, float breakpoint);
// Touch layout. The location's name is in the app bar, and the cards are drawn
// at MobileScale(), which follows the system font size like Mobile Kit's
// controls. LayoutMobile takes pixels and returns rectangles and height in
// units of that scale.
float MobileScale(float width);
WeatherLayout LayoutMobile(float width, float viewportHeight, float scale, const ScreenState&);
void DrawMobileWeather(BView*, BRect bounds, const ScreenState&, const Artwork&, time_t now, const Palette&, float scale);
void DrawWeather(BView*, BRect bounds, const ScreenState&, const Artwork&, bool compact, time_t now);
void DrawWeather(BView*, BRect bounds, const ScreenState&, const Artwork&, bool compact, time_t now, const Palette&);
class WeatherView : public BView {
public:
    explicit WeatherView(const Artwork& art, bool mobile = false);
    void Draw(BRect) override;
    void AttachedToWindow() override;
    void FrameResized(float width, float height) override;
    void MessageReceived(BMessage*) override;
    void SetState(const ScreenState& state);
    WeatherLayout Layout() const;
    float ContentHeight() const;  // pixels
    float Scale() const;          // drawing units to pixels
private:
    void UpdateScrollbars();
    const Artwork& fArt;
    ScreenState fState;
    bool fMobile;
};
}
