#ifndef GOOGLE_CLIENT_CONFIG_H
#define GOOGLE_CLIENT_CONFIG_H

#include <string>

struct GoogleClientConfig{
    std::string clientId;
    std::string clientSecret;
};

GoogleClientConfig ParseGoogleClientConfig(const std::string& text);

GoogleClientConfig LoadGoogleClientConfig(const std::string& path = "google_client.json");

// The Mac app looks beside merken-bin, but the client file lives next to Merken.app.
std::string FindGoogleClientConfigPath(const std::string& executablePath, const std::string& currentDirectory);

#endif
