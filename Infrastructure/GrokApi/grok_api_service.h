#ifndef GROK_API_SERVICE_H
#define GROK_API_SERVICE_H

#include "../../Application/Services/ai_api_service.h"
#include "../../Application/Services/http_client.h"

class GrokApiService : public IGrokApiService {
	public:
		explicit GrokApiService(IHttpClient& httpClient) : httpClient(httpClient) {}

		std::string GenerateResponse(const std::string& prompt, const std::string& apiKey) override;

	private:
		IHttpClient& httpClient;
};

#endif
