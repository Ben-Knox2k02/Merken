#include "ai_study_panel.h"
#include "centered_message.h"
#include "chevron_button.h"
#include "study_card.h"
#include "theme.h"
#include "mainframe.h"
#include "app.h"
#include <wx/statline.h>
#include "../../Application/UseCases/AI/AiStudy/ai_study_usecase.h"
#include "../../Application/UseCases/AI/RecordAiStudyGrade/record_ai_study_grade_usecase.h"
#include <algorithm>
#include <thread>

wxDECLARE_APP(App);

namespace {
wxString FormatPercent(double rate) {
	return wxString::Format("%.0f%%", rate * 100.0);
}

wxString TypeCaption(AiQuestionTypeResponse type) {
	return type == AiQuestionTypeResponse::FillIn ? "Fill in" : "Sentence";
}
}

AiStudyPanel::AiStudyPanel(wxWindow* parent, int deckId)
	: wxPanel(parent),
	  deckId(deckId),
	  currentIndex(0),
	  alive(std::make_shared<bool>(true)),
	  cardHost(nullptr),
	  answerVisible(false),
	  spreading(false),
	  spreadHostSize(0, 0) {
	this->SetBackgroundStyle(wxBG_STYLE_PAINT);
	this->SetDoubleBuffered(true);
	this->rootSizer = new wxBoxSizer(wxVERTICAL);

	const Theme& theme = Theme::Get();
	this->SetBackgroundColour(theme.color.window);
	this->header = new wxStaticText(
		this,
		wxID_ANY,
		"AI Study",
		wxDefaultPosition,
		wxDefaultSize,
		wxALIGN_CENTRE_HORIZONTAL
	);
	wxFont titleFont = this->header->GetFont();
	titleFont.SetPointSize(titleFont.GetPointSize() + 3);
	this->header->SetFont(titleFont);
	this->header->SetForegroundColour(theme.color.label);
	const wxSize backSize = ChevronButtonSize(this, wxString(L"\u2039"));
	this->backButton = new ChevronButton(this, wxString(L"\u2039"), backSize);
	const int leftPad = this->FromDIP(theme.size.cardPad);
	const int rightPad = this->FromDIP(theme.size.panelPad);
	wxBoxSizer* titleRow = new wxBoxSizer(wxHORIZONTAL);
	titleRow->Add(this->backButton, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, leftPad);
	titleRow->Add(this->header, 1, wxALIGN_CENTER);
	titleRow->AddSpacer(leftPad + backSize.GetWidth());
	this->rootSizer->AddSpacer(this->FromDIP(theme.size.panelPad));
	this->rootSizer->Add(titleRow, 0, wxEXPAND);
	this->rootSizer->AddSpacer(this->FromDIP(theme.space.sm));

	wxBoxSizer* body = new wxBoxSizer(wxVERTICAL);
	body->Add(new wxStaticLine(this, wxID_ANY), 0, wxEXPAND);

	this->cardHost = new wxPanel();
	this->cardHost->SetBackgroundStyle(wxBG_STYLE_PAINT);
	this->cardHost->Create(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxCLIP_CHILDREN);
	this->cardHost->SetBackgroundColour(theme.color.window);
	this->cardHost->Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
	this->cardHost->Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
		wxPaintDC dc(this->cardHost);
		dc.SetPen(*wxTRANSPARENT_PEN);
		dc.SetBrush(wxBrush(this->cardHost->GetBackgroundColour()));
		dc.DrawRectangle(this->cardHost->GetClientRect());
	});
	this->backCard = new StudyCard(this->cardHost);
	this->card = new StudyCard(this->cardHost);
	this->backCard->Hide();
	body->Add(this->cardHost, 1, wxEXPAND);

	this->scoreLabel = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
	body->Add(this->scoreLabel, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, 4);

	wxBoxSizer* gradeSizer = new wxBoxSizer(wxHORIZONTAL);
	this->showAnswerButton = new wxButton(this, wxID_ANY, "Show answer");
	this->gotItButton = new wxButton(this, wxID_ANY, "Got it");
	this->missedItButton = new wxButton(this, wxID_ANY, "Missed it");
	ApplyButtonPadding(this->showAnswerButton);
	ApplyButtonPadding(this->gotItButton);
	ApplyButtonPadding(this->missedItButton);
	gradeSizer->Add(this->showAnswerButton, 0, wxRIGHT, 8);
	gradeSizer->Add(this->gotItButton, 0, wxRIGHT, 8);
	gradeSizer->Add(this->missedItButton, 0);
	body->Add(gradeSizer, 0, wxALIGN_CENTER | wxALL, 10);

	this->statusLabel = new wxStaticText(this, wxID_ANY, wxEmptyString);
	body->Add(this->statusLabel, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 8);

	this->typeLabel = new wxStaticText(this, wxID_ANY, wxEmptyString);
	body->Add(this->typeLabel, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 4);

	this->startAgainButton = new wxButton(this, wxID_ANY, "Start test again");
	ApplyButtonPadding(this->startAgainButton);
	body->Add(this->startAgainButton, 0, wxALIGN_CENTER | wxALL, 4);
	wxBoxSizer* inset = new wxBoxSizer(wxHORIZONTAL);
	inset->AddSpacer(leftPad);
	inset->Add(body, 1, wxEXPAND);
	inset->AddSpacer(rightPad);
	this->rootSizer->Add(inset, 1, wxEXPAND);

	this->SetSizer(this->rootSizer);

	this->Bind(wxEVT_PAINT, &AiStudyPanel::OnPaint, this);
	this->showAnswerButton->Bind(wxEVT_BUTTON, &AiStudyPanel::OnShowAnswer, this);
	this->gotItButton->Bind(wxEVT_BUTTON, &AiStudyPanel::OnGotIt, this);
	this->missedItButton->Bind(wxEVT_BUTTON, &AiStudyPanel::OnMissedIt, this);
	this->startAgainButton->Bind(wxEVT_BUTTON, &AiStudyPanel::OnStartAgain, this);
	this->backButton->Bind(wxEVT_BUTTON, &AiStudyPanel::OnBack, this);
	this->cardHost->Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
		event.Skip();
		const wxSize size = event.GetSize();
		if (size == this->spreadHostSize) {
			return;
		}
		this->spreadHostSize = size;
		this->CallAfter([this]() { this->ApplySpread(); });
	});

	this->StartTest();
	this->CallAfter([this]() { this->ApplySpread(); });
}

AiStudyPanel::~AiStudyPanel() {
	*this->alive = false;
}

void AiStudyPanel::OnPaint(wxPaintEvent&) {
	wxAutoBufferedPaintDC dc(this);
	dc.SetBackground(wxBrush(this->GetBackgroundColour()));
	dc.Clear();
}

void AiStudyPanel::ApplySpread() {
	if (this->spreading || this->card == nullptr || this->backCard == nullptr || this->cardHost == nullptr) {
		return;
	}
	const int row = this->cardHost->GetClientSize().GetWidth();
	const int hostH = this->cardHost->GetClientSize().GetHeight();
	if (row < 2 || hostH < 2) {
		return;
	}
	this->spreading = true;
	this->card->SetSliding(false);
	this->backCard->SetSliding(false);

	const int gutter = this->FromDIP(Theme::Get().space.xxl);
	const int cardW = std::max(1, (row / 2) * 2 / 3);
	const int cardH = std::max(1, hostH - 2 * gutter);
	const int frontTop = (hostH - cardH) / 2;
	this->card->SetBaseWidth(cardW);
	this->backCard->SetBaseWidth(cardW);

	{
		HostRedraw host(this->cardHost);
		if (!this->answerVisible) {
			const int frontLeft = (row - cardW) / 2;
			PlaceStudyCard(this->card, frontLeft, frontTop, cardW, cardH, true);
			PlaceStudyCard(this->backCard, frontLeft, frontTop, cardW, cardH, false);
		} else {
			const int pair = cardW * 2 + gutter;
			const int frontLeft = (row - pair) / 2;
			const int backLeft = frontLeft + cardW + gutter;
			PlaceStudyCard(this->card, frontLeft, frontTop, cardW, cardH, true);
			PlaceStudyCard(this->backCard, backLeft, frontTop, cardW, cardH, true);
		}
	}
	this->spreading = false;
}

void AiStudyPanel::StartTest() {
	this->questions.clear();
	this->currentIndex = 0;
	this->header->SetLabel("AI Study");
	this->answerVisible = false;
	this->card->ShowNotice("Loading questions...");
	this->ApplySpread();
	this->statusLabel->Hide();
	this->typeLabel->Hide();
	this->scoreLabel->SetLabel(wxEmptyString);
	this->scoreLabel->Hide();
	this->showAnswerButton->Hide();
	this->gotItButton->Hide();
	this->missedItButton->Hide();
	this->startAgainButton->Hide();
	this->Layout();

	auto useCase = wxGetApp().GetInjector().create<AiStudyUseCase>();
	AiStudyRequest request;
	request.deckId = this->deckId;
	auto alive = this->alive;
	std::thread([this, alive, useCase, request]() mutable {
		AiStudyResponse response = useCase.Execute(request);
		if (wxTheApp == nullptr) { return; }
		wxTheApp->CallAfter([this, alive, response]() {
			if (!*alive) { return; }
			this->OnLoaded(response);
		});
	}).detach();
}

void AiStudyPanel::OnLoaded(const AiStudyResponse& response) {
	this->deckName = response.deckName;
	if (!this->deckName.empty()) {
		this->header->SetLabel(wxString(this->deckName));
	}

	if (!response.success) {
		this->ShowError("Could not start AI study. Check that the deck has cards and an API key is saved for the selected AI provider.");
		return;
	}

	this->questions = response.questions;
	this->currentIndex = response.answered > 0 ? static_cast<size_t>(response.answered) : 0;
	if (response.answered > 0) {
		const double percentage = static_cast<double>(response.correct) / response.answered;
		this->scoreLabel->SetLabel(wxString::Format(
			"Correct: %d   Wrong: %d   %s",
			response.correct,
			response.wrong,
			FormatPercent(percentage)
		));
	}
	this->ShowCurrentQuestion();
}

void AiStudyPanel::ShowError(const wxString& message) {
	this->answerVisible = false;
	this->card->SetText(message, StudyCardSide::Neutral);
	this->ApplySpread();
	this->statusLabel->Hide();
	this->typeLabel->Hide();
	this->scoreLabel->Hide();
	this->showAnswerButton->Hide();
	this->gotItButton->Hide();
	this->missedItButton->Hide();
	this->startAgainButton->Show();
	this->Layout();
}

void AiStudyPanel::ShowCurrentQuestion() {
	if (this->currentIndex >= this->questions.size()) {
		return;
	}

	const AiQuestionResponse& question = this->questions[this->currentIndex];
	this->answerVisible = false;
	this->card->SetText(wxString::FromUTF8(question.text.c_str()), StudyCardSide::Front);
	this->ApplySpread();
	this->statusLabel->SetLabel(wxString::Format(
		"%d / %d",
		static_cast<int>(this->currentIndex) + 1,
		static_cast<int>(this->questions.size())
	));
	this->statusLabel->Show();
	this->typeLabel->SetLabel(TypeCaption(question.type));
	this->typeLabel->Show();
	if (this->scoreLabel->GetLabel().IsEmpty()) {
		this->scoreLabel->Hide();
	} else {
		this->scoreLabel->Show();
	}
	this->showAnswerButton->Show();
	this->showAnswerButton->Enable();
	this->gotItButton->Show();
	this->missedItButton->Show();
	this->gotItButton->Disable();
	this->missedItButton->Disable();
	this->startAgainButton->Hide();
	this->Layout();
}

void AiStudyPanel::ShowSummary(const RecordAiStudyGradeResponse& lastGrade) {
	this->answerVisible = false;
	this->card->ShowSummary(lastGrade.correct + lastGrade.wrong, lastGrade.correct);
	this->ApplySpread();
	this->statusLabel->Hide();
	this->typeLabel->Hide();
	this->scoreLabel->SetLabel(wxString::Format(
		"Correct: %d\nWrong: %d\n%s",
		lastGrade.correct,
		lastGrade.wrong,
		FormatPercent(lastGrade.percentage)
	));
	this->scoreLabel->Show();
	this->showAnswerButton->Hide();
	this->gotItButton->Hide();
	this->missedItButton->Hide();
	this->startAgainButton->Show();
	this->Layout();
}

void AiStudyPanel::Grade(bool gotIt) {
	RecordAiStudyGradeRequest request;
	request.deckId = this->deckId;
	request.gotIt = gotIt;

	auto useCase = wxGetApp().GetInjector().create<RecordAiStudyGradeUseCase>();
	RecordAiStudyGradeResponse response = useCase.Execute(request);
	if (!response.success) {
		ShowCenteredMessage(this, "Could not record that grade.", "AI Study", wxOK | wxICON_ERROR);
		return;
	}

	this->scoreLabel->SetLabel(wxString::Format(
		"Correct: %d   Wrong: %d   %s",
		response.correct,
		response.wrong,
		FormatPercent(response.percentage)
	));
	this->scoreLabel->Show();

	if (response.complete) {
		this->ShowSummary(response);
		return;
	}

	this->currentIndex += 1;
	this->ShowCurrentQuestion();
}

void AiStudyPanel::OnShowAnswer(wxCommandEvent&) {
	if (this->currentIndex >= this->questions.size()) {
		return;
	}
	this->answerVisible = true;
	this->backCard->SetText(wxString::FromUTF8(this->questions[this->currentIndex].back.c_str()), StudyCardSide::Back);
	this->ApplySpread();
	this->showAnswerButton->Disable();
	this->gotItButton->Enable();
	this->missedItButton->Enable();
}

void AiStudyPanel::OnGotIt(wxCommandEvent&) {
	this->Grade(true);
}

void AiStudyPanel::OnMissedIt(wxCommandEvent&) {
	this->Grade(false);
}

void AiStudyPanel::OnStartAgain(wxCommandEvent&) {
	this->StartTest();
}

void AiStudyPanel::OnBack(wxCommandEvent&) {
	if (auto* frame = dynamic_cast<MainFrame*>(wxGetTopLevelParent(this))) {
		frame->ShowCardList();
	}
}
