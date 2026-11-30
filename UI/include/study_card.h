#ifndef STUDY_CARD_H
#define STUDY_CARD_H

#include "theme.h"
#include <wx/dcbuffer.h>
#include <wx/dcgraph.h>
#include <wx/tokenzr.h>
#ifdef __WXMSW__
#include <wx/msw/wrapwin.h>
#endif
#include <algorithm>
#include <cmath>

inline wxString WrapToWidth(wxWindow* window, const wxString& text, int width) {
	if (text.empty() || width < 1) {
		return text;
	}

	wxString result;
	wxStringTokenizer paragraphs(text, "\n", wxTOKEN_RET_EMPTY);
	bool firstParagraph = true;
	while (paragraphs.HasMoreTokens()) {
		const wxString paragraph = paragraphs.GetNextToken();
		if (!firstParagraph) {
			result += "\n";
		}
		firstParagraph = false;

		wxString line;
		bool wrappedLine = false;
		wxStringTokenizer words(paragraph, " ", wxTOKEN_STRTOK);
		while (words.HasMoreTokens()) {
			const wxString word = words.GetNextToken();
			const wxString trial = line.empty() ? word : line + " " + word;
			if (!line.empty() && window->GetTextExtent(trial).GetWidth() > width) {
				if (wrappedLine) {
					result += "\n";
				}
				result += line;
				line = word;
				wrappedLine = true;
			} else {
				line = trial;
			}
		}
		if (!line.empty()) {
			if (wrappedLine) {
				result += "\n";
			}
			result += line;
		}
	}
	return result.empty() ? text : result;
}

enum class StudyCardSide {
	Neutral,
	Front,
	Back
};

class SessionDonut : public wxPanel {
	public:
		SessionDonut(wxWindow* parent)
			: wxPanel(),
			  reviewed(0),
			  correct(0),
			  fill(Theme::Get().color.card) {
			this->SetBackgroundStyle(wxBG_STYLE_PAINT);
			this->Create(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);
			const int size = this->FromDIP(200);
			this->SetMinSize(wxSize(size, size));
			this->Bind(wxEVT_PAINT, &SessionDonut::OnPaint, this);
			this->Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
		}

		void SetFill(const wxColour& colour) {
			this->fill = colour;
			this->Refresh();
		}

		void SetStats(int reviewedCount, int correctCount) {
			this->reviewed = reviewedCount;
			this->correct = correctCount;
			this->Refresh();
		}

	private:
		int reviewed;
		int correct;
		wxColour fill;

		void OnPaint(wxPaintEvent&) {
			wxPaintDC dc(this);
			wxGCDC gc(dc);
			wxGraphicsContext* g = gc.GetGraphicsContext();
			const wxSize size = this->GetClientSize();
			if (g == nullptr || size.GetWidth() < 4 || size.GetHeight() < 4) {
				return;
			}

			g->SetPen(*wxTRANSPARENT_PEN);
			g->SetBrush(wxBrush(this->fill));
			g->DrawRectangle(0, 0, size.GetWidth(), size.GetHeight());

			const double thickness = this->FromDIP(16);
			const double radius = std::min(size.GetWidth(), size.GetHeight()) / 2.0 - thickness;
			if (radius < thickness) {
				return;
			}
			const double cx = size.GetWidth() / 2.0;
			const double cy = size.GetHeight() / 2.0;
			constexpr double kPi = 3.141592653589793;
			const double start = -kPi / 2.0;
			const Theme& theme = Theme::Get();

			auto strokeArc = [&](const wxColour& colour, double from, double to) {
				wxGraphicsPath path = g->CreatePath();
				path.AddArc(cx, cy, radius, from, to, true);
				g->SetPen(g->CreatePen(wxGraphicsPenInfo(colour).Width(thickness).Cap(wxCAP_BUTT)));
				g->StrokePath(path);
			};
			auto strokeRing = [&](const wxColour& colour) {
				strokeArc(colour, start, start + kPi);
				strokeArc(colour, start + kPi, start + 2.0 * kPi);
			};

			strokeRing(theme.color.separator);
			if (this->reviewed > 0 && this->correct > 0) {
				const double sweep = (2.0 * kPi * this->correct) / this->reviewed;
				if (this->correct >= this->reviewed) {
					strokeRing(theme.color.success);
				} else {
					strokeArc(theme.color.success, start, start + sweep);
				}
			}

			const int percent = this->reviewed > 0
				? static_cast<int>(std::lround((100.0 * this->correct) / this->reviewed))
				: 0;
			wxFont font = this->GetFont();
			font.SetPointSize(font.GetPointSize() + 3);
			font.SetWeight(wxFONTWEIGHT_NORMAL);
			g->SetFont(font, theme.color.label);
			double textWidth = 0;
			double textHeight = 0;
			const wxString label = wxString::Format("%d%% Retention", percent);
			g->GetTextExtent(label, &textWidth, &textHeight);
			g->DrawText(label, cx - textWidth / 2.0, cy - textHeight / 2.0);
		}
};

class StudyCard : public wxPanel {
	public:
		explicit StudyCard(wxWindow* parent)
			: wxPanel(),
			  centeredText(nullptr),
			  textSizer(nullptr),
			  notice(nullptr),
			  sessionTitle(nullptr),
			  donut(nullptr),
			  baseWidth(0),
			  side(StudyCardSide::Neutral),
			  lastWrap(-1),
			  wrapping(false),
			  visualScale(1),
			  sliding(false),
			  laidOutSize(0, 0) {
			this->SetBackgroundStyle(wxBG_STYLE_PAINT);
			this->Create(
				parent,
				wxID_ANY,
				wxDefaultPosition,
				wxDefaultSize,
				wxBORDER_NONE | wxFULL_REPAINT_ON_RESIZE
			);
			this->SetWindowStyleFlag(this->GetWindowStyleFlag() & ~wxCLIP_CHILDREN);

			const Theme& theme = Theme::Get();
			this->caption = new wxStaticText();
			this->caption->SetBackgroundStyle(wxBG_STYLE_COLOUR);
			this->caption->Create(
				this,
				wxID_ANY,
				"Front",
				wxDefaultPosition,
				wxDefaultSize,
				wxALIGN_LEFT
			);
			this->caption->SetBackgroundColour(theme.color.card);
			this->caption->SetForegroundColour(theme.color.label);
			wxFont captionFont = this->caption->GetFont();
			captionFont.SetPointSize(captionFont.GetPointSize() + 3);
			captionFont.SetWeight(wxFONTWEIGHT_NORMAL);
			this->caption->SetFont(captionFont);

			this->textHost = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);
			this->textHost->SetBackgroundColour(theme.color.card);
			this->text = new wxStaticText();
			this->text->SetBackgroundStyle(wxBG_STYLE_COLOUR);
			this->text->Create(
				this->textHost,
				wxID_ANY,
				wxEmptyString,
				wxDefaultPosition,
				wxDefaultSize,
				wxALIGN_LEFT
			);
			this->text->SetBackgroundColour(theme.color.card);
			this->text->SetForegroundColour(theme.color.label);
			wxFont font = this->text->GetFont();
			font.SetPointSize(font.GetPointSize() + 3);
			font.SetWeight(wxFONTWEIGHT_NORMAL);
			this->text->SetFont(font);
			this->centeredText = new wxStaticText();
			this->centeredText->SetBackgroundStyle(wxBG_STYLE_COLOUR);
			this->centeredText->Create(
				this->textHost,
				wxID_ANY,
				wxEmptyString,
				wxDefaultPosition,
				wxDefaultSize,
				wxALIGN_CENTRE_HORIZONTAL
			);
			this->centeredText->SetBackgroundColour(theme.color.card);
			this->centeredText->SetForegroundColour(theme.color.label);
			this->centeredText->SetFont(font);
			this->textSizer = new wxBoxSizer(wxVERTICAL);
			this->textSizer->Add(this->text, 1, wxEXPAND);
			this->textSizer->Add(this->centeredText, 1, wxEXPAND);
			this->textSizer->Show(this->centeredText, false);
			this->textHost->SetSizer(this->textSizer);

			const int pad = this->ContentPad();
			this->sizer = new wxBoxSizer(wxVERTICAL);
			this->sizer->Add(this->caption, 0, wxEXPAND | wxTOP | wxLEFT | wxRIGHT, pad);
			this->sizer->AddStretchSpacer(1);
			this->sizer->Add(this->textHost, 0, wxALIGN_CENTER_HORIZONTAL);
			this->notice = new wxStaticText();
			this->notice->SetBackgroundStyle(wxBG_STYLE_COLOUR);
			this->notice->Create(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
			this->notice->SetFont(font);
			this->notice->SetForegroundColour(theme.color.label);
			this->notice->SetBackgroundColour(theme.color.card);
			this->sizer->Add(this->notice, 0, wxEXPAND | wxLEFT | wxRIGHT, pad);
			this->sizer->AddStretchSpacer(1);

			this->sessionTitle = new wxStaticText();
			this->sessionTitle->SetBackgroundStyle(wxBG_STYLE_COLOUR);
			this->sessionTitle->Create(this, wxID_ANY, "Session Complete", wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
			wxFont sessionFont = this->sessionTitle->GetFont();
			sessionFont.SetPointSize(sessionFont.GetPointSize() + 3);
			sessionFont.SetWeight(wxFONTWEIGHT_NORMAL);
			this->sessionTitle->SetFont(sessionFont);
			this->sessionTitle->SetForegroundColour(theme.color.label);
			this->sessionTitle->SetBackgroundColour(theme.color.card);
			this->donut = new SessionDonut(this);
			this->sizer->Insert(0, this->sessionTitle, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP | wxLEFT | wxRIGHT, pad);
			this->sizer->Insert(5, this->donut, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP | wxBOTTOM, pad);
			this->sizer->Show(this->caption, false);
			this->sizer->Show(this->notice, false);
			this->sizer->Show(this->sessionTitle, false);
			this->sizer->Show(this->donut, false);
			this->SetSizer(this->sizer);

			this->Bind(wxEVT_PAINT, &StudyCard::OnPaint, this);
			this->Bind(wxEVT_SIZE, &StudyCard::OnSize, this);
			this->Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent&) {});
		}

		void ShowSummary(int reviewed, int correct) {
			this->side = StudyCardSide::Neutral;
			this->ApplyColours();
			this->sizer->Show(this->caption, false);
			this->sizer->Show(this->textHost, false);
			this->sizer->Show(this->notice, false);
			this->sizer->Show(this->sessionTitle, true);
			this->sizer->Show(this->donut, true);
			this->sessionTitle->SetBackgroundColour(this->FillColour());
			this->sessionTitle->SetForegroundColour(Theme::Get().color.label);
			this->donut->SetFill(this->FillColour());
			this->donut->SetStats(reviewed, correct);
			this->Layout();
			this->Refresh();
		}

		void ShowNotice(const wxString& value) {
			this->side = StudyCardSide::Neutral;
			this->ApplyColours();
			this->sizer->Show(this->caption, false);
			this->sizer->Show(this->textHost, false);
			this->sizer->Show(this->sessionTitle, false);
			this->sizer->Show(this->donut, false);
			this->notice->SetLabel(value);
			this->notice->SetBackgroundColour(this->FillColour());
			this->notice->SetForegroundColour(Theme::Get().color.label);
			this->sizer->Show(this->notice, true);
			this->Layout();
			this->Refresh();
		}

		void SetText(const wxString& value, StudyCardSide side = StudyCardSide::Neutral) {
			this->sizer->Show(this->sessionTitle, false);
			this->sizer->Show(this->donut, false);
			this->sizer->Show(this->notice, false);
			this->visualScale = 1;
			this->side = side;
			this->raw = value;
			this->lastWrap = -1;
			this->ApplyColours();
			this->Rewrap();
			this->ShowFace();
			this->Refresh();
		}

		void SetBaseWidth(int width) {
			const int inner = std::max(1, width - 2 * this->ContentPad());
			if (this->baseWidth == inner) {
				return;
			}
			this->baseWidth = inner;
			this->textHost->SetMinSize(wxSize(inner, -1));
			this->textHost->SetMaxSize(wxSize(inner, -1));
			this->lastWrap = -1;
			this->Rewrap();
		}

		void SetVisualScale(double scale) {
			if (std::abs(scale - 1.0) < 0.001) {
				if (this->visualScale != 1.0) {
					this->visualScale = 1.0;
					this->lastWrap = -1;
					this->ShowFace();
					this->Rewrap();
				}
				return;
			}
			this->visualScale = scale;
			this->HideFace();
			this->Refresh();
		}

		void SetSliding(bool value) {
			this->sliding = value;
		}

	private:
		wxBoxSizer* sizer;
		wxStaticText* caption;
		wxPanel* textHost;
		wxStaticText* text;
		wxStaticText* centeredText;
		wxBoxSizer* textSizer;
		wxStaticText* notice;
		wxStaticText* sessionTitle;
		SessionDonut* donut;
		int baseWidth;
		wxString raw;
		StudyCardSide side;
		int lastWrap;
		bool wrapping;
		double visualScale;
		bool sliding;
		wxSize laidOutSize;

		int ContentPad() const {
			return this->FromDIP(Theme::Get().size.cardPad + 12);
		}

		void HideFace() {
			this->sizer->Show(this->caption, false);
			this->sizer->Show(this->textHost, false);
		}

		void ShowFace() {
			this->sizer->Show(this->textHost, true);
			this->sizer->Show(this->caption, this->side != StudyCardSide::Neutral);
			this->Layout();
		}

		void DrawScaled(wxGCDC& gc, int pageWidth, int pageHeight) {
			const Theme& theme = Theme::Get();
			const wxColour fill = this->FillColour();
			theme.DrawRounded(
				gc,
				wxRect(0, 0, pageWidth - 1, pageHeight - 1),
				theme.Dip(this, theme.radius.md),
				fill,
				fill
			);
			wxGraphicsContext* g = gc.GetGraphicsContext();
			if (g == nullptr) {
				return;
			}
			const int pad = this->ContentPad();
			const wxColour ink = theme.color.label;
			double y = pad;
			if (this->side != StudyCardSide::Neutral) {
				const wxString label = this->side == StudyCardSide::Back ? "Back" : "Front";
				g->SetFont(this->caption->GetFont(), ink);
				double width = 0;
				double height = 0;
				g->GetTextExtent(label, &width, &height);
				g->DrawText(label, pad, y);
				y += height + pad;
			}
			const int wrapWidth = std::max(pageWidth - 2 * pad, this->FromDIP(theme.size.minWrap));
			const wxString body = WrapToWidth(this->text, this->raw, wrapWidth);
			g->SetFont(this->text->GetFont(), ink);
			double lineWidth = 0;
			double lineHeight = 0;
			g->GetTextExtent("Ag", &lineWidth, &lineHeight);
			int lines = 1;
			for (size_t i = 0; i < body.length(); ++i) {
				if (body[i] == '\n') {
					++lines;
				}
			}
			const double blockHeight = lines * lineHeight;
			double lineY = y + std::max(0.0, (pageHeight - y - blockHeight) / 2.0);
			wxStringTokenizer rows(body, "\n", wxTOKEN_RET_EMPTY_ALL);
			while (rows.HasMoreTokens()) {
				const wxString row = rows.GetNextToken();
				g->DrawText(row, pad, lineY);
				lineY += lineHeight;
			}
		}

		wxColour FillColour() const {
			const Theme& theme = Theme::Get();
			if (this->side == StudyCardSide::Back) {
				return theme.color.studyBack;
			}
			if (this->side == StudyCardSide::Front) {
				return theme.color.studyFront;
			}
			return theme.color.card;
		}

		void ApplyColours() {
			const Theme& theme = Theme::Get();
			const wxColour fill = this->FillColour();
			const wxColour ink = theme.color.label;
			this->textHost->SetBackgroundColour(fill);
			this->text->SetBackgroundColour(fill);
			this->text->SetForegroundColour(ink);
			this->centeredText->SetBackgroundColour(fill);
			this->centeredText->SetForegroundColour(ink);
			this->caption->SetBackgroundColour(fill);
			this->caption->SetForegroundColour(ink);
			if (this->side == StudyCardSide::Back) {
				this->caption->SetLabel("Back");
				this->sizer->Show(this->caption, true);
			} else if (this->side == StudyCardSide::Front) {
				this->caption->SetLabel("Front");
				this->sizer->Show(this->caption, true);
			} else {
				this->sizer->Show(this->caption, false);
			}
			this->caption->Refresh();
			this->text->Refresh();
		}

		void Rewrap() {
			const int pad = this->ContentPad();
			int wrapWidth = this->baseWidth > 0 ? this->baseWidth : this->GetClientSize().GetWidth() - 2 * pad;
			const int minWrap = this->FromDIP(Theme::Get().size.minWrap);
			if (wrapWidth < minWrap) {
				if (this->lastWrap != -1) {
					this->text->SetLabel(this->raw);
					this->centeredText->SetLabel(this->raw);
					this->lastWrap = -1;
				}
				this->ApplyBodyAlignment();
				return;
			}
			if (this->lastWrap != wrapWidth) {
				this->lastWrap = wrapWidth;
				this->ApplyColours();
				const wxString wrapped = WrapToWidth(this->text, this->raw, wrapWidth);
				this->text->SetLabel(wrapped);
				this->centeredText->SetLabel(wrapped);
				this->text->InvalidateBestSize();
				this->centeredText->InvalidateBestSize();
			}
			this->ApplyBodyAlignment();
			this->Layout();
		}

		void ApplyBodyAlignment() {
			const bool center = (this->side == StudyCardSide::Front || this->side == StudyCardSide::Back)
				&& this->raw.length() < 40;
			this->textSizer->Show(this->text, !center);
			this->textSizer->Show(this->centeredText, center);
		}

		void OnSize(wxSizeEvent& event) {
			if (std::abs(this->visualScale - 1.0) > 0.001) {
				event.Skip();
				return;
			}
			// A move can report the same size. Laying out again shifts the words
			// while the card body is only partly on screen.
			if (this->sliding && event.GetSize() == this->laidOutSize) {
				event.Skip();
				return;
			}
			this->laidOutSize = event.GetSize();
			if (!this->wrapping) {
				this->wrapping = true;
				this->Rewrap();
				this->wrapping = false;
			}
			event.Skip();
		}

		void PaintFace(wxGCDC& gc, const wxSize& size) {
			const Theme& theme = Theme::Get();
			if (std::abs(this->visualScale - 1.0) > 0.001) {
				theme.FillCanvas(gc, this, size);
				wxGraphicsContext* g = gc.GetGraphicsContext();
				if (g == nullptr) {
					return;
				}
				const int pageWidth = std::max(1, static_cast<int>(size.GetWidth() / this->visualScale));
				const int pageHeight = std::max(1, static_cast<int>(size.GetHeight() / this->visualScale));
				g->PushState();
				g->Scale(this->visualScale, this->visualScale);
				this->DrawScaled(gc, pageWidth, pageHeight);
				g->PopState();
				return;
			}
			const wxColour fill = this->FillColour();
			theme.FillCanvas(gc, this, size);
			theme.DrawRounded(
				gc,
				wxRect(0, 0, size.GetWidth() - 1, size.GetHeight() - 1),
				theme.Dip(this, theme.radius.md),
				fill,
				fill
			);
		}

		void OnPaint(wxPaintEvent&) {
			const wxSize size = this->GetClientSize();
			if (size.GetWidth() < 2 || size.GetHeight() < 2) {
				wxPaintDC dc(this);
				return;
			}
			// GDI+ on the window DC clears pixels outside a partial update.
			// Draw the whole card into a bitmap, then copy that bitmap across.
			wxAutoBufferedPaintDC dc(this);
			wxGCDC gc(dc);
			this->PaintFace(gc, size);
		}
};

#ifdef __WXMSW__
// Moving a card leaves its old face in the gap. Hold the host, place both
// cards, then paint the host and the study page that composites it.
struct HostRedraw {
	wxWindow* host;
	explicit HostRedraw(wxWindow* window)
		: host(window) {
		const HWND hwnd = this->Handle();
		if (hwnd != nullptr) {
			::SendMessage(hwnd, WM_SETREDRAW, FALSE, 0);
		}
	}
	~HostRedraw() {
		const HWND hwnd = this->Handle();
		if (hwnd == nullptr) {
			return;
		}
		::SendMessage(hwnd, WM_SETREDRAW, TRUE, 0);
		::RedrawWindow(
			hwnd,
			nullptr,
			nullptr,
			RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW | RDW_NOERASE
		);
		wxWindow* parent = this->host->GetParent();
		if (parent == nullptr) {
			return;
		}
		const HWND parentHwnd = static_cast<HWND>(parent->GetHandle());
		if (parentHwnd == nullptr) {
			return;
		}
		RECT rect;
		::GetWindowRect(hwnd, &rect);
		::MapWindowPoints(HWND_DESKTOP, parentHwnd, reinterpret_cast<POINT*>(&rect), 2);
		::RedrawWindow(
			parentHwnd,
			&rect,
			nullptr,
			RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW | RDW_NOERASE
		);
	}
	HostRedraw(const HostRedraw&) = delete;
	HostRedraw& operator=(const HostRedraw&) = delete;

	HWND Handle() const {
		if (this->host == nullptr) {
			return nullptr;
		}
		return static_cast<HWND>(this->host->GetHandle());
	}
};
#else
struct HostRedraw {
	explicit HostRedraw(wxWindow*) {}
};
#endif

inline void PlaceStudyCard(wxWindow* card, int x, int y, int width, int height, bool show) {
	if (card == nullptr) {
		return;
	}
	if (!show) {
		if (card->IsShown()) {
			card->Hide();
		}
		return;
	}
	const wxPoint nextPos(x, y);
	const wxSize nextSize(width, height);
	const bool shown = card->IsShown();
	const bool sameSize = shown && card->GetSize() == nextSize;
	const bool samePlace = sameSize && card->GetPosition() == nextPos;
	if (samePlace) {
		return;
	}
	if (!shown || !sameSize) {
		card->SetSize(nextPos.x, nextPos.y, nextSize.x, nextSize.y);
		if (!shown) {
			card->Show();
		}
	} else {
		card->Move(nextPos);
	}
}

#endif
