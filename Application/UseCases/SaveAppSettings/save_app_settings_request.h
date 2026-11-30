#ifndef SAVE_APP_SETTINGS_REQUEST_H
#define SAVE_APP_SETTINGS_REQUEST_H

#include <string>

struct SaveAppSettingsRequest {
	std::string calendarApiKey;
	std::string aiApiKey;
	std::string grokApiKey;
	std::string aiProvider;
};

#endif
