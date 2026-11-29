#ifndef TODAY_EVENTS_PANEL_H
#define TODAY_EVENTS_PANEL_H

#include <wx/wx.h>
#include <vector>

struct EventResponse;

class TodayEventsPanel : public wxPanel {
	public:
		explicit TodayEventsPanel(wxWindow* parent);

		void LoadToday();
		void FitVisibleCards();
		void ApplyTheme();

	private:
		wxWindow* closeButton;
		wxStaticText* heading;
		wxPanel* scroller;
		wxBoxSizer* listSizer;
		wxStaticText* emptyMessage;
		wxButton* showAllButton;
		std::vector<wxWindow*> rows;
		bool fitting;

		void AddEvent(const EventResponse& event);
		void ShowFittingCards();
		void BindOpen(wxWindow* window, int calendarEventId);
		void OpenEvent(int calendarEventId);
		void OnClose(wxCommandEvent& event);
		void OnShowAll(wxCommandEvent& event);
		void OnSize(wxSizeEvent& event);
		void OnPaint(wxPaintEvent& event);
		wxSize DoGetBestSize() const override;
};

#endif
