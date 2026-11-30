#ifndef IN_MEMORY_AI_STUDY_CACHE_SERVICE_H
#define IN_MEMORY_AI_STUDY_CACHE_SERVICE_H

#include <map>
#include <string>
#include <vector>
#include "../../Application/Services/ai_study_cache_service.h"

class InMemoryAiStudyCacheService : public IAiStudyCacheService {
	public:
		void SetSitting(
			int deckId,
			const std::string& deckName,
			const std::vector<AiQuestion>& questions
		) override {
			Sitting sitting;
			sitting.deckName = deckName;
			sitting.questions = questions;
			this->sittings[deckId] = sitting;
		}

		bool HasUnanswered(int deckId) const override {
			const Sitting* sitting = this->Find(deckId);
			if (sitting == nullptr || sitting->questions.empty()) {
				return false;
			}
			return sitting->correct + sitting->wrong < static_cast<int>(sitting->questions.size());
		}

		const std::string& GetDeckName(int deckId) const override {
			const Sitting* sitting = this->Find(deckId);
			if (sitting == nullptr) {
				return EmptyName();
			}
			return sitting->deckName;
		}

		const std::vector<AiQuestion>& GetQuestions(int deckId) const override {
			const Sitting* sitting = this->Find(deckId);
			if (sitting == nullptr) {
				return EmptyQuestions();
			}
			return sitting->questions;
		}

		bool RecordGrade(int deckId, bool gotIt) override {
			Sitting* sitting = this->Find(deckId);
			if (sitting == nullptr || sitting->questions.empty()) {
				return false;
			}
			if (sitting->correct + sitting->wrong >= static_cast<int>(sitting->questions.size())) {
				return false;
			}
			if (gotIt) {
				sitting->correct += 1;
			} else {
				sitting->wrong += 1;
			}
			return true;
		}

		int GetCorrect(int deckId) const override {
			const Sitting* sitting = this->Find(deckId);
			return sitting == nullptr ? 0 : sitting->correct;
		}

		int GetWrong(int deckId) const override {
			const Sitting* sitting = this->Find(deckId);
			return sitting == nullptr ? 0 : sitting->wrong;
		}

		void Clear(int deckId) override {
			this->sittings.erase(deckId);
		}

	private:
		struct Sitting {
			std::string deckName;
			std::vector<AiQuestion> questions;
			int correct = 0;
			int wrong = 0;
		};

		std::map<int, Sitting> sittings;

		Sitting* Find(int deckId) {
			auto found = this->sittings.find(deckId);
			return found == this->sittings.end() ? nullptr : &found->second;
		}

		const Sitting* Find(int deckId) const {
			auto found = this->sittings.find(deckId);
			return found == this->sittings.end() ? nullptr : &found->second;
		}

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
