#include "doctest/doctest.h"
#include <string>
#include "../Fakes/fake_http_client.h"
#include "../../Infrastructure/GrokApi/grok_api_service.h"
#include "../../ThirdParty/nlohmann/json.hpp"

namespace {

const char* kChatCompletionsUrl = "https://api.x.ai/v1/chat/completions";

std::string MakeSuccessBody(const std::string& text) {
	nlohmann::json message;
	message["role"] = "assistant";
	message["content"] = text;

	nlohmann::json choice;
	choice["index"] = 0;
	choice["message"] = message;
	choice["finish_reason"] = "stop";

	nlohmann::json body;
	body["choices"] = nlohmann::json::array({choice});
	return body.dump();
}

bool ReadSentPrompt(const std::string& body, std::string& outPrompt) {
	nlohmann::json sent = nlohmann::json::parse(body, nullptr, false);
	if (sent.is_discarded() || !sent.is_object()) {
		return false;
	}
	try {
		outPrompt = sent.at("messages").at(0).at("content").get<std::string>();
	} catch (const std::exception&) {
		return false;
	}
	return true;
}

}

TEST_CASE("GrokApiService returns the reply text and sends the prompt unchanged") {
	FakeHttpClient http;
	GrokApiService service(http);
	const std::string text = "What is the \"powerhouse\" of the cell?";
	http.QueueResponse(200, MakeSuccessBody(text));

	CHECK(service.GenerateResponse(text, "key") == text);

	std::string sent;
	REQUIRE(ReadSentPrompt(http.lastBody, sent));
	CHECK(sent == text);
	CHECK(http.postCallCount == 1);
	CHECK(http.lastUrl == kChatCompletionsUrl);
	CHECK(http.LastHeaderValue("Authorization") == "Bearer key");
	nlohmann::json body = nlohmann::json::parse(http.lastBody, nullptr, false);
	REQUIRE(body.is_object());
	CHECK(body["model"] == "grok-4.3");
	CHECK(body["stream"] == false);
	CHECK(body["reasoning_effort"] == "none");
}

TEST_CASE("GrokApiService does not call Grok without a key or a prompt") {
	FakeHttpClient http;
	GrokApiService service(http);
	http.QueueResponse(200, MakeSuccessBody("should not be used"));

	CHECK(service.GenerateResponse("hi", "").empty());
	CHECK(service.GenerateResponse("", "key").empty());
	CHECK(http.postCallCount == 0);
}

TEST_CASE("GrokApiService returns nothing when Grok rejects the call") {
	FakeHttpClient http;
	GrokApiService service(http);
	http.QueueResponse(401, R"({"error":{"message":"Invalid API key"}})");

	CHECK(service.GenerateResponse("hi", "key").empty());
	CHECK(http.postCallCount == 1);
}

TEST_CASE("GrokApiService returns nothing when the reply has no text") {
	FakeHttpClient http;
	GrokApiService service(http);
	http.QueueResponse(200, R"({"choices":[{"message":{"role":"assistant"}}]})");

	CHECK(service.GenerateResponse("hi", "key").empty());
	CHECK(http.postCallCount == 1);
}
