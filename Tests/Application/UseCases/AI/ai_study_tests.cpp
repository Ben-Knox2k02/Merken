#include "doctest/doctest.h"
#include "../../../../Application/UseCases/AI/AiStudy/ai_study_usecase.h"
#include "../../../../DomainModels/ai_prompt.h"
#include "../../../Fakes/fake_ai_api_service.h"
#include "../../../Fakes/fake_ai_study_cache_service.h"
#include "../../../Fakes/fake_app_settings_service.h"
#include "../../../Fakes/fake_deck_repository.h"

TEST_CASE("AiStudyUseCase generates the question list in one call and caches it") {
	FakeDeckRepository deckRepository;
	const int deckId = deckRepository.SeedDeck("Spanish");
	deckRepository.SeedCard(deckId, "Hola", "Hello");
	deckRepository.SeedCard(deckId, "Adios", "Goodbye");
	FakeAiApiService aiApi;
	aiApi.reply =
		"1. fill-in | ___ means hello. | hola\n"
		"2. sentence | What Spanish word means goodbye? | adios\n";
	FakeGrokApiService grokApi;
	FakeAppSettingsService appSettings;
	appSettings.settings.aiApiKey = "ai-key";
	appSettings.settings.grokApiKey = "grok-key";
	appSettings.settings.calendarApiKey = "cal-key";
	FakeAiStudyCacheService cache;
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest request;
	request.deckId = deckId;

	AiStudyResponse response = useCase.Execute(request);

	CHECK(response.success);
	CHECK(response.deckName == "Spanish");
	REQUIRE(response.questions.size() == 2);
	CHECK(response.questions[0].type == AiQuestionTypeResponse::FillIn);
	CHECK(response.questions[0].text == "___ means hello.");
	CHECK(response.questions[0].back == "hola");
	CHECK(response.questions[1].type == AiQuestionTypeResponse::Sentence);
	CHECK(response.questions[1].text == "What Spanish word means goodbye?");
	CHECK(response.questions[1].back == "adios");
	CHECK(aiApi.generateCount == 1);
	CHECK(aiApi.lastApiKey == "ai-key");
	CHECK(grokApi.generateCount == 0);
	CHECK(aiApi.lastPrompt == AiPrompt::Build(*deckRepository.GetDeck(deckId)).GetText());
	CHECK(cache.setCount == 1);
	CHECK(cache.GetDeckName(deckId) == "Spanish");
	REQUIRE(cache.GetQuestions(deckId).size() == 2);
	CHECK(cache.GetQuestions(deckId)[0].GetType() == AiQuestionType::FillIn);
	CHECK(cache.GetCorrect(deckId) == 0);
	CHECK(cache.GetWrong(deckId) == 0);
	CHECK(cache.clearCount == 0);
}

TEST_CASE("AiStudyUseCase returns failure when the deck is missing") {
	FakeDeckRepository deckRepository;
	FakeAiApiService aiApi;
	FakeGrokApiService grokApi;
	FakeAppSettingsService appSettings;
	FakeAiStudyCacheService cache;
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest request;
	request.deckId = 99;

	AiStudyResponse response = useCase.Execute(request);

	CHECK_FALSE(response.success);
	CHECK(response.deckName.empty());
	CHECK(response.questions.empty());
	CHECK(aiApi.generateCount == 0);
	CHECK(grokApi.generateCount == 0);
	CHECK(cache.setCount == 0);
	CHECK(cache.clearCount == 1);
}

TEST_CASE("AiStudyUseCase returns failure when the deck has no cards") {
	FakeDeckRepository deckRepository;
	const int deckId = deckRepository.SeedDeck("Spanish");
	FakeAiApiService aiApi;
	FakeGrokApiService grokApi;
	FakeAppSettingsService appSettings;
	appSettings.settings.aiApiKey = "ai-key";
	FakeAiStudyCacheService cache;
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest request;
	request.deckId = deckId;

	AiStudyResponse response = useCase.Execute(request);

	CHECK_FALSE(response.success);
	CHECK(response.deckName == "Spanish");
	CHECK(response.questions.empty());
	CHECK(aiApi.generateCount == 0);
	CHECK(grokApi.generateCount == 0);
	CHECK(cache.clearCount == 1);
}

TEST_CASE("AiStudyUseCase returns failure when Gemini returns an empty reply") {
	FakeDeckRepository deckRepository;
	const int deckId = deckRepository.SeedDeck("Spanish");
	deckRepository.SeedCard(deckId, "Hola", "Hello");
	FakeAiApiService aiApi;
	aiApi.reply = "";
	FakeGrokApiService grokApi;
	FakeAppSettingsService appSettings;
	appSettings.settings.aiApiKey = "ai-key";
	FakeAiStudyCacheService cache;
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest request;
	request.deckId = deckId;

	AiStudyResponse response = useCase.Execute(request);

	CHECK_FALSE(response.success);
	CHECK(response.deckName == "Spanish");
	CHECK(response.questions.empty());
	CHECK(aiApi.generateCount == 1);
	CHECK(grokApi.generateCount == 0);
	CHECK(cache.setCount == 0);
	CHECK(cache.clearCount == 1);
}

TEST_CASE("AiStudyUseCase calls Grok with the Grok key when Grok is selected") {
	FakeDeckRepository deckRepository;
	const int deckId = deckRepository.SeedDeck("Spanish");
	deckRepository.SeedCard(deckId, "Hola", "Hello");
	FakeAiApiService aiApi;
	FakeGrokApiService grokApi;
	grokApi.reply =
		"1. fill-in | ___ means hello. | hola\n";
	FakeAppSettingsService appSettings;
	appSettings.settings.aiApiKey = "gemini-key";
	appSettings.settings.grokApiKey = "grok-key";
	appSettings.settings.aiProvider = AiProvider::Grok;
	FakeAiStudyCacheService cache;
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest request;
	request.deckId = deckId;

	AiStudyResponse response = useCase.Execute(request);

	CHECK(response.success);
	CHECK(aiApi.generateCount == 0);
	CHECK(grokApi.generateCount == 1);
	CHECK(grokApi.lastApiKey == "grok-key");
	CHECK(grokApi.lastPrompt == AiPrompt::Build(*deckRepository.GetDeck(deckId)).GetText());
}

TEST_CASE("AiStudyUseCase fails when the selected Grok key is empty") {
	FakeDeckRepository deckRepository;
	const int deckId = deckRepository.SeedDeck("Spanish");
	deckRepository.SeedCard(deckId, "Hola", "Hello");
	FakeAiApiService aiApi;
	FakeGrokApiService grokApi;
	grokApi.reply = "";
	FakeAppSettingsService appSettings;
	appSettings.settings.aiApiKey = "gemini-key";
	appSettings.settings.aiProvider = AiProvider::Grok;
	FakeAiStudyCacheService cache;
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest request;
	request.deckId = deckId;

	AiStudyResponse response = useCase.Execute(request);

	CHECK_FALSE(response.success);
	CHECK(aiApi.generateCount == 0);
	CHECK(grokApi.generateCount == 1);
	CHECK(grokApi.lastApiKey.empty());
	CHECK(cache.clearCount == 1);
}

TEST_CASE("AiStudyUseCase reuses an unfinished batch for that deck and does not call AI") {
	FakeDeckRepository deckRepository;
	const int spanishId = deckRepository.SeedDeck("Spanish");
	deckRepository.SeedCard(spanishId, "Hola", "Hello");
	deckRepository.SeedCard(spanishId, "Adios", "Goodbye");
	const int frenchId = deckRepository.SeedDeck("French");
	deckRepository.SeedCard(frenchId, "Bonjour", "Hello");
	FakeAiApiService aiApi;
	aiApi.reply = "1. sentence | What does hola mean? | hello\n";
	FakeGrokApiService grokApi;
	FakeAppSettingsService appSettings;
	appSettings.settings.aiApiKey = "ai-key";
	FakeAiStudyCacheService cache;
	cache.SetSitting(spanishId, "Spanish", {
		AiQuestion(7, AiQuestionType::FillIn, "___ means hello.", "hola"),
		AiQuestion(8, AiQuestionType::Sentence, "What Spanish word means goodbye?", "adios")
	});
	cache.RecordGrade(spanishId, true);
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest spanish;
	spanish.deckId = spanishId;
	AiStudyResponse resumed = useCase.Execute(spanish);

	CHECK(resumed.success);
	REQUIRE(resumed.questions.size() == 2);
	CHECK(resumed.questions[1].text == "What Spanish word means goodbye?");
	CHECK(resumed.answered == 1);
	CHECK(resumed.correct == 1);
	CHECK(resumed.wrong == 0);
	CHECK(aiApi.generateCount == 0);
	CHECK(grokApi.generateCount == 0);
	CHECK(cache.setCount == 1);

	AiStudyRequest french;
	french.deckId = frenchId;
	AiStudyResponse generated = useCase.Execute(french);

	CHECK(generated.success);
	CHECK(aiApi.generateCount == 1);
	CHECK(cache.HasUnanswered(spanishId));
	CHECK(cache.GetQuestions(spanishId).size() == 2);
	CHECK(cache.HasUnanswered(frenchId));
}

TEST_CASE("AiStudyUseCase asks for a new batch after that deck is finished") {
	FakeDeckRepository deckRepository;
	const int deckId = deckRepository.SeedDeck("Spanish");
	deckRepository.SeedCard(deckId, "Hola", "Hello");
	FakeAiApiService aiApi;
	aiApi.reply = "1. sentence | What does hola mean? | hello\n";
	FakeGrokApiService grokApi;
	FakeAppSettingsService appSettings;
	appSettings.settings.aiApiKey = "ai-key";
	FakeAiStudyCacheService cache;
	cache.SetSitting(deckId, "Spanish", {
		AiQuestion(7, AiQuestionType::FillIn, "___ means hello.", "hola")
	});
	cache.RecordGrade(deckId, true);
	AiStudyUseCase useCase(deckRepository, aiApi, grokApi, appSettings, cache);

	AiStudyRequest request;
	request.deckId = deckId;
	AiStudyResponse response = useCase.Execute(request);

	CHECK(response.success);
	CHECK(response.answered == 0);
	CHECK(aiApi.generateCount == 1);
	CHECK(cache.setCount == 2);
	CHECK(cache.GetQuestions(deckId)[0].GetText() == "What does hola mean?");
}
