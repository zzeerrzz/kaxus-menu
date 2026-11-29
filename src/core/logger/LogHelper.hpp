#pragma once
#include <filesystem>
#include <fstream>
#include <iostream>
#include "LogPipe.hpp"
#include "ConsoleAnim.hpp"

namespace Nexus
{
#define ADD_COLOR_TO_STREAM(color) "\x1b[" << int(color) << "m"
#define RESET_STREAM_COLOR "\x1b[0m"
#define HEX(value) "0x" << std::hex << std::uppercase << DWORD64(value) << std::dec << std::nouppercase

	class LogHelper final
	{
	public:
		LogHelper(const LogHelper&) = delete;
		LogHelper(LogHelper&&) = delete;
		LogHelper& operator=(const LogHelper&) = delete;
		LogHelper& operator=(LogHelper&&) = delete;

		static void Destroy();
		static bool Init(const std::string_view consoleName, const std::filesystem::path& file, const bool attachConsole = true);
		// Like Init() but skips the console window — logs go to file + launcher pipe only
		static bool InitWithPipe(const std::string_view consoleName, const std::filesystem::path& file);

		static void ToggleConsole(bool toggle);
		static void SetGameVersion(const char* version) { GetInstance().m_Anim.SetGameVersion(version); }

	private:
		LogHelper() {};
		~LogHelper();

		static LogHelper& GetInstance()
		{
			static LogHelper i{};
			return i;
		}

		void DestroyImpl();
		bool InitImpl(const std::string_view consoleName, const std::filesystem::path& file, const bool attachConsole);

		void ToggleConsoleImpl(bool toggle);

		void CloseOutputStreams();
		void OpenOutputStreams();

	private:
		bool m_AttachConsole;
		bool m_DidConsoleExist;

		std::string_view m_ConsoleTitle;
		DWORD m_OriginalConsoleMode;
		HANDLE m_ConsoleHandle;

		std::ofstream m_ConsoleOut;
		std::filesystem::path m_File;
		std::ofstream m_FileOut;

		LogPipe      m_Pipe;
		ConsoleAnim  m_Anim;
	};
}
