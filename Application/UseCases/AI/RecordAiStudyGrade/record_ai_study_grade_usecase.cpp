#include "record_ai_study_grade_usecase.h"

RecordAiStudyGradeResponse RecordAiStudyGradeUseCase::Execute(
	const RecordAiStudyGradeRequest& request
) {
	RecordAiStudyGradeResponse response;
	response.success = this->aiStudyCacheService.RecordGrade(request.deckId, request.gotIt);

	const int correct = this->aiStudyCacheService.GetCorrect(request.deckId);
	const int wrong = this->aiStudyCacheService.GetWrong(request.deckId);
	const int answered = correct + wrong;
	const std::vector<AiQuestion>& questions = this->aiStudyCacheService.GetQuestions(request.deckId);
	response.correct = correct;
	response.wrong = wrong;
	response.percentage = answered == 0 ? 0.0 : static_cast<double>(correct) / answered;
	response.complete = !questions.empty() && answered >= static_cast<int>(questions.size());
	return response;
}
