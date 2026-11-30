#include "doctest/doctest.h"
#include "../../DomainModels/app_settings.h"

TEST_CASE("AppSettings defaults to empty keys") {
	AppSettings settings;
	CHECK(settings.calendarApiKey.empty());
	CHECK(settings.calendarRefreshToken.empty());
	CHECK(settings.calendarTokenExpiresAt == 0);
	CHECK(settings.aiApiKey.empty());
	CHECK(settings.grokApiKey.empty());
	CHECK(settings.aiProvider.empty());
}

TEST_CASE("AppSettings stores API keys") {
	AppSettings settings;
	settings.calendarApiKey = "cal-key";
	settings.aiApiKey = "ai-key";
	settings.grokApiKey = "grok-key";
	settings.aiProvider = AiProvider::Grok;
	CHECK(settings.calendarApiKey == "cal-key");
	CHECK(settings.aiApiKey == "ai-key");
	CHECK(settings.grokApiKey == "grok-key");
	CHECK(settings.aiProvider == AiProvider::Grok);
}
