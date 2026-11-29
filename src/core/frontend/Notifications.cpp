#include "Notifications.hpp"
#include "core/frontend/manager/styles/Themes.hpp"

#include "core/logger/LogHelper.hpp"
#include "core/backend/FiberPool.hpp"
#include "core/util/Joaat.hpp"
#include "core/frontend/manager/styles/ThemeSettings.hpp"
#include "game/frontend/Menu.hpp"
#include "core/renderer/TextureManager.hpp"
#include "core/renderer/VideoTexture.hpp"

#include <mutex>

namespace Nexus
{
	static constexpr float CARD_WIDTH = 300.0f;
	static constexpr float CARD_HEIGHT = 52.0f;
	static constexpr float CARD_PADDING = 10.0f;
	static constexpr float CARD_SPACING = 6.0f;
	static constexpr float CARD_ROUNDING = 0.0f; // No rounded borders
	static constexpr float ACCENT_BAR_WIDTH = 0.0f;
	static constexpr float PROGRESS_BAR_HEIGHT = 3.0f; // Slightly thicker for visibility
	static constexpr float FADE_SPEED = 6.0f;
	static constexpr float SLIDE_DISTANCE = 30.0f;
	static constexpr float MARGIN = 12.0f;

	static ImU32 ColorWithAlpha(ImVec4 color, float alpha)
	{
		return IM_COL32(
			(int)(color.x * 255),
			(int)(color.y * 255),
			(int)(color.z * 255),
			(int)(alpha * 255));
	}

	Notification Notifications::ShowImpl(std::string title, std::string message, NotificationType type, int duration, std::function<void()> context_function, std::string context_function_name)
	{
		if (title.empty() || message.empty())
			return {};

		auto message_id = Joaat(title + message);

		auto exists = std::find_if(m_Notifications.begin(), m_Notifications.end(), [&](auto& notification) {
			return notification.second.m_Identifier == message_id;
		});

		if (exists != m_Notifications.end())
		{
			exists->second.m_CreatedOn = std::chrono::system_clock::now();
			return {};
		}

		Notification notification{};
		notification.m_Title = title;
		notification.m_Message = message;
		notification.m_Type = type;
		notification.m_CreatedOn = std::chrono::system_clock::now();
		notification.m_Duration = duration;
		notification.m_Identifier = message_id;
		notification.m_Alpha = 0.0f;
		notification.m_Erasing = false;

		if (context_function)
		{
			notification.m_ContextFunc = context_function;
			notification.m_ContextFuncName = context_function_name.empty() ? "Context Function" : context_function_name;
		}

		std::lock_guard<std::mutex> lock(m_mutex);
		m_Notifications.insert(std::make_pair(title + message, notification));

		return notification;
	}

	bool Notifications::EraseImpl(Notification notification)
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		for (auto& [id, n] : m_Notifications)
		{
			if (n.m_Identifier == notification.m_Identifier)
			{
				n.m_Erasing = true;
				return true;
			}
		}

		return false;
	}

	void Notifications::DrawImpl()
	{
		// Native Nexus rows are script graphics and sit below ImGui foreground cards.
		// Queue notifications normally, but defer their drawing until Nexus closes.
		if (IsNexusMenuOpen())
			return;
		auto* drawList = ImGui::GetForegroundDrawList();
		auto displaySize = ImGui::GetIO().DisplaySize;
		float deltaTime = ImGui::GetIO().DeltaTime;



		// ENABLED - Safe Mode: Load animated logo with boomerang effect
		const ImVec4 notificationLogoColor = g_ThemeSettings.NexusOfficialBackgroundColorized
			? g_ThemeSettings.NexusOfficialBackgroundColor
			: ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
		auto* notificationLogo = GetNotificationLogoTexture(notificationLogoColor);
		if (notificationLogo)
			notificationLogo->Update(deltaTime);

		auto position = g_NotifSettings.Position;
		bool showProgressBar = g_NotifSettings.ShowProgressBar;

		bool isRight = (position == NotificationPosition::TopRight || position == NotificationPosition::BottomRight);
		bool isBottom = (position == NotificationPosition::BottomLeft || position == NotificationPosition::BottomRight);

		// Theme accent color
		ImVec4 accent = g_ThemeSettings.AccentColor;

		std::vector<std::string> keysToErase;

		{
			std::lock_guard<std::mutex> lock(m_mutex);
			int index = 0;

			for (auto& [id, notif] : m_Notifications)
			{
				float elapsed = (float)std::chrono::duration_cast<std::chrono::milliseconds>(
					std::chrono::system_clock::now() - notif.m_CreatedOn).count();

				if (elapsed >= notif.m_Duration)
					notif.m_Erasing = true;

				// Alpha animation
				if (!notif.m_Erasing)
				{
					notif.m_Alpha += deltaTime * FADE_SPEED;
					if (notif.m_Alpha > 1.0f)
						notif.m_Alpha = 1.0f;
				}
				else
				{
					notif.m_Alpha -= deltaTime * FADE_SPEED;
					if (notif.m_Alpha <= 0.0f)
					{
						keysToErase.push_back(id);
						continue;
					}
				}

				float alpha = notif.m_Alpha;
				float slideOffset = (1.0f - alpha) * SLIDE_DISTANCE * (isRight ? 1.0f : -1.0f);

				// Card position
				float cardX, cardY;
				float stackOffset = index * (CARD_HEIGHT + CARD_SPACING);

				if (isRight)
					cardX = displaySize.x - CARD_WIDTH - MARGIN + slideOffset;
				else
					cardX = MARGIN + slideOffset;

				if (isBottom)
					cardY = displaySize.y - MARGIN - CARD_HEIGHT - stackOffset;
				else
					cardY = MARGIN + stackOffset;

				ImVec2 cardMin(cardX, cardY);
				ImVec2 cardMax(cardX + CARD_WIDTH, cardY + CARD_HEIGHT);

				// Background - Pure black as requested
				drawList->AddRectFilled(cardMin, cardMax,
					IM_COL32(0, 0, 0, (int)(255 * alpha)),
					CARD_ROUNDING);

				// Draw Logo on the left
				float logoPadding = 6.0f;
				float logoSize = CARD_HEIGHT - (logoPadding * 2.0f);
				ImVec2 logoMin(cardX + logoPadding, cardY + logoPadding);
				ImVec2 logoMax(logoMin.x + logoSize, logoMin.y + logoSize);

				// ENABLED - Use animated logo with atlas-based UV approach (Safe Mode)
				if (notificationLogo && notificationLogo->IsLoaded && notificationLogo->GetImTextureID())
				{
					// Draw animated logo using UV coordinates within the atlas (rounded corners)
					ImTextureID texID = notificationLogo->GetImTextureID();
					ImVec2 uv0, uv1;
					notificationLogo->GetCurrentUV(uv0, uv1);
					drawList->AddImageRounded(texID, logoMin, logoMax, uv0, uv1,
						ColorWithAlpha(ImVec4(1, 1, 1, 1), alpha), 8.0f);
				}
				else
				{
					// Fallback to FontAwesome icons if animated logo not loaded
					const char* icon = "\xef\x81\x9a"; // fa-info-circle
					if (notif.m_Type == NotificationType::Success) icon = "\xef\x80\x8c"; // fa-check
					if (notif.m_Type == NotificationType::Warning) icon = "\xef\x80\xb1"; // fa-exclamation-triangle
					if (notif.m_Type == NotificationType::Error) icon = "\xef\x80\x91"; // fa-times-circle

					ImGui::PushFont(Nexus::Menu::Font::g_AwesomeFont);
					float iconFontSize = 18.0f;
					ImVec2 textSize = ImGui::CalcTextSize(icon);
					ImVec2 textPos(logoMin.x + (logoSize - textSize.x) * 0.5f, logoMin.y + (logoSize - textSize.y) * 0.5f);

					drawList->AddText(Nexus::Menu::Font::g_AwesomeFont, iconFontSize, textPos, ColorWithAlpha(ImVec4(1, 1, 1, 1), alpha), icon);
					ImGui::PopFont();
				}

				// Text layout
				float textX = cardX + logoSize + logoPadding * 2.0f;
				float maxTextWidth = CARD_WIDTH - (textX - cardX) - CARD_PADDING;

				// Use OptionsFont for readability, fallback to default
				ImFont* font = Menu::Font::g_OptionsFont ? Menu::Font::g_OptionsFont : ImGui::GetFont();

				// Title - theme accent color
				float titleSize = 14.5f;
				drawList->AddText(font, titleSize,
					ImVec2(textX, cardY + 8.0f),
					IM_COL32(255, 255, 255, (int)(255 * alpha)),
					notif.m_Title.c_str());

				// Message - clean white, readable
				float msgFontSize = 13.0f;
				float msgY = cardY + 8.0f + titleSize + 2.0f;

				std::string displayMsg = notif.m_Message;
				ImVec2 textSz = font->CalcTextSizeA(msgFontSize, FLT_MAX, 0.0f, displayMsg.c_str());
				if (textSz.x > maxTextWidth)
				{
					while (displayMsg.size() > 3)
					{
						displayMsg.pop_back();
						textSz = font->CalcTextSizeA(msgFontSize, FLT_MAX, 0.0f, (displayMsg + "...").c_str());
						if (textSz.x <= maxTextWidth)
						{
							displayMsg += "...";
							break;
						}
					}
				}

				drawList->AddText(font, msgFontSize,
					ImVec2(textX, msgY),
					IM_COL32(200, 200, 205, (int)(230 * alpha)),
					displayMsg.c_str());

				// Progress bar - theme accent (FULL WIDTH from left to right)
				if (showProgressBar && !notif.m_Erasing)
				{
					float progress = 1.0f - (elapsed / (float)notif.m_Duration);
					if (progress < 0.0f) progress = 0.0f;
					if (progress > 1.0f) progress = 1.0f;

					float barY = cardY + CARD_HEIGHT - PROGRESS_BAR_HEIGHT;
					ImVec2 barBgMin(cardX, barY); // Full width from left edge
					ImVec2 barBgMax(cardX + CARD_WIDTH, barY + PROGRESS_BAR_HEIGHT); // to right edge

					// Fill with violet/purple accent color
					float fillWidth = (barBgMax.x - barBgMin.x) * progress;
					if (fillWidth > 0.0f)
					{
						drawList->AddRectFilled(barBgMin,
							ImVec2(barBgMin.x + fillWidth, barBgMax.y),
							ColorWithAlpha(accent, alpha * 1.0f), 0.0f); // 0.0f = no rounding
					}
				}

				index++;
			}
		}

		std::lock_guard<std::mutex> lock(m_mutex);
		for (const auto& key : keysToErase)
		{
			m_Notifications.erase(key);
		}
	}
}
