#ifndef AI_STUDY_CACHE_SERVICE_H
#define AI_STUDY_CACHE_SERVICE_H

#include <string>
#include <vector>
#include "../../DomainModels/ai_question.h"

class IAiStudyCacheService {
	public:
		virtual ~IAiStudyCacheService() = default;

		virtual void SetSitting(
			int deckId,
			const std::string& deckName,
			const std::vector<AiQuestion>& questions
		) = 0;
		virtual bool HasUnanswered(int deckId) const = 0;
		virtual const std::string& GetDeckName(int deckId) const = 0;
		virtual const std::vector<AiQuestion>& GetQuestions(int deckId) const = 0;
		virtual bool RecordGrade(int deckId, bool gotIt) = 0;
		virtual int GetCorrect(int deckId) const = 0;
		virtual int GetWrong(int deckId) const = 0;
		virtual void Clear(int deckId) = 0;
};

#endif
