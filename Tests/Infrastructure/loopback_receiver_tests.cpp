#include "doctest/doctest.h"
#include "../../Infrastructure/Platform/winsock_loopback_receiver.h"
#include "../../Infrastructure/Platform/windows_browser_launcher.h"

#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#endif

TEST_CASE("WindowsBrowserLauncher rejects a non-https address") {
	WindowsBrowserLauncher launcher;
	CHECK_FALSE(launcher.Open("http://127.0.0.1/"));
	CHECK_FALSE(launcher.Open(""));
}

#ifndef _WIN32
TEST_CASE("WinsockLoopbackReceiver accepts the Google redirect on this machine") {
	WinsockLoopbackReceiver receiver;
	const int port = receiver.Start();
	REQUIRE(port > 0);

	std::string target;
	std::thread waiter([&receiver, &target]() {
		target = receiver.WaitForRedirect(5);
	});

	const int client = socket(AF_INET, SOCK_STREAM, 0);
	REQUIRE(client >= 0);
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_port = htons(static_cast<uint16_t>(port));
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	REQUIRE(connect(client, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
	const char request[] = "GET /?code=abc&state=xyz HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
	REQUIRE(send(client, request, sizeof(request) - 1, 0) > 0);
	waiter.join();
	close(client);

	CHECK(target == "/?code=abc&state=xyz");
	receiver.Stop();
}
#endif
