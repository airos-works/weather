#include "Render.h"
#include "Settings.h"
#include "Network.h"
#include <Application.h>
#include <Path.h>
#include <BitmapStream.h>
#include <File.h>
#include <TranslatorRoster.h>
#include <TranslationDefs.h>
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <unistd.h>
#include <sys/stat.h>
using namespace weather;
template<class Draw>void Snapshot(const char* path,int w,int h,Draw draw){
    auto b=new BBitmap(BRect(0,0,w-1,h-1),B_BITMAP_ACCEPTS_VIEWS,B_RGB32);
    assert(b->InitCheck()==B_OK);auto v=new BView(b->Bounds(),"test",B_FOLLOW_NONE,0);b->AddChild(v);
    assert(b->Lock());draw(v,b->Bounds());v->Sync();b->Unlock();
    BBitmapStream input(b);BFile output(path,B_WRITE_ONLY|B_CREATE_FILE|B_ERASE_FILE);
    assert(BTranslatorRoster::Default()->Translate(&input,nullptr,nullptr,&output,B_PNG_FORMAT)==B_OK);
}
void Render(const char* path,int w,int h,const ScreenState& s,const Artwork& art,bool compact,bool dark=false){
    Snapshot(path,w,h,[&](BView* v,BRect r){DrawWeather(v,r,s,art,compact,s.forecast.currentTime,PaletteFor(dark));});
}
// The touch layout's cards, the full scrolling height at this width.
void RenderMobile(const char* path,int w,int h,const ScreenState& s,const Artwork& art,bool dark=false){
    const float scale=MobileScale(w);
    h=std::max<float>(h,LayoutMobile(w,h,scale,s).height*scale);
    Snapshot(path,w,h,[&](BView* v,BRect r){DrawMobileWeather(v,r,s,art,s.forecast.currentTime,PaletteFor(dark),scale);});
}
void CheckMobileLayout(float width,float height,const ScreenState& s,bool stacked){
    const float scale=MobileScale(width);auto l=LayoutMobile(width,height,scale,s);
    assert(l.stacked==stacked);assert((l.current.Width()+1)*scale<=width);
    assert(l.current.Width()+1>=320-2*14);  // never narrower than a 320-unit phone's card
    for(BRect r:{l.current,l.rain,l.hourly,l.week,l.outside}){
        assert(r.left>=0 && (r.right+1)*scale<=width+.5f);assert(r.bottom<=l.height);
    }
    if(stacked)assert(l.rain.top>l.current.bottom && l.outside.top>l.week.bottom);
    else assert(l.rain.top==l.current.top && l.outside.top==l.week.top);
}
int main(int argc,char** argv){
    BApplication app("application/x-vnd.airos-WeatherTests");
    std::string dir="/tmp/weather-test-"+std::to_string(getpid());mkdir(dir.c_str(),0700);setenv("WEATHER_SETTINGS_DIR",dir.c_str(),1);
    Settings s;std::string error;assert(s.Load(error));assert(!s.consent && !s.asked && s.selected==-1);
    s.locations.push_back({"Hobart",-42.88,147.33,false});s.selected=0;s.consent=true;s.asked=true;s.follow=true;s.fahrenheit=true;
    s.cachedBody="{\"cached\":true}";s.cachedKey=s.locations[0].Key();s.cachedAt=1794724000;
    assert(s.Save(error));Settings copy;assert(copy.Load(error));assert(copy.consent && copy.follow && copy.fahrenheit && copy.locations.size()==1);
    assert(copy.locations[0].name=="Hobart");
    assert(copy.cachedBody==s.cachedBody && copy.cachedKey==s.cachedKey && copy.cachedAt==s.cachedAt);
    {std::ofstream bad(dir+"/settings");bad<<"broken settings";}
    Settings broken;assert(!broken.Load(error));assert(!broken.Save(error));
    {std::ifstream check(dir+"/settings");std::string text;getline(check,text);assert(text=="broken settings");}
    unlink((dir+"/settings").c_str());rmdir(dir.c_str());
    std::ifstream fixture("tests/forecast.json");std::string body((std::istreambuf_iterator<char>(fixture)),{});
    ScreenState state;assert(ParseForecast(body,state.forecast,error));state.forecast.fetched=state.forecast.currentTime;
    state.location={"Hobart, Tasmania",-42.88,147.33,false};Artwork art(BPath("resources/icons").Path());assert(art.Get(0)!=nullptr);
    Render("/tmp/weather-desktop.png",980,840,state,art,false);
    Render("/tmp/weather-desktop-dark.png",980,840,state,art,false,true);
    Render("/tmp/weather-narrow-light.png",420,1200,state,art,false);
    Render("/tmp/weather-narrow-dark.png",420,1200,state,art,false,true);
    Render("/tmp/weather-panel-dark.png",640,480,state,art,true,true);
    Render("/tmp/weather-panel.png",800,480,state,art,true);
    Render("/tmp/weather-panel-small.png",480,320,state,art,true);
    state.forecast.fetched-=7200;Render("/tmp/weather-panel-stale.png",800,480,state,art,true);
    state.forecast.fetched+=7200;
    // Touch layout: an upright phone, a tablet's forecast beside its sidebar,
    // and the first launch with no location. Widths are the window's pixels.
    // The font sets the scale until the window is too narrow for 320 units.
    assert(MobileScale(1000)==MobileScale(4000) && MobileScale(320)<=1 && MobileScale(280)<MobileScale(1000));
    CheckMobileLayout(280,500,state,true);CheckMobileLayout(320,568,state,true);
    CheckMobileLayout(360,640,state,true);CheckMobileLayout(390,844,state,true);
    CheckMobileLayout(1040,720,state,false);CheckMobileLayout(1600,1000,state,false);
    {auto approximate=state;approximate.location.approximate=true;approximate.status="Forecast service unavailable.";
     assert(LayoutMobile(390,844,MobileScale(390),approximate).current.top>LayoutMobile(390,844,MobileScale(390),state).current.top);
     approximate.busy=true;approximate.location.approximate=false;
     assert(LayoutMobile(390,844,MobileScale(390),approximate).current.top==LayoutMobile(390,844,MobileScale(390),state).current.top);}
    RenderMobile("/tmp/weather-mobile-phone.png",390,844,state,art);
    RenderMobile("/tmp/weather-mobile-phone-dark.png",390,844,state,art,true);
    RenderMobile("/tmp/weather-mobile-phone-small.png",320,568,state,art);
    RenderMobile("/tmp/weather-mobile-tablet.png",1040,720,state,art);
    {ScreenState empty;RenderMobile("/tmp/weather-mobile-empty.png",390,844,empty,art);}
    if(argc>1 && std::string(argv[1])=="--live"){
        error.clear();body=Fetch(ForecastURL(state.location),error);if(!error.empty())std::cerr<<error<<'\n';assert(error.empty());
        assert(ParseForecast(body,state.forecast,error));std::cout<<"Live forecast: "<<state.forecast.temperature<<" C, "<<state.forecast.hours.size()<<" hours\n";
        error.clear();body=Fetch(SearchURL("Hobart"),error);assert(error.empty());std::vector<Location> locations;
        assert(ParseLocations(body,locations,error));assert(!locations.empty());std::cout<<"Live geocoding: "<<locations.size()<<" matches\n";
    }
    std::cout<<"Native settings and rendering: all checks passed\n";
}
