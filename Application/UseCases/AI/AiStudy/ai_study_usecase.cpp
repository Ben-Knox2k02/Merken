#include "ai_study_usecase.h"
#include "../../../../DomainModels/ai_prompt.h"
#include <optional>
#include <string>

namespace {

void CopyQuestions(AiStudyResponse& response, const std::vector<AiQuestion>& questions) {
	for (const AiQuestion& question : questions) {
		response.questions.push_back(AiQuestionResponse{
			.cardId = question.GetCardId(),
			.type = question.GetType() == AiQuestionType::FillIn
				? AiQuestionTypeResponse::FillIn
				: AiQuestionTypeResponse::Sentence,
			.text = question.GetText(),
			.back = question.GetBack()
		});
	}
}

void CopyProgress(AiStudyResponse& response, const IAiStudyCacheService& cache, int deckId) {
	response.correct = cache.GetCorrect(deckId);
	response.wrong = cache.GetWrong(deckId);
	response.answered = response.correct + response.wrong;
}

}

AiStudyResponse AiStudyUseCase::Execute(const AiStudyRequest& request) {
	AiStudyResponse response;
	response.success = false;

	std::optional<Deck> deck = this->deckRepository.GetDeck(request.deckId);
	if (!deck.has_value() || deck->GetCards().empty()) {
		this->aiStudyCacheService.Clear(request.deckId);
		if (deck.has_value()) {
			response.deckName = deck->GetName();
		}
		return response;
	}

	response.deckName = deck->GetName();
	if (this->aiStudyCacheService.HasUnanswered(request.deckId)) {
		CopyQuestions(response, this->aiStudyCacheService.GetQuestions(request.deckId));
		CopyProgress(response, this->aiStudyCacheService, request.deckId);
		response.success = true;
		return response;
	}

	const AppSettings settings = this->appSettingsService.GetSettings();
	const bool useGrok = settings.aiProvider == AiProvider::Grok;
	const std::string apiKey = useGrok ? settings.grokApiKey : settings.aiApiKey;
	const AiPrompt prompt = AiPrompt::Build(*deck);
	const std::string reply = useGrok
		? this->grokApiService.GenerateResponse(prompt.GetText(), apiKey)
		: this->geminiApiService.GenerateResponse(prompt.GetText(), apiKey);
	const std::vector<AiQuestion> questions = AiQuestion::ParseMultiple(reply, deck->GetCards());
	if (questions.empty()) {
		this->aiStudyCacheService.Clear(request.deckId);
		return response;
	}

	this->aiStudyCacheService.SetSitting(request.deckId, deck->GetName(), questions);
	CopyQuestions(response, questions);
	response.success = true;
	return response;
}
