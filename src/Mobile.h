#pragma once
// The touch layout for air/OS Mobile, built with Mobile Kit. A phone shows the
// forecast with a bar at each end and opens Locations as a page of its own; a
// tablet keeps Locations in a sidebar beside a two-column forecast.
#include "Render.h"
#include <GroupView.h>
#include <Messenger.h>
#include <memory>
#include <string>
#include <vector>

class BMessageRunner;
namespace BMobileKit {
class MetalBar;
class MetalButton;
class SearchField;
class SegmentedControl;
class TableView;
class TitleView;
}

namespace weather {
class MobileView : public BGroupView {
public:
    explicit MobileView(const Artwork& art);
    ~MobileView() override;

    void SetState(const ScreenState& state, bool panel);
    // `searching` is false while the search has nothing to report.
    void SetLocations(const std::vector<Location>& saved, const std::vector<Location>& found,
        const std::string& searchStatus, int selected, bool searching);
    // A phone turns to the Locations page and back; a tablet always shows it.
    void ShowLocations(bool show, bool focusSearch = false);
    // Puts transient touch UI away before the window returns to the desktop.
    void Dismiss();
    // Chooses the phone or tablet form for the window's current size.
    void UpdateForm();

    bool Tablet() const { return fTablet; }
    bool LocationsVisible() const { return fTablet || fLocationsShown; }
    WeatherView* Forecast() const { return fForecast; }
    int32 LocationRows() const;

    void AttachedToWindow() override;
    void FrameResized(float width, float height) override;
    void MessageReceived(BMessage* message) override;

private:
    void SetTablet(bool tablet);
    void SetBusy(bool busy);
    void SetEditing(bool editing);
    void UpdateTitle();
    void FillTable();
    void OpenMore();

    WeatherView* fForecast;
    BView* fMain;
    BView* fPane;
    BView* fDivider;
    BMobileKit::MetalBar* fTopBar;
    BMobileKit::MetalBar* fBottomBar;
    BMobileKit::TitleView* fTitle;
    BMobileKit::MetalButton *fOpenLocations, *fRefresh, *fLocateTop, *fMoreTop;
    BMobileKit::MetalButton *fLocate, *fMore, *fBack, *fEdit;
    BMobileKit::SegmentedControl *fUnitsTop, *fUnits;
    BMobileKit::SearchField* fSearch;
    BMobileKit::TableView* fTable;

    std::vector<Location> fSaved, fFound;
    std::string fSearchStatus, fName, fQuery, fLastQuery;
    int fSelected = -1;
    bool fSearching = false, fFollowing = false, fConsent = false, fPanel = false;
    bool fTablet = false, fLocationsShown = false, fBusy = false;
    float fProgress = -1;
    int32 fSearchToken = 0;
    std::unique_ptr<BMessageRunner> fSearchRunner, fProgressRunner;
    BMessenger fSheet;
};
}
