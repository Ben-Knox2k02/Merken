#include "study_panel.h"
#include "centered_message.h"
#include "chevron_button.h"
#include "mainframe.h"
#include "app.h"
#include "theme.h"
#include "study_card.h"
#include "guide_highlight.h"
#include <wx/statline.h>
#include "../../Application/UseCases/Deck/StudyDeck/study_deck_usecase.h"
#include "../../Application/UseCases/Deck/ReviewCard/review_card_usecase.h"
#include "../../Application/UseCases/Profile/GetUserProfile/get_user_profile_usecase.h"
#include "../../Application/UseCases/Profile/FinishGuide/finish_guide_usecase.h"
#include <wx/dcbuffer.h>
#include <algorithm>

wxDECLARE_APP(App);

namespace {
wxString FormatPercent(double rate) {
	return wxString::Format("%.0f%%", rate * 100.0);
}

}


StudyPanel::StudyPanel(wxWindow* parent, int deckId)
	: wxPanel(parent),
	  deckId(deckId),
	  startingCount(0),
	  answerVisible(false),
	  pageTimer(this),
	  cardHost(nullptr),
	  pageElapsed(-1),
	  spreading(false),
	  guideReadyForBack(false),
	  spreadHostSize(0, 0) {
	this->rootSizer = new wxBoxSizer(wxVERTICAL);

	const Theme& theme = Theme::Get();
	this->SetBackgroundStyle(wxBG_STYLE_PAINT);
	this->SetDoubleBuffered(true);
	this->SetBackgroundColour(theme.color.window);

	this->header = new wxStaticText(
		this,
		wxID_ANY,
		"Study",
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
	// Same inset as the Calendar title row: cardPad inside the page.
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

	this->summaryLabel = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
	body->Add(this->summaryLabel, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, 10);

	wxBoxSizer* gradeSizer = new wxBoxSizer(wxHORIZONTAL);
	this->showAnswerButton = new wxButton(this, wxID_ANY, "Show Answer");
	this->rememberedButton = new wxButton(this, wxID_ANY, "Remembered");
	this->forgotButton = new wxButton(this, wxID_ANY, "Forgot");
	ApplyButtonPadding(this->showAnswerButton);
	ApplyButtonPadding(this->rememberedButton);
	ApplyButtonPadding(this->forgotButton);
	gradeSizer->Add(this->showAnswerButton, 0, wxRIGHT, 8);
	gradeSizer->Add(this->rememberedButton, 0, wxRIGHT, 8);
	gradeSizer->Add(this->forgotButton, 0);
	body->Add(gradeSizer, 0, wxALIGN_CENTER | wxALL, 10);

	this->progressLabel = new wxStaticText(this, wxID_ANY, "0 / 0");
	body->Add(this->progressLabel, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 8);

	this->progressBar = new wxGauge(this, wxID_ANY, 1);
	this->progressBar->SetMinSize(wxSize(280, -1));
	body->Add(this->progressBar, 0, wxALIGN_CENTER | wxALL, 8);

	this->todayLabel = new wxStaticText(this, wxID_ANY, wxEmptyString);
	body->Add(this->todayLabel, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, 4);
	wxBoxSizer* inset = new wxBoxSizer(wxHORIZONTAL);
	inset->AddSpacer(leftPad);
	inset->Add(body, 1, wxEXPAND);
	inset->AddSpacer(rightPad);
	this->rootSizer->Add(inset, 1, wxEXPAND);

	this->SetSizer(this->rootSizer);

	this->Bind(wxEVT_PAINT, &StudyPanel::OnPaint, this);
	this->showAnswerButton->Bind(wxEVT_BUTTON, &StudyPanel::OnShowAnswer, this);
	this->rememberedButton->Bind(wxEVT_BUTTON, &StudyPanel::OnRemembered, this);
	this->forgotButton->Bind(wxEVT_BUTTON, &StudyPanel::OnForgot, this);
	this->backButton->Bind(wxEVT_BUTTON, &StudyPanel::OnBack, this);
	this->cardHost->Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
		event.Skip();
		const wxSize size = event.GetSize();
		if (size == this->spreadHostSize) {
			return;
		}
		this->spreadHostSize = size;
		this->CallAfter([this]() { this->ApplySpread(); });
	});

	this->StartStudy();
	this->CallAfter([this]() { this->ApplySpread(); });
}


void StudyPanel::ClosePage() {
	this->pageTimer.Stop();
	this->pageElapsed = -1;
	this->answerVisible = false;
	this->ApplySpread();
}

void StudyPanel::ApplySpread() {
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

void StudyPanel::StartStudy() {
	auto useCase = wxGetApp().GetInjector().create<StudyDeckUseCase>();
	StudyDeckRequest request;
	request.deckId = this->deckId;
	StudyDeckResponse response = useCase.Execute(request);

	this->deckName = response.deckName;
	this->dueCards = response.dueCards;
	this->startingCount = static_cast<int>(this->dueCards.size());
	this->header->SetLabel(this->deckName.empty() ? "Study" : wxString::FromUTF8(this->deckName.c_str()));
	this->ShowCurrentCard();
}

void StudyPanel::UpdateProgress() {
	const int remaining = static_cast<int>(this->dueCards.size());
	this->progressLabel->SetLabel(wxString::Format("%d / %d", remaining, this->startingCount));
	this->progressBar->SetRange(this->startingCount < 1 ? 1 : this->startingCount);
	this->progressBar->SetValue(this->startingCount - remaining);
}

void StudyPanel::ShowNothingDue() {
	this->ClosePage();
	this->guideReadyForBack = true;
	this->card->ShowNotice("Nothing due today");
	this->summaryLabel->Hide();
	this->showAnswerButton->Hide();
	this->rememberedButton->Hide();
	this->forgotButton->Hide();
	this->progressLabel->Hide();
	this->progressBar->Hide();
	this->todayLabel->Hide();
	this->Layout();
	this->RefreshGuide();
}

void StudyPanel::ShowSummary(const ReviewCardResponse& lastReview) {
	this->ClosePage();
	this->card->ShowSummary(lastReview.cardsReviewed, lastReview.cardsCorrect);
	this->summaryLabel->Hide();
	this->showAnswerButton->Hide();
	this->rememberedButton->Hide();
	this->forgotButton->Hide();
	this->UpdateProgress();
	this->todayLabel->SetLabel(wxString::Format(
		"Today: %d reviewed, %s retention",
		lastReview.cardsReviewed,
		FormatPercent(lastReview.retentionRate)
	));
	this->Layout();
	this->RefreshGuide();
}

void StudyPanel::ShowCurrentCard() {
	if (this->dueCards.empty()) {
		if (this->startingCount == 0) {
			this->ShowNothingDue();
		}
		return;
	}

	this->answerVisible = false;
	this->ClosePage();
	this->card->SetText(wxString::FromUTF8(this->dueCards.front().front.c_str()), StudyCardSide::Front);
	this->summaryLabel->Hide();
	this->showAnswerButton->Show();
	this->showAnswerButton->Enable();
	this->rememberedButton->Show();
	this->forgotButton->Show();
	this->rememberedButton->Disable();
	this->forgotButton->Disable();
	this->progressLabel->Show();
	this->progressBar->Show();
	this->todayLabel->Show();
	this->UpdateProgress();
	this->Layout();
	this->RefreshGuide();
}

void StudyPanel::Grade(bool remembered) {
	if (this->dueCards.empty() || !this->answerVisible) {
		return;
	}

	ReviewCardRequest request;
	request.deckId = this->deckId;
	request.cardId = this->dueCards.front().cardId;
	request.remembered = remembered;

	auto useCase = wxGetApp().GetInjector().create<ReviewCardUseCase>();
	ReviewCardResponse response = useCase.Execute(request);
	if (!response.success) {
		ShowCenteredMessage(this, "Could not save this review.", "Study Deck", wxOK | wxICON_ERROR);
		return;
	}

	this->todayLabel->SetLabel(wxString::Format(
		"Today: %d reviewed, %s retention",
		response.cardsReviewed,
		FormatPercent(response.retentionRate)
	));
	this->dueCards.erase(this->dueCards.begin());
	this->guideReadyForBack = true;
	GuideHighlight::SetBorder(this->showAnswerButton, false);
	GuideHighlight::SetBorder(this->rememberedButton, false);
	GuideHighlight::SetBorder(this->forgotButton, false);
	if (this->dueCards.empty()) {
		this->ShowSummary(response);
		return;
	}
	this->ShowCurrentCard();
}

void StudyPanel::OnPaint(wxPaintEvent&) {
	// The header and Back sit outside the card host. A partial erase flashes
	// through them while a card slides, so the panel background is one buffer.
	wxAutoBufferedPaintDC dc(this);
	dc.SetBackground(wxBrush(this->GetBackgroundColour()));
	dc.Clear();
}

void StudyPanel::OnShowAnswer(wxCommandEvent&) {
	if (this->dueCards.empty()) {
		return;
	}
	this->answerVisible = true;
	this->showAnswerButton->Disable();
	GuideHighlight::SetBorder(this->showAnswerButton, false);
	this->backCard->SetText(wxString::FromUTF8(this->dueCards.front().back.c_str()), StudyCardSide::Back);
	this->ApplySpread();
	this->rememberedButton->Enable();
	this->forgotButton->Enable();
	this->RefreshGuide();
}

void StudyPanel::OnRemembered(wxCommandEvent&) {
	this->Grade(true);
}

void StudyPanel::OnForgot(wxCommandEvent&) {
	this->Grade(false);
}

void StudyPanel::OnBack(wxCommandEvent&) {
	auto* frame = dynamic_cast<MainFrame*>(wxGetTopLevelParent(this));
	if (frame == nullptr) {
		return;
	}
	const bool wish = this->guideReadyForBack && this->CompleteGuide();
	frame->ShowCardList();
	if (wish) {
		ShowCenteredMessage(frame, "Happy learning! Your deck is ready whenever you are.", "Merken", wxOK | wxICON_INFORMATION);
	}
}

void StudyPanel::RefreshGuide() {
	auto useCase = wxGetApp().GetInjector().create<GetUserProfileUseCase>();
	GetUserProfileResponse profile = useCase.Execute();
	if (!profile.ok || profile.guideFinished) {
		this->backButton->Enable(true);
		GuideHighlight::SetBorder(this->showAnswerButton, false);
		GuideHighlight::SetBorder(this->rememberedButton, false);
		GuideHighlight::SetBorder(this->forgotButton, false);
		GuideHighlight::SetBorder(this->backButton, false);
		return;
	}
	if (this->guideReadyForBack) {
		this->showAnswerButton->Disable();
		this->rememberedButton->Disable();
		this->forgotButton->Disable();
		this->backButton->Enable();
		GuideHighlight::SetBorder(this->showAnswerButton, false);
		GuideHighlight::SetBorder(this->rememberedButton, false);
		GuideHighlight::SetBorder(this->forgotButton, false);
		GuideHighlight::Announce(this->backButton, GuidePrompt::Back, "Whenever you like, let's head back to your decks.");
		return;
	}
	this->backButton->Disable();
	GuideHighlight::SetBorder(this->backButton, false);
	if (!this->showAnswerButton->IsShown()) {
		return;
	}
	if (!this->answerVisible) {
		this->showAnswerButton->Enable();
		this->rememberedButton->Disable();
		this->forgotButton->Disable();
		GuideHighlight::SetBorder(this->rememberedButton, false);
		GuideHighlight::SetBorder(this->forgotButton, false);
		GuideHighlight::Announce(this->showAnswerButton, GuidePrompt::ShowAnswer, "When you're ready, let's reveal the back.");
		return;
	}
	this->showAnswerButton->Disable();
	this->rememberedButton->Enable();
	this->forgotButton->Enable();
	GuideHighlight::SetBorder(this->showAnswerButton, false);
	GuideHighlight::Announce(
		this->rememberedButton,
		GuidePrompt::Grade,
		"If it stuck, mark it Remembered. If not, Forgot is just fine.",
		this->forgotButton
	);
}

bool StudyPanel::CompleteGuide() {
	auto useCase = wxGetApp().GetInjector().create<GetUserProfileUseCase>();
	GetUserProfileResponse profile = useCase.Execute();
	if (!profile.ok || profile.guideFinished) {
		return false;
	}
	auto finish = wxGetApp().GetInjector().create<FinishGuideUseCase>();
	if (!finish.Execute()) {
		return false;
	}
	GuideHighlight::SetBorder(this->showAnswerButton, false);
	GuideHighlight::SetBorder(this->rememberedButton, false);
	GuideHighlight::SetBorder(this->forgotButton, false);
	GuideHighlight::SetBorder(this->backButton, false);
	return true;
}
