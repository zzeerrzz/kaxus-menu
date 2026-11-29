#pragma once
#include <cstdint>

namespace Nexus
{
	// Collected on the script thread; network hooks consume one atomic snapshot.
	struct ActivityContext
	{
		bool gameOwnsControl = false;
		bool launcherActive = false;
		bool missionActive = false;
		bool transitionActive = false;
		bool heistPlanning = false;
		int launcherHost = -1;

		constexpr std::uint64_t Pack() const
		{
			const auto host = launcherHost >= 0 && launcherHost < 32 ? launcherHost + 1 : 0;
			return std::uint64_t(gameOwnsControl) | (std::uint64_t(launcherActive) << 1)
			    | (std::uint64_t(missionActive) << 2) | (std::uint64_t(transitionActive) << 3)
			    | (std::uint64_t(heistPlanning) << 4) | (std::uint64_t(host) << 8);
		}

		static constexpr ActivityContext Unpack(std::uint64_t bits)
		{
			return {bool(bits & 1), bool(bits & 2), bool(bits & 4), bool(bits & 8), bool(bits & 16), int((bits >> 8) & 63) - 1};
		}

		constexpr bool ExpectsLaunchFrom(int sender, int claimedSender, bool targetsLocal) const
		{
			// Friendship alone does not authorize an unsolicited launch in freemode.
			return launcherActive && sender >= 0 && sender < 32 && sender == launcherHost
			    && sender == claimedSender && targetsLocal;
		}
	};
}
