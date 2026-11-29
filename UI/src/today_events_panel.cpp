#include "today_events_panel.h"
#include "chevron_button.h"
#include "mainframe.h"
#include "theme.h"
#include "../../Application/UseCases/Calendar/GetEvents/get_events_usecase.h"
#include <wx/dcgraph.h>
#include <wx/tokenzr.h>
#include <algorithm>
#include <cstdio>
#include <optional>

wxDECLARE_APP(App);

namespace {

wxString WrapToWidth(wxWindow* window, const wxString& text, int width) {
	wxString result;
	wxStringTokenizer paragraphs(text, "\n", wxTOKEN_RET_EMPTY);
	bool firstParagraph = true;
	while (paragraphs.HasMoreTokens()) {
		const wxString paragraph = paragraphs.GetNextToken();
		wxString line;
		wxStringTokenizer words(paragraph, " \t");
		while (words.HasMoreTokens()) {
			const wxString word = words.GetNextToken();
			if (word.empty()) {
				continue;
			}
			const wxString trial = line.empty() ? word : line + " " + word;
			if (!line.empty() && window->GetTextExtent(trial).GetWidth() > width) {
				if (!result.empty() || !firstParagraph) {
					result += "\n";
				}
				result += line;
				line = word;
				firstParagraph = false;
			} else {
				line = trial;
			}
		}
		if (!line.empty()) {
			if (!result.empty() || !firstParagraph) {
				result += "\n";
			}
			result += line;
			firstParagraph = false;
		}
	}
	return result.empty() ? text : result;
}

wxString Utf8Text(const std::string& value) {
	const wxString text = wxString::FromUTF8(value.c_str());
	if (text.empty() && !value.empty()) {
		return wxString::From8BitData(value.c_str());
	}
	return text;
}

int StartMinutes(const std::string& clock) {
	int hour = 0;
	int minute = 0;
	if (clock.empty()
		|| std::sscanf(clock.c_str(), "%d:%d", &hour, &minute) != 2
		|| hour < 0 || hour > 23
		|| minute < 0 || minute > 59) {
		return -1;
	}
	return hour * 60 + minute;
}

wxString ClockLabel(const std::string& clock) {
	int hour = 0;
	int minute = 0;
	if (std::sscanf(clock.c_str(), "%d:%d", &hour, &minute) != 2
		|| hour < 0 || hour > 23
		|| minute < 0 || minute > 59) {
		return Utf8Text(clock);
	}
	const int hour12 = hour % 12 == 0 ? 12 : hour % 12;
	const wxString suffix = hour < 12 ? "AM" : "PM";
	return wxString::Format("%d:%02d %s", hour12, minute, suffix);
}

wxString TimeLabel(const EventResponse& event) {
	if (event.startTime.empty()) {
		return "All day";
	}
	const wxString start = ClockLabel(event.startTime);
	if (event.endTime.empty()) {
		return start;
	}
	return start + wxString(L" \u2013 ") + ClockLabel(event.endTime);
}

void KeepWrapped(wxStaticText* label) {
	const int height = label->GetBestSize().GetHeight();
	label->SetMinSize(wxSize(1, height > 0 ? height : 1));
}

class EventRule : public wxPanel {
	public:
		explicit EventRule(wxWindow* parent)
			: wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE) {
			this->SetBackgroundStyle(wxBG_STYLE_PAINT);
			this->SetBackgroundColour(Theme::Get().color.card);
			const int thickness = std::max(1, this->FromDIP(Theme::Get().stroke.hairline));
			this->SetMinSize(wxSize(1, thickness));
			this->Bind(wxEVT_PAINT, &EventRule::OnPaint, this);
			this->Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
		}

		void ApplyColours() {
			this->SetBackgroundColour(Theme::Get().color.card);
			this->Refresh();
		}

	private:
		void OnPaint(wxPaintEvent&) {
			wxPaintDC dc(this);
			const wxSize size = this->GetClientSize();
			const Theme& theme = Theme::Get();
			dc.SetPen(*wxTRANSPARENT_PEN);
			dc.SetBrush(wxBrush(theme.color.card));
			dc.DrawRectangle(0, 0, size.GetWidth(), size.GetHeight());
			const int y = size.GetHeight() / 2;
			dc.SetPen(wxPen(theme.color.separator, std::max(1, theme.stroke.hairline)));
			dc.DrawLine(0, y, size.GetWidth(), y);
		}
};

// Same rounded tile the flash-card list paints for each card.
class EventCard : public wxPanel {
	public:
		EventCard(
			wxWindow* parent,
			const wxString& titleText,
			const wxString& descriptionText,
			const wxString& locationText,
			const wxString& timeText
		)
			: wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE),
			  title(nullptr),
			  description(nullptr),
			  rule(nullptr),
			  location(nullptr),
			  time(nullptr),
			  titleRaw(titleText),
			  descriptionRaw(descriptionText),
			  wrappedWidth(-1),
			  wrapping(false) {
			this->SetBackgroundStyle(wxBG_STYLE_PAINT);
			this->SetBackgroundColour(Theme::Get().color.window);

			const int pad = this->FromDIP(Theme::Get().size.cardPad);
			const int gap = this->FromDIP(Theme::Get().space.xs);
			const int ruleGap = this->FromDIP(Theme::Get().space.sm);
			const int belowDesc = this->FromDIP(Theme::Get().space.xl);
			wxFont titleFont = this->GetFont();
			titleFont.SetPointSize(titleFont.GetPointSize() + 3);
			titleFont.SetWeight(wxFONTWEIGHT_NORMAL);
			wxFont detailFont = this->GetFont();
			detailFont.MakeSmaller();
			this->title = this->MakeWrapped(titleText, titleFont);
			this->description = this->MakeWrapped(descriptionText, this->GetFont());
			this->rule = new EventRule(this);
			this->location = this->MakeLine(locationText, detailFont);
			this->time = this->MakeLine(timeText, detailFont);
			this->ApplyColours();

			wxBoxSizer* lines = new wxBoxSizer(wxVERTICAL);
			lines->Add(this->title, 0, wxEXPAND);
			lines->Add(this->description, 0, wxEXPAND | wxTOP, gap);
			lines->Add(this->rule, 0, wxEXPAND | wxTOP, belowDesc);
			lines->Add(this->location, 0, wxEXPAND | wxTOP, ruleGap);
			lines->Add(this->time, 0, wxEXPAND | wxTOP, gap);
			lines->Show(this->description, !descriptionText.empty());
			lines->Show(this->location, !locationText.empty());
			wxBoxSizer* column = new wxBoxSizer(wxVERTICAL);
			column->Add(lines, 0, wxEXPAND | wxALL, pad);
			this->SetSizer(column);
			this->Bind(wxEVT_PAINT, &EventCard::OnPaint, this);
			this->Bind(wxEVT_SIZE, &EventCard::OnSize, this);
			this->Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
		}

		void ApplyColours() {
			const Theme& theme = Theme::Get();
			this->SetBackgroundColour(theme.color.window);
			this->ColourLine(this->title, theme.color.label);
			this->ColourLine(this->description, theme.color.secondaryLabel);
			this->ColourLine(this->location, theme.color.secondaryLabel);
			this->ColourLine(this->time, theme.color.secondaryLabel);
			this->rule->ApplyColours();
			this->Refresh();
		}

		// Height of this card when its text wraps to the list width.
		int HeightFor(int outerWidth) {
			const int pad = this->FromDIP(Theme::Get().size.cardPad);
			const int inner = outerWidth - 2 * pad;
			const int minWrap = this->FromDIP(Theme::Get().size.minWrap);
			if (inner >= minWrap && inner != this->wrappedWidth) {
				this->wrapping = true;
				this->ApplyWrap(this->title, this->titleRaw, inner);
				if (!this->descriptionRaw.empty()) {
					this->ApplyWrap(this->description, this->descriptionRaw, inner);
				}
				this->wrappedWidth = inner;
				this->wrapping = false;
			}
			this->InvalidateBestSize();
			const int height = this->GetBestSize().GetHeight();
			const int fitted = height > 0 ? height : 1;
			this->SetMinSize(wxSize(1, fitted));
			return fitted;
		}

	private:
		wxStaticText* title;
		wxStaticText* description;
		EventRule* rule;
		wxStaticText* location;
		wxStaticText* time;
		wxString titleRaw;
		wxString descriptionRaw;
		int wrappedWidth;
		bool wrapping;

		wxStaticText* MakeWrapped(const wxString& text, const wxFont& font) {
			wxStaticText* label = new wxStaticText(
				this,
				wxID_ANY,
				text,
				wxDefaultPosition,
				wxDefaultSize,
				wxST_NO_AUTORESIZE
			);
			label->SetFont(font);
			KeepWrapped(label);
			return label;
		}

		void ApplyWrap(wxStaticText* label, const wxString& raw, int width) {
			const wxString wrapped = WrapToWidth(label, raw, width);
			label->SetLabel(wrapped);
			label->InvalidateBestSize();
			const int height = label->GetBestSize().GetHeight();
			label->SetMinSize(wxSize(1, height > 0 ? height : 1));
		}

		void Rewrap() {
			if (this->wrapping) {
				return;
			}
			const int pad = this->FromDIP(Theme::Get().size.cardPad);
			const int minWrap = this->FromDIP(Theme::Get().size.minWrap);
			this->wrapping = true;
			for (int pass = 0; pass < 2; ++pass) {
				const int width = this->GetClientSize().GetWidth() - 2 * pad;
				if (width < minWrap || width == this->wrappedWidth) {
					break;
				}
				this->wrappedWidth = width;
				this->ApplyWrap(this->title, this->titleRaw, width);
				if (!this->descriptionRaw.empty()) {
					this->ApplyWrap(this->description, this->descriptionRaw, width);
				}
				this->Layout();
			}
			this->wrapping = false;
			this->InvalidateBestSize();
		}

		void OnSize(wxSizeEvent& event) {
			this->Rewrap();
			event.Skip();
		}

		wxStaticText* MakeLine(const wxString& text, const wxFont& font) {
			wxStaticText* label = new wxStaticText(
				this,
				wxID_ANY,
				text,
				wxDefaultPosition,
				wxDefaultSize,
				wxST_ELLIPSIZE_END
			);
			label->SetFont(font);
			KeepWrapped(label);
			return label;
		}

		void ColourLine(wxStaticText* label, const wxColour& foreground) {
			label->SetForegroundColour(foreground);
			label->SetBackgroundColour(Theme::Get().color.card);
		}

		void OnPaint(wxPaintEvent&) {
			wxPaintDC dc(this);
			wxGCDC gc(dc);
			const wxSize size = this->GetClientSize();
			const Theme& theme = Theme::Get();
			theme.FillCanvas(gc, this, size);
			theme.DrawCard(gc, this, wxRect(0, 0, size.GetWidth(), size.GetHeight()));
		}
};

}

TodayEventsPanel::TodayEventsPanel(wxWindow* parent)
	: wxPanel(),
	  closeButton(nullptr),
	  heading(nullptr),
	  scroller(nullptr),
	  listSizer(nullptr),
	  emptyMessage(nullptr),
	  showAllButton(nullptr),
	  fitting(false) {
	this->SetBackgroundStyle(wxBG_STYLE_PAINT);
	this->Create(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);
	this->SetWindowStyleFlag(this->GetWindowStyleFlag() & ~wxCLIP_CHILDREN);
	this->SetBackgroundColour(Theme::Get().color.window);

	wxBoxSizer* rootSizer = new wxBoxSizer(wxVERTICAL);
	const int pad = this->FromDIP(Theme::Get().size.cardPad);
	rootSizer->AddSpacer(this->FromDIP(Theme::Get().size.panelPad));

	const wxString closeGlyph(L"\u00D7");
	this->closeButton = new ChevronButton(this, closeGlyph, ChevronButtonSize(this, closeGlyph));
	this->closeButton->SetToolTip("Close");
	this->closeButton->SetBackgroundColour(Theme::Get().color.window);

	this->heading = new wxStaticText(this, wxID_ANY, "Today's Events");
	wxFont headingFont = this->heading->GetFont();
	headingFont.SetWeight(wxFONTWEIGHT_NORMAL);
	this->heading->SetFont(headingFont);
	this->heading->SetForegroundColour(Theme::Get().color.secondaryLabel);
	this->heading->SetBackgroundColour(Theme::Get().color.window);

	wxBoxSizer* titleRow = new wxBoxSizer(wxHORIZONTAL);
	titleRow->Add(this->closeButton, 0, wxALIGN_CENTER_VERTICAL);
	titleRow->Add(
		this->heading,
		1,
		wxALIGN_CENTER_VERTICAL | wxLEFT,
		this->FromDIP(Theme::Get().space.sm)
	);
	rootSizer->Add(titleRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, pad);

	this->scroller = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);
	this->scroller->SetBackgroundColour(Theme::Get().color.window);
	this->scroller->SetWindowStyleFlag(this->scroller->GetWindowStyleFlag() | wxCLIP_CHILDREN);
	this->listSizer = new wxBoxSizer(wxVERTICAL);
	this->scroller->SetSizer(this->listSizer);
	rootSizer->Add(this->scroller, 1, wxEXPAND | wxLEFT | wxRIGHT, pad);

	rootSizer->AddSpacer(this->FromDIP(Theme::Get().space.md));

	this->showAllButton = new wxButton(this, wxID_ANY, "Show all events");
	ApplyButtonPadding(this->showAllButton);
	wxBoxSizer* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
	buttonSizer->AddStretchSpacer(1);
	buttonSizer->Add(this->showAllButton, 0, wxALIGN_CENTER_VERTICAL);
	buttonSizer->AddStretchSpacer(1);
	rootSizer->Add(buttonSizer, 0, wxEXPAND | wxBOTTOM, pad);

	this->SetSizer(rootSizer);
	this->closeButton->Bind(wxEVT_BUTTON, &TodayEventsPanel::OnClose, this);
	this->showAllButton->Bind(wxEVT_BUTTON, &TodayEventsPanel::OnShowAll, this);
	this->Bind(wxEVT_PAINT, &TodayEventsPanel::OnPaint, this);
	this->Bind(wxEVT_SIZE, &TodayEventsPanel::OnSize, this);
	this->Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
	this->Hide();
}

void TodayEventsPanel::LoadToday() {
	this->emptyMessage = nullptr;
	this->rows.clear();
	this->listSizer->Clear(true);

	std::vector<EventResponse> events;
	const wxDateTime today = wxDateTime::Today();
	const std::optional<Date> date = Date::Create(
		today.GetYear(),
		static_cast<int>(today.GetMonth()) + 1,
		today.GetDay()
	);
	if (date.has_value()) {
		auto useCase = wxGetApp().GetInjector().create<GetEventsUseCase>();
		events = useCase.ExecuteForDate(*date).events;
	}

	std::sort(events.begin(), events.end(), [](const EventResponse& a, const EventResponse& b) {
		const int aStart = StartMinutes(a.startTime);
		const int bStart = StartMinutes(b.startTime);
		if (aStart != bStart) {
			return aStart < bStart;
		}
		return a.title < b.title;
	});

	if (events.empty()) {
		this->emptyMessage = new wxStaticText(this->scroller, wxID_ANY, "No events today.");
		this->emptyMessage->SetForegroundColour(Theme::Get().color.secondaryLabel);
		this->emptyMessage->SetBackgroundColour(Theme::Get().color.window);
		KeepWrapped(this->emptyMessage);
		this->listSizer->Add(this->emptyMessage, 0, wxEXPAND);
	} else {
		for (const EventResponse& event : events) {
			this->AddEvent(event);
		}
	}

	this->ShowFittingCards();
}

void TodayEventsPanel::FitVisibleCards() {
	this->ShowFittingCards();
}

void TodayEventsPanel::ShowFittingCards() {
	if (this->fitting || this->scroller == nullptr || this->listSizer == nullptr) {
		return;
	}
	this->fitting = true;

	for (wxWindow* row : this->rows) {
		this->listSizer->Show(row, true);
	}
	this->Layout();

	const int width = this->scroller->GetClientSize().GetWidth();
	const int available = this->scroller->GetClientSize().GetHeight();
	if (width <= 0 || available <= 0) {
		this->fitting = false;
		return;
	}
	const int gap = this->FromDIP(Theme::Get().space.lg);
	int used = 0;
	bool room = true;
	for (wxWindow* row : this->rows) {
		int height = row->GetBestSize().GetHeight();
		if (auto* card = dynamic_cast<EventCard*>(row)) {
			height = card->HeightFor(width);
		}
		if (!room || used + height > available) {
			this->listSizer->Show(row, false);
			room = false;
			continue;
		}
		used += height + gap;
	}

	this->Layout();
	this->scroller->Refresh();
	this->fitting = false;
}

void TodayEventsPanel::OnSize(wxSizeEvent& event) {
	event.Skip();
	this->ShowFittingCards();
}

void TodayEventsPanel::AddEvent(const EventResponse& event) {
	EventCard* card = new EventCard(
		this->scroller,
		Utf8Text(event.title),
		Utf8Text(event.description),
		Utf8Text(event.location),
		TimeLabel(event)
	);
	this->BindOpen(card, event.calendarEventId);
	this->listSizer->Add(card, 0, wxEXPAND | wxBOTTOM, this->FromDIP(Theme::Get().space.lg));
	this->rows.push_back(card);
}

void TodayEventsPanel::BindOpen(wxWindow* window, int calendarEventId) {
	window->SetCursor(wxCURSOR_HAND);
	window->Bind(wxEVT_LEFT_DOWN, [this, calendarEventId](wxMouseEvent&) {
		this->OpenEvent(calendarEventId);
	});
	for (wxWindow* child : window->GetChildren()) {
		this->BindOpen(child, calendarEventId);
	}
}

void TodayEventsPanel::OpenEvent(int calendarEventId) {
	if (auto* frame = dynamic_cast<MainFrame*>(wxGetTopLevelParent(this))) {
		frame->todayEventsVisible = false;
		frame->ShowCalendar(calendarEventId);
	}
}

void TodayEventsPanel::ApplyTheme() {
	const Theme& theme = Theme::Get();
	this->SetBackgroundColour(theme.color.window);
	if (this->closeButton != nullptr) {
		this->closeButton->SetBackgroundColour(theme.color.window);
		this->closeButton->Refresh();
	}
	this->heading->SetForegroundColour(theme.color.secondaryLabel);
	this->heading->SetBackgroundColour(theme.color.window);
	this->scroller->SetBackgroundColour(theme.color.window);
	if (this->emptyMessage != nullptr) {
		this->emptyMessage->SetForegroundColour(theme.color.secondaryLabel);
		this->emptyMessage->SetBackgroundColour(theme.color.window);
	}
	for (wxWindow* row : this->rows) {
		if (auto* card = dynamic_cast<EventCard*>(row)) {
			card->ApplyColours();
		}
	}
	this->Refresh();
}

void TodayEventsPanel::OnClose(wxCommandEvent&) {
	if (auto* frame = dynamic_cast<MainFrame*>(wxGetTopLevelParent(this))) {
		if (frame->todayEventsVisible) {
			frame->ToggleTodayEvents();
		}
	}
}

void TodayEventsPanel::OnShowAll(wxCommandEvent&) {
	if (auto* frame = dynamic_cast<MainFrame*>(wxGetTopLevelParent(this))) {
		frame->todayEventsVisible = false;
		frame->ShowCalendar();
	}
}

void TodayEventsPanel::OnPaint(wxPaintEvent&) {
	wxPaintDC dc(this);
	wxGCDC gc(dc);
	const wxSize size = this->GetClientSize();
	const Theme& theme = Theme::Get();
	theme.FillCanvas(gc, this, size);
	theme.DrawRounded(
		gc,
		wxRect(0, 0, size.GetWidth() - 1, size.GetHeight() - 1),
		Theme::Dip(this, theme.radius.xs),
		theme.color.window,
		theme.color.border
	);
}

wxSize TodayEventsPanel::DoGetBestSize() const {
	return this->FromDIP(wxSize(120, 120));
}
