#pragma once
// Kaxus: replaces NexusV2's invoker. Natives.hpp is unchanged and still calls
// NativeInvoker::Invoke<index, Ret, fix_vectors>(args...). Here the natives the
// Nexus UI draws and reads input with go to ImGui (kaxus/NativeShim), and every
// other native returns a zero value. The game side (GTA VI through Victory)
// will route the natives it knows from here too.
#include "kaxus/NativeShim.hpp"
#include <type_traits>
#include <utility>

enum class NativeIndex;
namespace Nexus
{
	class NativeInvoker
	{
	public:
		static void CacheHandlers() {}
		static bool AreHandlersCached() { return true; }

		template<int index, typename Ret, bool fix_vectors, typename... Args>
		static FORCEINLINE Ret Invoke(Args&&... args)
		{
			return Kaxus::Shim::Call<index, Ret>(std::forward<Args>(args)...);
		}
	};
}
