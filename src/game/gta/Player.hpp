#pragma once
#include "Ped.hpp"
#include "types/network/netSocketAddress.hpp"

class CNetGamePlayer;
union netAddress;

namespace rage
{
	class rlGamerInfo;
	class rlGamerInfoBase;
	class netAddress;
}

namespace Nexus
{
	class PlayerData;

	class Player
	{
		CNetGamePlayer* m_Handle;

	public:
		Player() :
		    m_Handle(nullptr)
		{
		}

		Player(uint8_t id);

		constexpr Player(CNetGamePlayer* netGamePlayer) :
		    m_Handle(netGamePlayer)
		{
		}

		// object
		bool IsValid() const;
		bool IsLocal() const;
		int GetId() const;
		const char* GetName() const;
		CNetGamePlayer* GetHandle() const;
		rage::rlGamerInfo* GetGamerInfo() const;
		// rage::rlGamerInfoBase* GetConnectPeerAddress();
		// rage::netAddress* GetAddress();
		Ped GetPed() const;
		bool IsHost() const;
		// bool IsFriend();
		uint32_t GetMessageId() const;
		uint64_t GetRID() const;
		netSocketAddress GetExternalAddress() const;
		netSocketAddress GetInternalAddress() const;
		// uint32_t GetConnectionType();
		float GetAverageLatency() const;
		float GetAveragePacketLoss() const;

		// stats
		int GetRank() const;
		int GetRP() const;
		int GetMoney() const;
		int GetWalletMoney() const;
		int GetBankMoney() const;
		float GetKdRatio() const;
		int GetKills() const;
		uint32_t GetFavoriteVehicle() const;
		uint32_t GetFavoriteWeapon() const;
		int GetSexualActs() const;
		int GetLapDances() const;

		// wanted
		int GetWantedLevel() const;
		void SetWantedLevel(int level); // only works for local player for now

		// backend/data store (should be refactored?)
		PlayerData& GetData() const;
		bool IsModder() const;
		// void AddDetection(Detection det);

		// visibility
		void SetVisibleLocally(bool visible);

		// teleportation

		/// <summary>
		/// Teleports remote players using the migration exploit. Returns immediately but takes several ticks to perform the teleport.
		/// The local player is teleported instantly
		/// </summary>
		/// <param name="coords">The position to teleport to</param>
		void TeleportTo(const rage::fvector3& coords);

		void SetFallDistanceOverride(float override);

		int GetMaxArmour() const;

		int GetGroup() const;

		void SetPed(Ped ped, bool delete_old = true);
		void Kick();

		bool operator==(Player other) const;

		inline operator bool() const
		{
			return IsValid();
		}

		inline operator int() const
		{
			return GetId();
		}
	};
	static_assert(sizeof(Player) == 8, "don't add anything else to Player");
}

// Hash specialization for std::unordered_map<Player, ...>
namespace std
{
	template<>
	struct hash<Nexus::Player>
	{
		std::size_t operator()(const Nexus::Player& player) const noexcept
		{
			return std::hash<CNetGamePlayer*>{}(player.GetHandle());
		}
	};
}
