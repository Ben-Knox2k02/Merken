#ifndef APP_SETTINGS_H
#define APP_SETTINGS_H

#include <string>

struct AiProvider {
	static constexpr const char* Gemini = "gemini";
	static constexpr const char* Grok = "grok";
};

struct AppSettings {
	std::string calendarApiKey;
	std::string calendarRefreshToken;
	long long calendarTokenExpiresAt = 0;
	std::string aiApiKey;
	std::string grokApiKey;
	std::string aiProvider;
	std::string theme;
};

#endif
