#include "profile_dialog.h"
#include "centered_message.h"
#include "theme.h"
#include "theme_preference.h"
#include "mainframe.h"
#include "app.h"
#include "../../Application/UseCases/Profile/UpdateUserProfile/update_user_profile_usecase.h"

wxDECLARE_APP(App);

ProfileDialog::ProfileDialog(wxWindow* parent, const GetUserProfileResponse& profile)
	: wxDialog(
		wxGetTopLevelParent(parent),
		wxID_ANY,
		"Edit Profile",
		wxDefaultPosition,
		wxDefaultSize,
		wxDEFAULT_DIALOG_STYLE
	) {
	const int gap = this->FromDIP(10);
	const int fieldGap = this->FromDIP(12);
	const int pad = this->FromDIP(16);
	wxFlexGridSizer* fields = new wxFlexGridSizer(2, gap, fieldGap);
	fields->AddGrowableCol(1, 1);

	fields->Add(new wxStaticText(this, wxID_ANY, "Name:"), 0, wxALIGN_CENTER_VERTICAL);
	this->nameCtrl = new wxTextCtrl(this, wxID_ANY, wxString(profile.displayName));
	fields->Add(this->nameCtrl, 1, wxEXPAND);

	fields->Add(new wxStaticText(this, wxID_ANY, "Note:"), 0, wxALIGN_CENTER_VERTICAL);
	this->noteCtrl = new wxTextCtrl(this, wxID_ANY, wxString(profile.note));
	fields->Add(this->noteCtrl, 1, wxEXPAND);

	fields->Add(new wxStaticText(this, wxID_ANY, "Theme:"), 0, wxALIGN_CENTER_VERTICAL);
	this->themeChoice = new wxChoice(this, wxID_ANY);
	this->themeChoice->Append("Light");
	this->themeChoice->Append("Dark");
	this->themeChoice->SetSelection(Theme::IsDarkAppearance() ? 1 : 0);
	fields->Add(this->themeChoice, 1, wxEXPAND);
	this->keptUsesAiStudy = profile.usesAiStudy;

	wxButton* okButton = new wxButton(this, wxID_ANY, "OK");
	wxButton* cancelButton = new wxButton(this, wxID_CANCEL, "Cancel");
	ApplyButtonPadding(okButton);
	ApplyButtonPadding(cancelButton);
	okButton->SetDefault();
	wxBoxSizer* buttons = new wxBoxSizer(wxHORIZONTAL);
	buttons->AddStretchSpacer(1);
	buttons->Add(okButton, 0, wxRIGHT, this->FromDIP(8));
	buttons->Add(cancelButton, 0);

	wxBoxSizer* root = new wxBoxSizer(wxVERTICAL);
	root->Add(fields, 0, wxEXPAND | wxALL, pad);
	root->Add(buttons, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, pad);
	this->SetSizer(root);
	this->Fit();
	const int width = this->FromDIP(480);
	const int height = this->GetSize().GetHeight();
	const wxSize size(width > this->GetSize().GetWidth() ? width : this->GetSize().GetWidth(), height);
	this->SetMinSize(size);
	this->SetSize(size);
	Theme::Get().StyleDialog(this);
	this->Layout();
	this->CentreOnParent();

	okButton->Bind(wxEVT_BUTTON, &ProfileDialog::OnSave, this);
}

void ProfileDialog::OnSave(wxCommandEvent&) {
	UpdateUserProfileRequest request;
	request.displayName = this->nameCtrl->GetValue().ToStdString();
	request.note = this->noteCtrl->GetValue().ToStdString();
	request.usesAiStudy = this->keptUsesAiStudy;

	auto useCase = wxGetApp().GetInjector().create<UpdateUserProfileUseCase>();
	if (!useCase.Execute(request)) {
		ShowCenteredMessage(this, "Could not save your profile.", "Edit Profile", wxOK | wxICON_ERROR);
		return;
	}
	const bool dark = this->themeChoice->GetSelection() == 1;
	if (!SaveAndApplyTheme(dark)) {
		ShowCenteredMessage(this, "Could not save the theme.", "Edit Profile", wxOK | wxICON_ERROR);
		return;
	}
	// This dialog is itself a top-level window, so GetTopLevelParent returns
	// the dialog. Walk the owner chain to reach MainFrame.
	for (wxWindow* window = this->GetParent(); window != nullptr; window = window->GetParent()) {
		if (auto* frame = dynamic_cast<MainFrame*>(window)) {
			frame->ApplyTheme();
			break;
		}
	}
	this->EndModal(wxID_OK);
}
