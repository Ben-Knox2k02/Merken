#ifndef FAKE_AI_STUDY_CACHE_SERVICE_H
#define FAKE_AI_STUDY_CACHE_SERVICE_H

#include <map>
#include <string>
#include <vector>
#include "../../Application/Services/ai_study_cache_service.h"

class FakeAiStudyCacheService : public IAiStudyCacheService {
	public:
		struct Sitting {
			std::string deckName;
			std::vector<AiQuestion> questions;
			int correct = 0;
			int wrong = 0;
		};

		std::map<int, Sitting> sittings;
		int setCount = 0;
		int clearCount = 0;
		int recordCount = 0;

		void SetSitting(
			int deckId,
			const std::string& deckName,
			const std::vector<AiQuestion>& questions
		) override {
			Sitting sitting;
			sitting.deckName = deckName;
			sitting.questions = questions;
			this->sittings[deckId] = sitting;
			this->setCount += 1;
		}

		bool HasUnanswered(int deckId) const override {
			auto found = this->sittings.find(deckId);
			if (found == this->sittings.end() || found->second.questions.empty()) {
				return false;
			}
			const int answered = found->second.correct + found->second.wrong;
			return answered < static_cast<int>(found->second.questions.size());
		}

		const std::string& GetDeckName(int deckId) const override {
			auto found = this->sittings.find(deckId);
			if (found == this->sittings.end()) {
				return EmptyName();
			}
			return found->second.deckName;
		}

		const std::vector<AiQuestion>& GetQuestions(int deckId) const override {
			auto found = this->sittings.find(deckId);
			if (found == this->sittings.end()) {
				return EmptyQuestions();
			}
			return found->second.questions;
		}

		bool RecordGrade(int deckId, bool gotIt) override {
			this->recordCount += 1;
			auto found = this->sittings.find(deckId);
			if (found == this->sittings.end() || found->second.questions.empty()) {
				return false;
			}
			Sitting& sitting = found->second;
			if (sitting.correct + sitting.wrong >= static_cast<int>(sitting.questions.size())) {
				return false;
			}
			if (gotIt) {
				sitting.correct += 1;
			} else {
				sitting.wrong += 1;
			}
			return true;
		}

		int GetCorrect(int deckId) const override {
			auto found = this->sittings.find(deckId);
			return found == this->sittings.end() ? 0 : found->second.correct;
		}

		int GetWrong(int deckId) const override {
			auto found = this->sittings.find(deckId);
			return found == this->sittings.end() ? 0 : found->second.wrong;
		}

		void Clear(int deckId) override {
			this->sittings.erase(deckId);
			this->clearCount += 1;
		}

	private:
		static const std::string& EmptyName() {
			static const std::string empty;
			return empty;
		}

		static const std::vector<AiQuestion>& EmptyQuestions() {
			static const std::vector<AiQuestion> empty;
			return empty;
		}
};

#endif
