#ifndef PROFILE_DIALOG_H
#define PROFILE_DIALOG_H

#include <wx/wx.h>
#include "../../Application/UseCases/Profile/GetUserProfile/get_user_profile_response.h"

class ProfileDialog : public wxDialog {
	public:
		ProfileDialog(wxWindow* parent, const GetUserProfileResponse& profile);

		wxTextCtrl* nameCtrl;
		wxTextCtrl* noteCtrl;
		wxChoice* themeChoice;

		void OnSave(wxCommandEvent& event);

	private:
		bool keptUsesAiStudy;
};

#endif
