#ifndef ONBOARDING_DIALOG_H
#define ONBOARDING_DIALOG_H

#include <wx/wx.h>
#include <string>

class OnboardingDialog : public wxDialog {
	public:
		explicit OnboardingDialog(wxWindow* parent);

	private:
		enum class Step {
			Welcome,
			Name
		};

		wxPanel* welcomePanel;
		wxPanel* namePanel;
		wxTextCtrl* nameCtrl;
		std::string displayName;
		bool finished;

		void ShowStep(Step step);
		void ApplyChrome();
		void Finish();
		void OnWelcomeContinue(wxCommandEvent& event);
		void OnNameContinue(wxCommandEvent& event);
		void OnNameSkip(wxCommandEvent& event);
		void OnClose(wxCloseEvent& event);
};

#endif
