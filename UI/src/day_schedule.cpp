#include "day_schedule.h"
#include "theme.h"
#include <wx/dcbuffer.h>
#include <algorithm>
#include <cstdio>

namespace {

bool ParseClock(const std::string& clock, int& minutes) {
	int hour = 0;
	int minute = 0;
	if (std::sscanf(clock.c_str(), "%d:%d", &hour, &minute) != 2) {
		return false;
	}
	if (hour < 0 || hour > 23 || minute < 0 || minute > 59) {
		return false;
	}
	minutes = hour * 60 + minute;
	return true;
}

wxString HourLabel(int hour) {
	const bool afternoon = hour >= 12;
	int shown = hour % 12;
	if (shown == 0) {
		shown = 12;
	}
	return wxString::Format("%d %s", shown, afternoon ? "PM" : "AM");
}

wxString ClockLabel(int minutes) {
	const int hour = minutes / 60;
	const int minute = minutes % 60;
	const bool afternoon = hour >= 12;
	int shown = hour % 12;
	if (shown == 0) {
		shown = 12;
	}
	return wxString::Format("%d:%02d %s", shown, minute, afternoon ? "PM" : "AM");
}

wxString Utf8Text(const std::string& value) {
	const wxString text = wxString::FromUTF8(value.c_str());
	if (text.empty() && !value.empty()) {
		return wxString::From8BitData(value.c_str());
	}
	return text;
}

struct TimedEvent {
	int eventId = 0;
	int start = 0;
	int end = 0;
	wxString title;
	int column = 0;
	int columns = 1;
};

std::vector<TimedEvent> LayoutTimed(const std::vector<EventResponse>& events) {
	std::vector<TimedEvent> timed;
	for (const EventResponse& event : events) {
		int start = 0;
		if (!ParseClock(event.startTime, start)) {
			continue;
		}
		int end = start;
		if (!ParseClock(event.endTime, end) || end <= start) {
			end = start + 15;
		}
		if (end > 24 * 60) {
			end = 24 * 60;
		}
		TimedEvent item;
		item.eventId = event.calendarEventId;
		item.start = start;
		item.end = end;
		item.title = Utf8Text(event.title);
		timed.push_back(item);
	}
	std::sort(timed.begin(), timed.end(), [](const TimedEvent& left, const TimedEvent& right) {
		if (left.start != right.start) {
			return left.start < right.start;
		}
		return left.end > right.end;
	});

	std::vector<int> columnEnds;
	for (TimedEvent& item : timed) {
		size_t column = 0;
		while (column < columnEnds.size() && columnEnds[column] > item.start) {
			column += 1;
		}
		if (column == columnEnds.size()) {
			columnEnds.push_back(item.end);
		} else {
			columnEnds[column] = item.end;
		}
		item.column = static_cast<int>(column);
	}

	size_t clusterBegin = 0;
	while (clusterBegin < timed.size()) {
		int clusterEnd = timed[clusterBegin].end;
		int widest = timed[clusterBegin].column;
		size_t clusterLast = clusterBegin;
		for (size_t index = clusterBegin + 1; index < timed.size(); ++index) {
			if (timed[index].start >= clusterEnd) {
				break;
			}
			if (timed[index].end > clusterEnd) {
				clusterEnd = timed[index].end;
			}
			if (timed[index].column > widest) {
				widest = timed[index].column;
			}
			clusterLast = index;
		}
		for (size_t index = clusterBegin; index <= clusterLast; ++index) {
			timed[index].columns = widest + 1;
		}
		clusterBegin = clusterLast + 1;
	}
	return timed;
}

bool IsToday(const Date& date) {
	const wxDateTime today = wxDateTime::Today();
	return today.IsValid()
		&& today.GetYear() == date.GetYear()
		&& static_cast<int>(today.GetMonth()) + 1 == date.GetMonth()
		&& today.GetDay() == date.GetDay();
}

int NowMinute() {
	const wxDateTime now = wxDateTime::Now();
	if (!now.IsValid()) {
		return -1;
	}
	return now.GetHour() * 60 + now.GetMinute();
}

}

class DaySchedule::AllDayBand : public wxPanel {
	public:
		explicit AllDayBand(DaySchedule* owner)
			: wxPanel(owner), owner(owner) {
			this->SetBackgroundStyle(wxBG_STYLE_PAINT);
			this->Bind(wxEVT_PAINT, &AllDayBand::OnPaint, this);
			this->Bind(wxEVT_LEFT_UP, &AllDayBand::OnClick, this);
		}

		void Sync() {
			const int count = this->Count();
			if (count == 0) {
				this->Hide();
				this->SetMinSize(wxSize(-1, 0));
				return;
			}
			const int chip = this->FromDIP(28);
			const int gap = this->FromDIP(4);
			const int pad = this->FromDIP(8);
			this->Show();
			this->SetMinSize(wxSize(-1, pad + count * chip + (count - 1) * gap + pad));
		}

	private:
		DaySchedule* owner;

		int Count() const {
			int count = 0;
			for (const EventResponse& event : this->owner->events) {
				int ignored = 0;
				if (!ParseClock(event.startTime, ignored)) {
					count += 1;
				}
			}
			return count;
		}

		wxRect ChipRect(int index) const {
			const int gutter = this->FromDIP(64);
			const int chip = this->FromDIP(28);
			const int gap = this->FromDIP(4);
			const int pad = this->FromDIP(8);
			const int x = gutter;
			const int width = this->GetClientSize().GetWidth() - gutter - pad;
			return wxRect(x, pad + index * (chip + gap), width < 1 ? 1 : width, chip);
		}

		void OnPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxColour background = this->GetBackgroundColour();
			dc.SetBackground(wxBrush(background));
			dc.Clear();
			const Theme& theme = Theme::Get();
			dc.SetFont(this->GetFont().Smaller());
			dc.SetTextForeground(theme.color.secondaryLabel);
			const wxString rail = "All day";
			const wxSize railSize = dc.GetTextExtent(rail);
			dc.DrawText(rail, this->FromDIP(8), (this->GetClientSize().GetHeight() - railSize.GetHeight()) / 2);

			dc.SetFont(this->GetFont());
			int index = 0;
			for (const EventResponse& event : this->owner->events) {
				int ignored = 0;
				if (ParseClock(event.startTime, ignored)) {
					continue;
				}
				const wxRect rect = this->ChipRect(index);
				const bool selected = event.calendarEventId == this->owner->selectedId;
				dc.SetPen(wxPen(selected ? theme.color.accent : theme.color.border));
				dc.SetBrush(wxBrush(theme.color.studyBack));
				dc.DrawRoundedRectangle(rect, this->FromDIP(theme.radius.sm));
				dc.SetTextForeground(theme.color.label);
				const wxString title = Utf8Text(event.title);
				dc.SetClippingRegion(rect.Deflate(this->FromDIP(8), 0));
				const wxSize extent = dc.GetTextExtent(title);
				dc.DrawText(
					title,
					rect.x + this->FromDIP(8),
					rect.y + (rect.height - extent.GetHeight()) / 2
				);
				dc.DestroyClippingRegion();
				index += 1;
			}

			dc.SetPen(theme.HairlinePen());
			dc.DrawLine(0, this->GetClientSize().GetHeight() - 1, this->GetClientSize().GetWidth(), this->GetClientSize().GetHeight() - 1);
		}

		void OnClick(wxMouseEvent& event) {
			int index = 0;
			for (const EventResponse& item : this->owner->events) {
				int ignored = 0;
				if (ParseClock(item.startTime, ignored)) {
					continue;
				}
				if (this->ChipRect(index).Contains(event.GetPosition())) {
					this->owner->Select(item.calendarEventId);
					return;
				}
				index += 1;
			}
			this->owner->Select(0);
		}
};

class DaySchedule::HourGrid : public wxScrolledWindow {
	public:
		explicit HourGrid(DaySchedule* owner)
			: wxScrolledWindow(owner, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL),
			  owner(owner) {
			this->SetBackgroundStyle(wxBG_STYLE_PAINT);
			this->SetScrollRate(0, this->FromDIP(16));
			this->ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_DEFAULT);
			// The scrollable day is taller than the window. Its preferred size
			// must stay small, or the main frame grows to fit all 24 hours.
			this->SetMinSize(this->FromDIP(wxSize(120, 120)));
			this->Bind(wxEVT_PAINT, &HourGrid::OnPaint, this);
			this->Bind(wxEVT_SIZE, &HourGrid::OnSize, this);
			this->Bind(wxEVT_LEFT_UP, &HourGrid::OnClick, this);
		}

		wxSize DoGetBestSize() const override {
			return this->FromDIP(wxSize(120, 120));
		}

		wxSize GetBestVirtualSize() const override {
			return this->FromDIP(wxSize(120, 120));
		}

		void Sync(bool scrollToContent) {
			this->pendingScroll = scrollToContent;
			this->UpdateVirtualSize();
			this->Refresh();
		}

	private:
		DaySchedule* owner;
		bool pendingScroll = true;

		int HourHeight() const {
			return this->FromDIP(64);
		}

		int Gutter() const {
			return this->FromDIP(64);
		}

		int TopPad() const {
			return this->FromDIP(10);
		}

		int YFor(int minutes) const {
			return this->TopPad() + minutes * this->HourHeight() / 60;
		}

		void UpdateVirtualSize() {
			const int height = this->TopPad() + 24 * this->HourHeight() + this->FromDIP(12);
			int width = this->GetClientSize().GetWidth();
			if (width < 1) {
				width = 1;
			}
			this->SetVirtualSize(width, height);
			if (!this->pendingScroll || this->GetClientSize().GetHeight() < 1) {
				return;
			}
			int minute = 8 * 60;
			if (IsToday(this->owner->day)) {
				const int now = NowMinute();
				if (now >= 0) {
					minute = now - 60;
				}
			} else {
				const std::vector<TimedEvent> timed = LayoutTimed(this->owner->events);
				if (!timed.empty()) {
					minute = timed.front().start - 30;
				}
			}
			if (minute < 0) {
				minute = 0;
			}
			int unitX = 0;
			int unitY = 0;
			this->GetScrollPixelsPerUnit(&unitX, &unitY);
			if (unitY < 1) {
				unitY = 1;
			}
			this->Scroll(0, this->YFor(minute) / unitY);
			this->pendingScroll = false;
		}

		wxRect BlockRect(const TimedEvent& item) const {
			const int left = this->Gutter() + this->FromDIP(6);
			const int rightPad = this->FromDIP(8);
			int width = this->GetClientSize().GetWidth() - left - rightPad;
			if (width < 1) {
				width = 1;
			}
			const int gap = this->FromDIP(4);
			const int columns = item.columns < 1 ? 1 : item.columns;
			const int lane = (width - gap * (columns - 1)) / columns;
			const int x = left + item.column * (lane + gap);
			int top = this->YFor(item.start);
			int bottom = this->YFor(item.end);
			const int minHeight = this->FromDIP(36);
			if (bottom < top + minHeight) {
				bottom = top + minHeight;
			}
			return wxRect(x, top, lane < 1 ? 1 : lane, bottom - top);
		}

		void OnSize(wxSizeEvent& event) {
			this->UpdateVirtualSize();
			event.Skip();
		}

		void OnPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			this->DoPrepareDC(dc);
			const wxColour background = this->GetBackgroundColour();
			dc.SetBackground(wxBrush(background));
			dc.Clear();

			const Theme& theme = Theme::Get();
			const int gutter = this->Gutter();
			const int hourHeight = this->HourHeight();
			const int width = this->GetVirtualSize().GetWidth();
			dc.SetPen(theme.HairlinePen());
			dc.SetFont(this->GetFont().Smaller());
			for (int hour = 0; hour <= 24; ++hour) {
				const int y = this->YFor(hour * 60);
				dc.SetPen(theme.HairlinePen());
				dc.DrawLine(gutter, y, width, y);
				if (hour < 24) {
					const wxString label = HourLabel(hour);
					const wxSize extent = dc.GetTextExtent(label);
					dc.SetTextForeground(theme.color.secondaryLabel);
					dc.DrawText(label, this->FromDIP(6), y - extent.GetHeight() / 2);
				}
			}
			dc.SetPen(theme.HairlinePen());
			dc.DrawLine(gutter, this->YFor(0), gutter, this->YFor(24 * 60));

			const std::vector<TimedEvent> timed = LayoutTimed(this->owner->events);
			dc.SetFont(this->GetFont());
			for (const TimedEvent& item : timed) {
				const wxRect rect = this->BlockRect(item);
				const bool selected = item.eventId == this->owner->selectedId;
				dc.SetPen(wxPen(selected ? theme.color.accent : theme.color.border));
				dc.SetBrush(wxBrush(theme.color.studyBack));
				dc.DrawRoundedRectangle(rect, this->FromDIP(theme.radius.sm));

				const int inset = this->FromDIP(8);
				wxRect textRect = rect;
				textRect.Deflate(inset, this->FromDIP(4));
				if (textRect.width < 1 || textRect.height < 1) {
					continue;
				}
				dc.SetClippingRegion(textRect);
				dc.SetTextForeground(theme.color.label);
				dc.DrawText(item.title, textRect.x, textRect.y);
				const int titleHeight = dc.GetCharHeight();
				if (textRect.height > titleHeight + this->FromDIP(2)) {
					dc.SetFont(this->GetFont().Smaller());
					dc.SetTextForeground(theme.color.secondaryLabel);
					dc.DrawText(ClockLabel(item.start), textRect.x, textRect.y + titleHeight);
					dc.SetFont(this->GetFont());
				}
				dc.DestroyClippingRegion();
			}

			if (IsToday(this->owner->day)) {
				const int now = NowMinute();
				if (now >= 0) {
					const int y = this->YFor(now);
					dc.SetPen(wxPen(theme.color.accent, 1, wxPENSTYLE_DOT));
					dc.DrawLine(0, y, width, y);
					dc.SetBrush(wxBrush(theme.color.accent));
					dc.SetPen(*wxTRANSPARENT_PEN);
					dc.DrawCircle(this->FromDIP(4), y, this->FromDIP(3));
					dc.SetFont(this->GetFont().Smaller());
					dc.SetTextForeground(theme.color.accent);
					dc.DrawText(ClockLabel(now), this->FromDIP(10), y - dc.GetCharHeight());
				}
			}
		}

		void OnClick(wxMouseEvent& event) {
			int x = 0;
			int y = 0;
			this->CalcUnscrolledPosition(event.GetX(), event.GetY(), &x, &y);
			const wxPoint point(x, y);
			const std::vector<TimedEvent> timed = LayoutTimed(this->owner->events);
			for (auto it = timed.rbegin(); it != timed.rend(); ++it) {
				if (this->BlockRect(*it).Contains(point)) {
					this->owner->Select(it->eventId);
					return;
				}
			}
			this->owner->Select(0);
		}
};

DaySchedule::DaySchedule(wxWindow* parent)
	: wxPanel(parent),
	  day(Date::Create(1970, 1, 1).value()) {
	this->hourGrid = new HourGrid(this);
	this->allDayBand = new AllDayBand(this);
	wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
	sizer->Add(this->allDayBand, 0, wxEXPAND);
	sizer->Add(this->hourGrid, 1, wxEXPAND);
	this->SetSizer(sizer);
	this->allDayBand->Hide();
}

void DaySchedule::SetDay(const Date& date, const std::vector<EventResponse>& events) {
	const int previous = this->selectedId;
	this->day = date;
	this->events = events;
	bool stillThere = false;
	for (const EventResponse& event : this->events) {
		if (event.calendarEventId == previous) {
			stillThere = true;
			break;
		}
	}
	this->selectedId = stillThere ? previous : 0;
	this->allDayBand->Sync();
	this->hourGrid->Sync(true);
	this->Layout();
	if (this->selectedId != previous) {
		this->NotifySelection();
	}
}

int DaySchedule::SelectedEventId() const {
	return this->selectedId;
}

void DaySchedule::UseBackground(const wxColour& background) {
	this->SetBackgroundColour(background);
	if (this->hourGrid != nullptr) {
		this->hourGrid->SetBackgroundColour(background);
		this->hourGrid->Refresh();
	}
	if (this->allDayBand != nullptr) {
		this->allDayBand->SetBackgroundColour(background);
		this->allDayBand->Refresh();
	}
}

void DaySchedule::Select(int eventId) {
	if (this->selectedId == eventId) {
		return;
	}
	this->selectedId = eventId;
	if (this->hourGrid != nullptr) {
		this->hourGrid->Refresh();
	}
	if (this->allDayBand != nullptr) {
		this->allDayBand->Refresh();
	}
	this->NotifySelection();
}

void DaySchedule::NotifySelection() {
	wxCommandEvent changed(wxEVT_BUTTON, this->GetId());
	changed.SetEventObject(this);
	this->ProcessWindowEvent(changed);
}
