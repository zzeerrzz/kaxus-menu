#pragma once
#include "game/gta/Entity.hpp"
#include "game/gta/Ped.hpp"
#include "game/gta/Player.hpp"
#include "game/gta/Vehicle.hpp"
#include "ActivityContext.hpp"
#include <atomic>

namespace Nexus
{
	class Self
	{
		Ped m_SelfPed;
		Player m_SelfPlayer;
		Vehicle m_Vehicle;
		std::atomic<std::uint64_t> m_ActivityContext{0};

	public:
		static ActivityContext GetActivityContext()
		{
			return ActivityContext::Unpack(GetInstance().m_ActivityContext.load(std::memory_order_acquire));
		}

		static Ped GetPed()
		{
			return GetInstance().m_SelfPed;
		}

		static Player GetPlayer()
		{
			return GetInstance().m_SelfPlayer;
		}

		static Vehicle GetVehicle()
		{
			return GetInstance().m_Vehicle;
		}

		static void RunScript()
		{
			GetInstance().RunScriptImpl();
		}

		static void Update()
		{
			GetInstance().UpdateImpl();
		}

	private:
		Self();
		void RunScriptImpl();
		void UpdateImpl();

		static Self& GetInstance()
		{
			static Self Instance;
			return Instance;
		}
	};
}
