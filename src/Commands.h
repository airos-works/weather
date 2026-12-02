#pragma once
#include <SupportDefs.h>

namespace weather {
// Requests handled by the application, from the desktop and touch layouts.
// kSelect, kUse and kRemove carry the location's "index".
constexpr uint32 kLocate = 'loca', kLocations = 'locs', kSearch = 'srch';
constexpr uint32 kUse = 'useL', kSelect = 'selL', kRemove = 'remL';
constexpr uint32 kRefresh = 'refr', kPanel = 'pnel', kForget = 'frgt';
// kUnits toggles, or sets "fahrenheit" when the message has it.
constexpr uint32 kUnits = 'unit';
// Empties the search results (the touch layout's search field was cleared).
constexpr uint32 kClearSearch = 'clrS';
// The main window entered or left the touch layout ("mobile").
constexpr uint32 kPresentation = 'pres';

// Sent to the main window by the application.
constexpr uint32 kShowLocations = 'shLc';	// touch layout: Locations, or "show" false
constexpr uint32 kToast = 'tost';			// touch layout: confirm "text"
}
