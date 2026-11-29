#pragma once
#include <Windows.h>
#include <thread>
#include <atomic>

namespace Nexus
{
	// Displays the client status in the console while logs go to the launcher.
	class ConsoleAnim final
	{
	public:
		ConsoleAnim()  = default;
		~ConsoleAnim() { Stop(); }

		ConsoleAnim(const ConsoleAnim&)            = delete;
		ConsoleAnim& operator=(const ConsoleAnim&) = delete;

		// Start the animation thread (safe to call multiple times)
		void Start();

		// Stop and join the animation thread, restore cursor
		void Stop();

		void SetGameVersion(const char* version) { m_GameVersion.store(version, std::memory_order_release); }

		bool IsRunning() const { return m_Running.load(std::memory_order_relaxed); }

	private:
		void Run();

		std::thread       m_Thread;
		std::atomic<const char*> m_GameVersion{nullptr};
		std::atomic<bool> m_Running{ false };
	};
}
