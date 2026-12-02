#include "Mobile.h"
#include "Commands.h"
#include <Application.h>
#include <MessageRunner.h>
#include <MobileKit.h>

namespace mk = BMobileKit;

namespace weather {
namespace {
// Within the touch layout. Rows carry the location's index as "location":
// TableView adds the row's own "index" to every message it sends.
constexpr uint32 kOpenLocations = 'mOpL', kCloseLocations = 'mClL', kEdit = 'mEdt';
constexpr uint32 kMore = 'mMor', kUnitsPicked = 'mUnt', kSearchTyped = 'mTyp', kSearchFire = 'mFir';
constexpr uint32 kPickResult = 'mRes', kPickSaved = 'mSav', kPickLocate = 'mLoc', kPickRemove = 'mRem';
constexpr uint32 kProgressTick = 'mPrg';
constexpr bigtime_t kSearchDelay = 600000;	// pause in typing before a search

void ShowView(BView* view, bool show)
{
    if (show && view->IsHidden(view)) view->Show();
    else if (!show && !view->IsHidden(view)) view->Hide();
}

// "Hobart, Tasmania, Australia" as a row: the city, then where it is.
std::pair<std::string, std::string> SplitName(const std::string& name)
{
    auto comma = name.find(", ");
    if (comma == std::string::npos) return {name, ""};
    return {name.substr(0, comma), name.substr(comma + 2)};
}

std::string Trim(const char* text)
{
    std::string s(text != nullptr ? text : "");
    auto first = s.find_first_not_of(" \t\n");
    if (first == std::string::npos) return "";
    return s.substr(first, s.find_last_not_of(" \t\n") - first + 1);
}

class TouchTable : public mk::TableView {
public:
    TouchTable() : TableView("locations") {}

    status_t Invoke(BMessage* message = nullptr) override
    {
        // BListView notifies when the selection moves under a finger or an
        // arrow key; only a released tap or Enter chooses a row.
        if (InvokeKind() == B_CONTROL_MODIFIED) return BListView::Invoke(message);
        return TableView::Invoke(message);
    }

    void MouseDown(BPoint where) override
    {
        // A search status is a line of text in the list, not a button.
        auto row = RowAt(IndexOf(where));
        if (row != nullptr && !row->IsHeader() && row->Message() == nullptr
            && !(IsEditing() && row->DeleteMessage() != nullptr)) return;
        TableView::MouseDown(where);
    }
};

// The line between the sidebar and the forecast on a tablet.
class Divider : public BView {
public:
    Divider() : BView("divider", B_WILL_DRAW)
    {
        SetViewColor(B_TRANSPARENT_COLOR);
        // Every dimension explicit: a BView without a layout otherwise takes
        // its minimum height from its current frame, and holds the window's
        // layout at the tallest height it has had.
        SetExplicitMinSize(BSize(0, 0));
        SetExplicitPreferredSize(BSize(0, 0));
        SetExplicitMaxSize(BSize(0, B_SIZE_UNLIMITED));
    }
    void Draw(BRect update) override
    {
        SetHighColor(mk::CurrentSkin().barEdge);
        FillRect(update);
    }
};

mk::SegmentedControl* UnitsControl(const char* name)
{
    auto units = new mk::SegmentedControl(name, new BMessage(kUnitsPicked));
    units->AddSegment("°C");
    units->AddSegment("°F");
    units->SetEqualWidths(true);
    units->Select(0);
    units->SetToolTip("Temperature and wind units");
    return units;
}

mk::MetalButton* GlyphButton(const char* name, mk::Glyph glyph, uint32 what, const char* tip)
{
    auto button = new mk::MetalButton(name, nullptr, new BMessage(what), mk::B_PLAIN_BUTTON, glyph);
    button->SetToolTip(tip);
    return button;
}
}

MobileView::MobileView(const Artwork& art)
    : BGroupView("mobile", B_HORIZONTAL, 0)
{
    SetFlags(Flags() | B_FRAME_EVENTS);

    // The forecast column: the app bar, the cards, and a phone's bottom bar.
    fTopBar = new mk::MetalBar("app bar");
    fOpenLocations = new mk::MetalButton("open locations", "Locations", new BMessage(kOpenLocations));
    fLocateTop = GlyphButton("my location", mk::B_GLYPH_GLOBE, kLocate, "My location");
    fTitle = new mk::TitleView("title", "Weather");
    fUnitsTop = UnitsControl("units");
    fRefresh = GlyphButton("refresh", mk::B_GLYPH_RELOAD, kRefresh, "Refresh");
    fMoreTop = GlyphButton("more", mk::B_GLYPH_MORE, kMore, "More");
    BLayoutBuilder::Group<>(fTopBar).Add(fOpenLocations).Add(fLocateTop).Add(fTitle, 1)
        .Add(fUnitsTop).Add(fRefresh).Add(fMoreTop);

    fForecast = new WeatherView(art, true);
    fBottomBar = new mk::MetalBar("bottom bar", mk::B_MOBILE_BOTTOM_BAR);
    fLocate = GlyphButton("my location", mk::B_GLYPH_GLOBE, kLocate, "My location");
    fUnits = UnitsControl("units");
    fMore = GlyphButton("more", mk::B_GLYPH_MORE, kMore, "More");
    BLayoutBuilder::Group<>(fBottomBar).Add(fLocate).AddGlue().Add(fUnits).AddGlue().Add(fMore);

    fMain = new BGroupView("forecast column", B_VERTICAL, 0);
    BLayoutBuilder::Group<>(static_cast<BGroupView*>(fMain))
        .Add(fTopBar).Add(mk::Scroll("forecast scroll", fForecast), 1).Add(fBottomBar);

    // Locations: a page on a phone, the sidebar on a tablet.
    auto paneBar = new mk::MetalBar("locations bar");
    fBack = new mk::MetalButton("back", "Weather", new BMessage(kCloseLocations), mk::B_BACK_BUTTON);
    fEdit = new mk::MetalButton("edit", "Edit", new BMessage(kEdit));
    BLayoutBuilder::Group<>(paneBar).Add(fBack).Add(new mk::TitleView("locations title", "Locations"), 1).Add(fEdit);
    auto searchBar = new mk::MetalBar("search bar");
    fSearch = new mk::SearchField("search", "City or postal code", new BMessage(kSearchTyped));
    BLayoutBuilder::Group<>(searchBar).Add(fSearch, 1);
    fTable = new TouchTable();
    fPane = new BGroupView("locations pane", B_VERTICAL, 0);
    BLayoutBuilder::Group<>(static_cast<BGroupView*>(fPane))
        .Add(paneBar).Add(searchBar).Add(mk::Scroll("locations scroll", fTable), 1);

    fDivider = new Divider();
    BLayoutBuilder::Group<>(this).Add(fPane).Add(fDivider).Add(fMain, 1);
    SetTablet(false);
    FillTable();
}

MobileView::~MobileView() = default;

void MobileView::AttachedToWindow()
{
    BGroupView::AttachedToWindow();
    for (BControl* control : std::initializer_list<BControl*>{fOpenLocations, fLocateTop, fUnitsTop,
            fRefresh, fMoreTop, fLocate, fUnits, fMore, fBack, fEdit})
        control->SetTarget(this);
    fTable->SetTarget(this);
    fSearch->SetTarget(BMessenger(this));
}

void MobileView::FrameResized(float width, float height)
{
    BGroupView::FrameResized(width, height);
    UpdateForm();
}

void MobileView::UpdateForm()
{
    // The same rule as the other Mobile Kit applications (airCal, Summit):
    // a tablet has room for 15 touch targets across and 9 down. Measure the
    // window: a layout narrower than its minimum keeps this view at that
    // minimum, so the view's own frame cannot show a tablet becoming a phone.
    BRect bounds = Window() != nullptr ? Window()->Bounds() : Bounds();
    bool tablet = bounds.Width() + 1 >= 15 * mk::TargetSize() && bounds.Height() + 1 >= 9 * mk::TargetSize();
    if (tablet != fTablet) SetTablet(tablet);
}

void MobileView::SetTablet(bool tablet)
{
    fTablet = tablet;
    if (tablet) {
        // Narrow enough that a tablet's minimum width stays below 15 targets.
        const float width = ceilf(mk::TargetSize() * 6.5f);
        fPane->SetExplicitMinSize(BSize(width, B_SIZE_UNSET));
        fPane->SetExplicitMaxSize(BSize(width, B_SIZE_UNLIMITED));
    } else {
        fPane->SetExplicitMinSize(BSize(B_SIZE_UNSET, B_SIZE_UNSET));
        fPane->SetExplicitMaxSize(BSize(B_SIZE_UNSET, B_SIZE_UNSET));
    }
    for (BView* view : std::initializer_list<BView*>{fDivider, fLocateTop, fUnitsTop, fMoreTop})
        ShowView(view, tablet);
    for (BView* view : std::initializer_list<BView*>{fBack, fOpenLocations, fBottomBar})
        ShowView(view, !tablet);
    ShowView(fPane, tablet || fLocationsShown);
    ShowView(fMain, tablet || !fLocationsShown);
    UpdateTitle();
}

void MobileView::ShowLocations(bool show, bool focusSearch)
{
    fLocationsShown = show;
    if (!fTablet) {
        ShowView(fPane, show);
        ShowView(fMain, !show);
    }
    BTextView* field = fSearch->TextView();
    if (!show) {
        SetEditing(false);
        if (field->IsFocus()) field->MakeFocus(false);
    } else if (focusSearch) field->MakeFocus(true);
}

void MobileView::Dismiss()
{
    if (fSheet.IsValid()) fSheet.SendMessage(B_QUIT_REQUESTED);
    fSheet = BMessenger();
    ShowLocations(false);
}

void MobileView::SetEditing(bool editing)
{
    fTable->SetEditing(editing);
    fEdit->SetLabel(editing ? "Done" : "Edit");
}

void MobileView::UpdateTitle()
{
    // A phone's bar has room for the city; a tablet's for the region too.
    std::string title = fName.empty() ? "Weather" : fTablet ? fName : SplitName(fName).first;
    fTitle->SetTitle(title.c_str());
}

void MobileView::SetState(const ScreenState& state, bool panel)
{
    fForecast->SetState(state);
    fPanel = panel;
    fName = state.location.Valid() ? state.location.name : "";
    UpdateTitle();
    fUnits->Select(state.fahrenheit ? 1 : 0);
    fUnitsTop->Select(state.fahrenheit ? 1 : 0);
    SetBusy(state.busy);
    if (state.following != fFollowing || state.consent != fConsent) {
        fFollowing = state.following;
        fConsent = state.consent;
        FillTable();
    }
}

void MobileView::SetBusy(bool busy)
{
    if (busy == fBusy) return;
    fBusy = busy;
    // Requests report no progress, so the line creeps on, as Safari's did,
    // and goes when the answer arrives.
    fProgressRunner.reset();
    fProgress = busy ? .08f : -1;
    fTopBar->SetProgress(fProgress);
    if (busy && Looper() != nullptr) {
        BMessage tick(kProgressTick);
        fProgressRunner.reset(new BMessageRunner(BMessenger(this), &tick, 120000));
    }
}

void MobileView::SetLocations(const std::vector<Location>& saved, const std::vector<Location>& found,
    const std::string& searchStatus, int selected, bool searching)
{
    fSaved = saved;
    fFound = found;
    fSearchStatus = searchStatus;
    fSelected = selected;
    fSearching = searching;
    FillTable();
}

void MobileView::FillTable()
{
    fTable->RemoveRows();
    auto header = [this](const char* title) {
        auto row = new mk::TableRow(title);
        row->SetHeader(true);
        fTable->AddItem(row);
    };
    if (fSearching) {
        header("Search results");
        if (fFound.empty()) {
            auto row = new mk::TableRow(fSearchStatus.c_str());
            row->SetGlyph(mk::B_GLYPH_SEARCH);
            fTable->AddItem(row);
        }
        for (size_t i = 0; i < fFound.size(); ++i) {
            auto name = SplitName(fFound[i].name);
            auto pick = new BMessage(kPickResult);
            pick->AddInt32("location", i);
            auto row = new mk::TableRow(name.first.c_str(), name.second.c_str(), pick);
            row->SetGlyph(mk::B_GLYPH_ADD);
            fTable->AddItem(row);
        }
    }
    header("Your location");
    {
        // Short enough for a tablet's sidebar.
        const char* detail = fFollowing ? "Following, from your IP address"
            : fConsent ? "Approximate, from your IP address" : "Approximate; asks first";
        auto row = new mk::TableRow("My location", detail, new BMessage(kPickLocate));
        row->SetGlyph(mk::B_GLYPH_GLOBE);
        if (fFollowing) row->SetAccessory(mk::B_ROW_CHECK);
        fTable->AddItem(row);
    }
    if (!fSaved.empty()) header("Saved locations");
    for (size_t i = 0; i < fSaved.size(); ++i) {
        auto name = SplitName(fSaved[i].name);
        auto pick = new BMessage(kPickSaved);
        pick->AddInt32("location", i);
        auto row = new mk::TableRow(name.first.c_str(), name.second.c_str(), pick);
        auto remove = new BMessage(kPickRemove);
        remove->AddInt32("location", i);
        row->SetDeleteMessage(remove);
        if (int(i) == fSelected) row->SetAccessory(mk::B_ROW_CHECK);
        fTable->AddItem(row);
    }
    if (fSaved.empty()) SetEditing(false);
    ShowView(fEdit, !fSaved.empty());
}

int32 MobileView::LocationRows() const
{
    return fTable->CountItems();
}

void MobileView::OpenMore()
{
    if (fSheet.IsValid()) return;
    auto sheet = new mk::ActionSheet(Window(), "Weather");
    sheet->AddAction(fPanel ? "Turn off auxiliary display" : "Show on auxiliary display", BMessage(kPanel));
    if (fConsent) sheet->AddAction("Revoke location permission", BMessage(kForget), mk::B_ACTION_DESTRUCTIVE);
    sheet->AddAction("About Weather", BMessage(B_ABOUT_REQUESTED));
    fSheet = BMessenger(sheet);
    sheet->Open();
}

void MobileView::MessageReceived(BMessage* message)
{
    auto location = [message] { return message->GetInt32("location", -1); };
    auto post = [](uint32 what, int32 index) {
        BMessage request(what);
        request.AddInt32("index", index);
        be_app->PostMessage(&request);
    };
    switch (message->what) {
        case kRefresh:
        case kLocate:
            be_app->PostMessage(message->what);
            break;
        case kUnitsPicked: {
            BMessage units(kUnits);
            units.AddBool("fahrenheit", message->GetInt32("index", 0) == 1);
            be_app->PostMessage(&units);
            break;
        }
        case kOpenLocations: ShowLocations(true); break;
        case kCloseLocations: ShowLocations(false); break;
        case kEdit: SetEditing(!fTable->IsEditing()); break;
        case kMore: OpenMore(); break;
        case kProgressTick:
            if (fBusy && !IsHidden()) {
                fProgress += (.9f - fProgress) * .06f;
                fTopBar->SetProgress(fProgress);
            }
            break;
        case kSearchTyped: {
            // Search after a pause, not on every key: the provider is free.
            fQuery = Trim(message->GetString("text", ""));
            fSearchRunner.reset();
            if (fQuery.empty()) {
                fLastQuery.clear();
                be_app->PostMessage(kClearSearch);
                break;
            }
            BMessage fire(kSearchFire);
            fire.AddInt32("token", ++fSearchToken);
            fSearchRunner.reset(new BMessageRunner(BMessenger(this), &fire, kSearchDelay, 1));
            break;
        }
        case kSearchFire:
            if (message->GetInt32("token", 0) == fSearchToken && fQuery != fLastQuery) {
                fLastQuery = fQuery;
                BMessage search(kSearch);
                search.AddString("query", fQuery.c_str());
                be_app->PostMessage(&search);
            }
            break;
        case kPickResult:
            post(kUse, location());
            fSearch->SetText("");
            fQuery.clear();
            fLastQuery.clear();
            be_app->PostMessage(kClearSearch);
            if (!fTablet) ShowLocations(false);
            break;
        case kPickSaved:
            // Choosing the city on show again only goes back to it.
            if (location() != fSelected || fFollowing) post(kSelect, location());
            if (!fTablet) ShowLocations(false);
            break;
        case kPickLocate:
            be_app->PostMessage(kLocate);
            if (!fTablet) ShowLocations(false);
            break;
        case kPickRemove: post(kRemove, location()); break;
        default: BGroupView::MessageReceived(message);
    }
}
}
