#ifndef COMPOSITION_ROOT_H
#define COMPOSITION_ROOT_H

#include <string>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>

// wxWidgets defines `_` for translations; Boost.DI uses `_` as a type.
#ifdef _
#pragma push_macro("_")
#undef _
#define MERKEN_RESTORE_WX_UNDERSCORE
#endif
#include <boost/di.hpp>
#ifdef MERKEN_RESTORE_WX_UNDERSCORE
#pragma pop_macro("_")
#undef MERKEN_RESTORE_WX_UNDERSCORE
#endif

#include "../Application/Repositories/deck_repository.h"
#include "../Application/Repositories/event_repository.h"
#include "../Application/Repositories/daily_progress_repository.h"
#include "../Application/Repositories/user_profile_repository.h"
#include "../Application/Services/calendar_api_service.h"
#include "../Application/Services/ai_api_service.h"
#include "../Application/Services/app_settings_service.h"
#include "../Application/Services/date_provider_service.h"
#include "../Application/Services/ai_study_cache_service.h"
#include "../Application/Services/http_client.h"
#include "../Application/Services/calendar_auth_service.h"
#include "../Application/Services/browser_launcher.h"
#include "../Application/Services/loopback_receiver.h"
#include "../Application/Services/clock_service.h"

#include "../Infrastructure/Persistence/DatabaseContext/database_context.h"
#include "../Infrastructure/Persistence/Deck/deck_repository.h"
#include "../Infrastructure/Persistence/Calendar/event_repository.h"
#include "../Infrastructure/Persistence/DailyProgress/daily_progress_repository.h"
#include "../Infrastructure/Persistence/UserProfile/user_profile_repository.h"
#include "../Infrastructure/GoogleCalendar/google_calendar_service.h"
#include "../Infrastructure/GeminiApi/gemini_api_service.h"
#include "../Infrastructure/GrokApi/grok_api_service.h"
#include "../Infrastructure/AppSettings/app_settings_service.h"
#include "../Infrastructure/DateProvider/date_provider_service.h"
#include "../Infrastructure/AiStudyCache/in_memory_ai_study_cache_service.h"
#include "../Infrastructure/Http/wx_http_client.h"
#include "../Infrastructure/GoogleAuth/google_auth_service.h"
#include "../Infrastructure/GoogleAuth/google_client_config.h"
#include "../Infrastructure/Platform/windows_browser_launcher.h"
#include "../Infrastructure/Platform/winsock_loopback_receiver.h"
#include "../Infrastructure/Platform/system_clock_service.h"

namespace di = boost::di;

inline constexpr const char* kDatabaseFileName = "merken.db";

// wires service interfaces to their Infrastructure implementations as app-lifetime singletons
inline auto MakeInjector() {
	const wxString executablePath = wxStandardPaths::Get().GetExecutablePath();
	const std::string clientConfigPath = FindGoogleClientConfigPath(
		executablePath.ToStdString(),
		wxGetCwd().ToStdString()
	);

	return di::make_injector(
		di::bind<DatabaseContext>().in(di::singleton).to<DatabaseContext>(std::string{kDatabaseFileName}),
		di::bind<IDeckRepository>().to<DeckRepository>().in(di::singleton),
		di::bind<IEventRepository>().to<EventRepository>().in(di::singleton),
		di::bind<IDailyProgressRepository>().to<DailyProgressRepository>().in(di::singleton),
		di::bind<IUserProfileRepository>().to<UserProfileRepository>().in(di::singleton),
		di::bind<IHttpClient>().to<WxHttpClient>().in(di::singleton),
		di::bind<ICalendarAPIService>().to<GoogleCalendarService>().in(di::singleton),
		di::bind<IGeminiApiService>().to<GeminiApiService>().in(di::singleton),
		di::bind<IGrokApiService>().to<GrokApiService>().in(di::singleton),
		di::bind<IAppSettingsService>().to<AppSettingsService>().in(di::singleton),
		di::bind<IDateProviderService>().to<DateProviderService>().in(di::singleton),
		di::bind<IAiStudyCacheService>().to<InMemoryAiStudyCacheService>().in(di::singleton),
		// A named local would be stored by reference and would die when MakeInjector returns.
		di::bind<GoogleClientConfig>().to(LoadGoogleClientConfig(clientConfigPath)),
		di::bind<IBrowserLauncher>().to<WindowsBrowserLauncher>().in(di::singleton),
		di::bind<ILoopbackReceiver>().to<WinsockLoopbackReceiver>().in(di::singleton),
		di::bind<IClockService>().to<SystemClockService>().in(di::singleton),
		di::bind<ICalendarAuthService>().to<GoogleAuthService>().in(di::singleton)
	);
}

#endif
