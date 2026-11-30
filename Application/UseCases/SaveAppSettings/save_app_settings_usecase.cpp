#include "save_app_settings_usecase.h"

bool SaveAppSettingsUseCase::Execute(const SaveAppSettingsRequest& request) {
	AppSettings settings = this->appSettingsService.GetSettings();
	settings.calendarApiKey = request.calendarApiKey;
	settings.aiApiKey = request.aiApiKey;
	settings.grokApiKey = request.grokApiKey;
	settings.aiProvider = request.aiProvider == AiProvider::Grok ? AiProvider::Grok : AiProvider::Gemini;
	return this->appSettingsService.SaveSettings(settings);
}
