#include "Localization.hpp"

#include "core/commands/ListCommand.hpp"
#include "core/filemgr/FileMgr.hpp"

#include <ShlObj.h>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <vector>

namespace Nexus::Localization
{
	static ListCommand g_MenuLanguage{
		"menulanguage",
		"Menu Language",
		"Selects the language used by the Nexus interface and help text.",
		{{0, "[US] English"}, {1, "[FR] Français"}, {2, "[ES] Español"}},
		0};

	static std::shared_mutex g_TranslationMutex;
	static nlohmann::json g_Translations = nlohmann::json::object();
	static int g_LoadedLanguage = -1;
	static std::atomic_uint64_t g_Revision{1};
	static bool g_PreferenceInitialized = false;
	static int g_PersistedLanguage = -1;
	struct DynamicTranslation
	{
		std::vector<std::string> sourceParts;
		std::vector<std::string> translatedParts;
	};
	static std::vector<DynamicTranslation> g_DynamicTranslations;

	static std::vector<std::string> SplitFormatParts(std::string_view value)
	{
		std::vector<std::string> parts;
		size_t cursor = 0;
		while (true)
		{
			const auto open = value.find('{', cursor);
			if (open == std::string_view::npos)
				break;
			const auto close = value.find('}', open + 1);
			if (close == std::string_view::npos)
				return {};
			parts.emplace_back(value.substr(cursor, open - cursor));
			cursor = close + 1;
		}
		if (parts.empty())
			return {};
		parts.emplace_back(value.substr(cursor));
		return parts;
	}

	static std::string MatchDynamic(std::string_view text, const DynamicTranslation& pattern)
	{
		if (pattern.sourceParts.size() != pattern.translatedParts.size() || pattern.sourceParts.size() < 2)
			return {};
		if (!text.starts_with(pattern.sourceParts.front()))
			return {};

		std::vector<std::string_view> values;
		size_t cursor = pattern.sourceParts.front().size();
		for (size_t i = 1; i < pattern.sourceParts.size(); ++i)
		{
			const auto& delimiter = pattern.sourceParts[i];
			const size_t end = delimiter.empty() && i + 1 == pattern.sourceParts.size() ? text.size() : text.find(delimiter, cursor);
			if (end == std::string_view::npos)
				return {};
			values.emplace_back(text.substr(cursor, end - cursor));
			cursor = end + delimiter.size();
		}
		if (cursor != text.size())
			return {};

		std::string result = pattern.translatedParts.front();
		for (size_t i = 0; i < values.size(); ++i)
		{
			result += values[i];
			result += pattern.translatedParts[i + 1];
		}
		return result;
	}

	static const char* LanguageCode(int language)
	{
		switch (language)
		{
		case 1: return "fr";
		case 2: return "es";
		default: return "en";
		}
	}

	std::filesystem::path GetLanguageDirectory()
	{
		auto folder = FileMgr::GetProjectFolder("./languages");
		return folder.Path();
	}

	// Language files come from %APPDATA%\NexusV2\languages (dev builds) or Documents\Nexus\languages (installed by the
	// launcher's assets pack). When both exist, the most recently written one wins.
	static std::filesystem::path ResolveLanguageFile(const std::string& fileName)
	{
		std::vector<std::filesystem::path> candidates{GetLanguageDirectory() / fileName};
		char documents[MAX_PATH]{};
		if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, documents)))
			candidates.push_back(std::filesystem::path(documents) / "Nexus" / "languages" / fileName);

		std::filesystem::path best = candidates.front();
		std::filesystem::file_time_type bestTime{};
		bool found = false;
		for (const auto& candidate : candidates)
		{
			std::error_code ec;
			if (!std::filesystem::is_regular_file(candidate, ec))
				continue;
			const auto time = std::filesystem::last_write_time(candidate, ec);
			if (!found || time > bestTime)
			{
				best = candidate;
				bestTime = time;
				found = true;
			}
		}
		return best;
	}

	static void LoadLanguageLocked(int language)
	{
		g_Translations = nlohmann::json::object();
		g_DynamicTranslations.clear();
		const auto path = ResolveLanguageFile(std::string(LanguageCode(language)) + ".json");
		try
		{
			std::ifstream file(path);
			if (file.is_open())
			{
				file >> g_Translations;
				if (g_Translations.contains("strings") && g_Translations["strings"].is_object())
					g_Translations = g_Translations["strings"];
				if (!g_Translations.is_object())
					g_Translations = nlohmann::json::object();
			}
			else
				LOG(WARNING) << "Language file not found: " << path.string();
		}
		catch (const std::exception& error)
		{
			LOG(WARNING) << "Failed to load language file " << path.string() << ": " << error.what();
			g_Translations = nlohmann::json::object();
		}
		for (const auto& [source, translatedValue] : g_Translations.items())
		{
			if (!translatedValue.is_string())
				continue;
			auto sourceParts = SplitFormatParts(source);
			auto translatedParts = SplitFormatParts(translatedValue.get_ref<const std::string&>());
			if (!sourceParts.empty() && sourceParts.size() == translatedParts.size())
				g_DynamicTranslations.push_back({std::move(sourceParts), std::move(translatedParts)});
		}
		g_LoadedLanguage = language;
		g_Revision.fetch_add(1, std::memory_order_relaxed);
	}

	static void EnsureLoaded()
	{
		int language = std::clamp(g_MenuLanguage.GetState(), 0, 2);
		{
			std::shared_lock lock(g_TranslationMutex);
			if (g_LoadedLanguage == language && g_PreferenceInitialized && g_PersistedLanguage == language)
				return;
		}
		std::unique_lock lock(g_TranslationMutex);
		const auto preferencePath = GetLanguageDirectory().parent_path() / "language.json";
		if (!g_PreferenceInitialized)
		{
			try
			{
				std::ifstream preferenceFile(preferencePath);
				nlohmann::json preference;
				if (preferenceFile.is_open() && (preferenceFile >> preference) && preference.contains("language"))
				{
					const auto code = preference["language"].get<std::string>();
					language = code == "fr" ? 1 : code == "es" ? 2 : 0;
					g_MenuLanguage.SetState(language);
				}
			}
			catch (const std::exception& error)
			{
				LOG(WARNING) << "Failed to read shared language preference: " << error.what();
			}
			g_PreferenceInitialized = true;
		}
		if (g_LoadedLanguage != language)
			LoadLanguageLocked(language);
		if (g_PersistedLanguage != language)
		{
			try
			{
				std::filesystem::create_directories(preferencePath.parent_path());
				std::ofstream preferenceFile(preferencePath);
				preferenceFile << nlohmann::json{{"language", LanguageCode(language)}}.dump(2);
				g_PersistedLanguage = language;
			}
			catch (const std::exception& error)
			{
				LOG(WARNING) << "Failed to save shared language preference: " << error.what();
			}
		}
	}

	std::string Translate(std::string_view text)
	{
		if (text.empty())
			return {};
		EnsureLoaded();
		std::shared_lock lock(g_TranslationMutex);
		const auto entry = g_Translations.find(std::string(text));
		if (entry != g_Translations.end() && entry->is_string())
			return entry->get<std::string>();
		for (const auto& pattern : g_DynamicTranslations)
			if (auto translated = MatchDynamic(text, pattern); !translated.empty())
				return translated;
		return std::string(text);
	}

	std::string TranslateLabel(std::string_view text)
	{
		const auto id = text.find("##");
		if (id == std::string_view::npos)
			return Translate(text);
		if (id == 0)
			return std::string(text);
		return Translate(text.substr(0, id)) + std::string(text.substr(id));
	}

	std::string TranslatePath(std::string_view path)
	{
		std::string result;
		size_t start = 0;
		while (start <= path.size())
		{
			const size_t separator = path.find(" > ", start);
			const auto part = path.substr(start, separator == std::string_view::npos ? path.size() - start : separator - start);
			if (!result.empty())
				result += " > ";
			result += Translate(part);
			if (separator == std::string_view::npos)
				break;
			start = separator + 3;
		}
		return result;
	}

	std::uint64_t GetRevision()
	{
		EnsureLoaded();
		return g_Revision.load(std::memory_order_relaxed);
	}

	void Reload()
	{
		std::unique_lock lock(g_TranslationMutex);
		g_LoadedLanguage = -1;
		g_Translations = nlohmann::json::object();
		g_DynamicTranslations.clear();
		g_Revision.fetch_add(1, std::memory_order_relaxed);
	}
}
