#include "grok_api_service.h"
#include "../../ThirdParty/nlohmann/json.hpp"
#include <iostream>

static const std::string kChatCompletionsUrl = "https://api.x.ai/v1/chat/completions";
static const std::string kModel = "grok-4.3";

static void LogGrokError(const std::string& operation, int statusCode, const std::string& detail) {
	std::cerr << "[GrokApi] " << operation << " failed with status code " << statusCode << ": " << detail << std::endl;
}

static std::string ExtractGrokErrorMessage(const std::string& body) {
	nlohmann::json parsed = nlohmann::json::parse(body, nullptr, false);
	if (parsed.is_object() && parsed.contains("error") && parsed["error"].is_object()) {
		return parsed["error"].value("message", "Unknown error");
	}
	return body.substr(0, 200);
}

static std::string DescribeFailure(const HttpResponse& response) {
	if (!response.error.empty()) {
		return response.error;
	}
	return ExtractGrokErrorMessage(response.body);
}

static std::string ExtractText(const nlohmann::json& parsed) {
	if (!parsed.is_object()) {
		return "";
	}
	auto choices = parsed.find("choices");
	if (choices == parsed.end() || !choices->is_array() || choices->empty()) {
		return "";
	}
	const nlohmann::json& firstChoice = (*choices)[0];
	if (!firstChoice.is_object()) {
		return "";
	}
	auto message = firstChoice.find("message");
	if (message == firstChoice.end() || !message->is_object()) {
		return "";
	}
	auto content = message->find("content");
	if (content == message->end() || !content->is_string()) {
		return "";
	}
	return content->get<std::string>();
}

std::string GrokApiService::GenerateResponse(const std::string& prompt, const std::string& apiKey) {
	if (apiKey.empty() || prompt.empty()) {
		LogGrokError("GenerateResponse", 0, "API key or prompt is empty");
		return "";
	}

	try {
		nlohmann::json requestBody = {
			{"model", kModel},
			{"stream", false},
			{"reasoning_effort", "none"},
			{"messages", nlohmann::json::array({
				{
					{"role", "user"},
					{"content", prompt}
				}
			})}
		};
		const std::string jsonBody = requestBody.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
		HttpResponse response = this->httpClient.PostJson(kChatCompletionsUrl, jsonBody, {
			{"Authorization", "Bearer " + apiKey}
		});
		if (!response.Ok()) {
			LogGrokError("GenerateResponse", response.statusCode, DescribeFailure(response));
			return "";
		}

		nlohmann::json parsed = nlohmann::json::parse(response.body, nullptr, false);
		if (parsed.is_discarded()) {
			LogGrokError("GenerateResponse", response.statusCode, "Response was not valid JSON");
			return "";
		}
		const std::string text = ExtractText(parsed);
		if (text.empty()) {
			LogGrokError("GenerateResponse", response.statusCode, "Response contained no text.");
		}
		return text;
	} catch (const std::exception& error) {
		LogGrokError("GenerateResponse", 0, error.what());
	}
	return "";
}
