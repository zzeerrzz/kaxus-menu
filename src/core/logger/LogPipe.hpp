#pragma once
#include <Windows.h>
#include <winsock2.h>
#include <string>

#pragma comment(lib, "ws2_32.lib")

namespace Nexus
{
	// UDP sender — fires log lines to the launcher on 127.0.0.1:45678.
	// No connection handshake, no blocking, no integrity-level issues.
	class LogPipe final
	{
	public:
		LogPipe()  = default;
		~LogPipe() { Close(); }

		LogPipe(const LogPipe&)            = delete;
		LogPipe& operator=(const LogPipe&) = delete;

		// Initialize the UDP socket. Call once at startup.
		void StartAsync(const char* /*unused*/ = nullptr);

		// Send a single formatted line to the launcher.
		void Write(const std::string& line);

		void Close();

		// UDP is connectionless — always "open" once the socket is created
		bool IsOpen() const { return m_Socket != INVALID_SOCKET; }

	private:
		SOCKET          m_Socket{ INVALID_SOCKET };
		sockaddr_in     m_Addr{};
	};
}
