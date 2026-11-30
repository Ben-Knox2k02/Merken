#ifndef UPDATE_USER_PROFILE_REQUEST_H
#define UPDATE_USER_PROFILE_REQUEST_H

#include <string>

struct UpdateUserProfileRequest {
	std::string displayName;
	std::string note;
	bool usesAiStudy;
};

#endif
