#ifndef DAY_SCHEDULE_H
#define DAY_SCHEDULE_H

#include <vector>
#include <wx/wx.h>
#include "../../Application/UseCases/Calendar/GetEvents/event_response.h"

// One selected day, drawn as hour rows. An event is a block from its start
// to its end. Events with no clock time sit in a band above the hours.
class DaySchedule : public wxPanel {
	public:
		explicit DaySchedule(wxWindow* parent);

		void SetDay(const Date& date, const std::vector<EventResponse>& events);
		int SelectedEventId() const;
		void SelectEvent(int eventId);
		void UseBackground(const wxColour& background);

	private:
		class HourGrid;
		class AllDayBand;

		Date day;
		std::vector<EventResponse> events;
		int selectedId = 0;
		HourGrid* hourGrid = nullptr;
		AllDayBand* allDayBand = nullptr;

		void Select(int eventId);
		void NotifySelection();

		friend class HourGrid;
		friend class AllDayBand;
};

#endif
