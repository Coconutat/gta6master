#include "game_features.hpp"

#include "logger.hpp"
#include "native_invoker.hpp"
#include "process_memory.hpp"

#include <Windows.h>

#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>

namespace game_features {
namespace {

using i18n::Text;

constexpr std::uint64_t kGetPlayerPed = 0x2DFE46C8D8A0DAA1;
constexpr std::uint64_t kSetEntityInvincible = 0x3BD903475A3C78C9;
constexpr std::uint64_t kSetPedStaminaFullFraction = 0x76405DE098A97F2F;
constexpr std::uint64_t kSetPlayerWantedLevel = 0x88C97E5E37D82C5F;
constexpr std::uint64_t kSetMaxWantedLevel = 0x11DC91E6D75B42D3;
constexpr std::uint64_t kIsWaypointActive = 0x3954A11BDFD4E440;
constexpr std::uint64_t kGetWaypointCoords = 0x3C0878C4D64CF2F8;
constexpr std::uint64_t kGetVehiclePedIsIn = 0xE5D157829F6B52FE;
constexpr std::uint64_t kGetEntityCoords = 0x6C660BB25792A0F9;
constexpr std::uint64_t kSetEntityCoords = 0x53E25C7ADC65CCAE;

// Scarlett RVAs from the supplied SetCash implementation.
constexpr std::uintptr_t kGetLocalPlayerInventory = 0x02EDE700;
constexpr std::uintptr_t kGetInventoryItemDef = 0x03338D40;
constexpr std::uintptr_t kInventoryForEachItemCollection = 0x02EB7360;
constexpr std::uintptr_t kInventoryFindFirstItemCallback = 0x02EB7310;
constexpr std::uint32_t kCashItemHash = 0x96F2DE61;
constexpr std::uint32_t kCurrencyCashHash = 0x7C407083;

struct InventoryItem {
    std::uint8_t padding[0x18];
    std::int64_t quantity;
};
static_assert(offsetof(InventoryItem, quantity) == 0x18);

struct alignas(16) FindItemCallback {
    InventoryItem** result;
    std::uint32_t key_filter;
    std::uint32_t name_hash;
    std::uint8_t padding[0x40];
    bool (*invoke)(FindItemCallback*, void*, std::uint32_t);
};
static_assert(offsetof(FindItemCallback, result) == 0x00);
static_assert(offsetof(FindItemCallback, key_filter) == 0x08);
static_assert(offsetof(FindItemCallback, name_hash) == 0x0C);
static_assert(offsetof(FindItemCallback, invoke) == 0x50);
static_assert(alignof(FindItemCallback) == 16);

struct alignas(16) NativeVector3 {
    float x{};
    float y{};
    float z{};
    float reserved{};
};
static_assert(sizeof(NativeVector3) == 16 && alignof(NativeVector3) == 16);

std::atomic<bool> g_invincibility_enabled{};
std::atomic<bool> g_invincibility_request_pending{};
std::atomic<bool> g_player_action_pending{};
std::atomic<Text> g_status{Text::RuntimeStarting};

bool cash_functions_available(std::uintptr_t base) noexcept {
    if (!base) return false;
    for (const auto rva : {kGetLocalPlayerInventory, kGetInventoryItemDef,
                          kInventoryForEachItemCollection, kInventoryFindFirstItemCallback}) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<const void*>(base + rva), &region, sizeof(region)) ||
            region.State != MEM_COMMIT || region.AllocationBase != reinterpret_cast<void*>(base) ||
            (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0 ||
            (region.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                              PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) == 0) {
            return false;
        }
    }
    return true;
}

const char* apply_cash(std::uintptr_t base, std::int64_t amount,
                       std::int64_t& previous, std::int64_t& actual) noexcept {
#if defined(_MSC_VER)
    __try {
#endif
        const auto get_inventory = reinterpret_cast<void* (*)()>(base + kGetLocalPlayerInventory);
        const auto get_item_definition = reinterpret_cast<const void* (*)(std::uint32_t)>(
            base + kGetInventoryItemDef);
        const auto for_each_collection = reinterpret_cast<void (*)(void*, const void*, FindItemCallback*)>(
            base + kInventoryForEachItemCollection);
        void* inventory = get_inventory();
        if (!inventory) return "the local player's inventory is not ready";
        const void* definition = get_item_definition(kCashItemHash);
        if (!definition) return "the cash item definition was not found";

        InventoryItem* cash{};
        FindItemCallback find{};
        find.result = &cash;
        find.name_hash = kCurrencyCashHash;
        find.invoke = reinterpret_cast<decltype(find.invoke)>(base + kInventoryFindFirstItemCallback);
        for_each_collection(inventory, definition, &find);
        if (!cash) return "the cash item was not found in the local inventory";

        const auto address = reinterpret_cast<std::uintptr_t>(cash);
        if (address > std::numeric_limits<std::uintptr_t>::max() - offsetof(InventoryItem, quantity)) {
            return "the cash item address is invalid";
        }
        const auto quantity_address = address + offsetof(InventoryItem, quantity);
        if (const auto error = process_memory::read(quantity_address,
                {reinterpret_cast<char*>(&previous), sizeof(previous)})) return error;
        if (const auto error = process_memory::write(quantity_address,
                {reinterpret_cast<const char*>(&amount), sizeof(amount)})) return error;
        if (const auto error = process_memory::read(quantity_address,
                {reinterpret_cast<char*>(&actual), sizeof(actual)})) return error;
        return actual == amount ? nullptr : "cash readback did not match the requested amount";
#if defined(_MSC_VER)
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        return "the game inventory lookup raised an exception";
    }
#endif
}

bool invincibility_handlers_available() noexcept {
    return native_invoker::ready() &&
        native_invoker::find_handler(kGetPlayerPed) &&
        native_invoker::find_handler(kSetEntityInvincible);
}

bool queue_player_action(const char* name, Text queued_status, Text success_status,
                         std::function<void(native_invoker::Ped)> action) {
    if (!native_invoker::ready() || !native_invoker::find_handler(kGetPlayerPed)) {
        g_status.store(Text::PlayerHandlersUnavailable, std::memory_order_release);
        return false;
    }
    bool expected = false;
    if (!g_player_action_pending.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        g_status.store(Text::PlayerActionAlreadyQueued, std::memory_order_release);
        return false;
    }
    g_status.store(queued_status, std::memory_order_release);
    if (!native_invoker::queue([name, success_status, action = std::move(action)]() mutable {
        const auto ped = native_invoker::invoke<native_invoker::Ped>(
            kGetPlayerPed, std::int32_t{0});
        if (!ped.IsValid()) {
            gta6master_log::write(std::string(name) + " failed: GET_PLAYER_PED(0) returned an invalid GUID.");
            g_status.store(Text::LocalPlayerNotReady, std::memory_order_release);
            g_player_action_pending.store(false, std::memory_order_release);
            return;
        }

        action(ped);
        char message[192]{};
        sprintf_s(message, "%s queued Native action for player 0, Ped GUID.high=0x%016llX GUID.low=0x%016llX",
            name, static_cast<unsigned long long>(ped.High),
            static_cast<unsigned long long>(ped.Low));
        gta6master_log::write(message);
        g_status.store(success_status, std::memory_order_release);
        g_player_action_pending.store(false, std::memory_order_release);
    })) {
        g_player_action_pending.store(false, std::memory_order_release);
        g_status.store(Text::ActionQueueUnavailable, std::memory_order_release);
        return false;
    }
    return true;
}

} // namespace

bool invincibility_available() noexcept {
    return invincibility_handlers_available();
}

bool invincibility_enabled() noexcept {
    return g_invincibility_enabled.load(std::memory_order_acquire);
}

bool toggle_invincibility() {
    if (!invincibility_handlers_available()) {
        g_status.store(Text::InvincibilityHandlersUnavailable, std::memory_order_release);
        gta6master_log::write("Invincibility rejected: one or more Native handlers are unavailable.");
        return false;
    }

    bool expected = false;
    if (!g_invincibility_request_pending.compare_exchange_strong(
            expected, true, std::memory_order_acq_rel)) {
        g_status.store(Text::InvincibilityAlreadyQueued, std::memory_order_release);
        return false;
    }

    const bool enabled = !g_invincibility_enabled.load(std::memory_order_acquire);
    if (!native_invoker::queue([enabled] {
        const auto ped = native_invoker::invoke<native_invoker::Ped>(
            kGetPlayerPed, std::int32_t{0});
        if (!ped.IsValid()) {
            gta6master_log::write("Invincibility failed: GET_PLAYER_PED(0) returned an invalid GUID.");
            g_status.store(Text::InvincibilityPlayerNotReady, std::memory_order_release);
            g_invincibility_request_pending.store(false, std::memory_order_release);
            return;
        }

        native_invoker::invoke<void>(kSetEntityInvincible, ped, enabled);
        g_invincibility_enabled.store(enabled, std::memory_order_release);
        g_invincibility_request_pending.store(false, std::memory_order_release);
        g_status.store(enabled ? Text::InvincibilityEnabled : Text::InvincibilityDisabled,
            std::memory_order_release);

        char message[176]{};
        sprintf_s(message,
            "Invincibility %s: player index=0 GUID.high=0x%016llX GUID.low=0x%016llX Native=0x%016llX",
            enabled ? "ON" : "OFF",
            static_cast<unsigned long long>(ped.High),
            static_cast<unsigned long long>(ped.Low),
            static_cast<unsigned long long>(kSetEntityInvincible));
        gta6master_log::write(message);
    })) {
        g_invincibility_request_pending.store(false, std::memory_order_release);
        g_status.store(Text::InvincibilityQueueFailed, std::memory_order_release);
        gta6master_log::write("Invincibility request rejected: the script-thread queue is unavailable.");
        return false;
    }

    g_status.store(enabled ? Text::InvincibilityEnabling : Text::InvincibilityDisabling,
        std::memory_order_release);
    return true;
}

bool stamina_available() noexcept {
    return native_invoker::ready() &&
        native_invoker::find_handler(kGetPlayerPed) &&
        native_invoker::find_handler(kSetPedStaminaFullFraction);
}

bool restore_stamina() {
    if (!stamina_available()) {
        g_status.store(Text::StaminaHandlersUnavailable, std::memory_order_release);
        return false;
    }
    return queue_player_action("Restore stamina", Text::StaminaQueued, Text::StaminaSent,
        [](native_invoker::Ped ped) {
            native_invoker::invoke<void>(kSetPedStaminaFullFraction, ped, 1.0f);
        });
}

bool wanted_level_available() noexcept {
    return native_invoker::ready() &&
        native_invoker::find_handler(kGetPlayerPed) &&
        native_invoker::find_handler(kSetPlayerWantedLevel) &&
        native_invoker::find_handler(kSetMaxWantedLevel);
}

bool clear_wanted_level() {
    if (!wanted_level_available()) {
        g_status.store(Text::WantedHandlersUnavailable, std::memory_order_release);
        return false;
    }
    return queue_player_action("Clear wanted level", Text::WantedClearQueued, Text::WantedClearSent,
        [](native_invoker::Ped ped) {
            native_invoker::invoke<void>(kSetPlayerWantedLevel, ped, std::int32_t{0});
        });
}

bool set_wanted_level(int level) {
    if (!native_invoker::ready() || !native_invoker::find_handler(kGetPlayerPed) ||
        !native_invoker::find_handler(kSetPlayerWantedLevel)) {
        g_status.store(Text::WantedHandlersUnavailable, std::memory_order_release);
        return false;
    }
    const auto clamped = static_cast<std::int32_t>((std::clamp)(level, 0, 6));
    return queue_player_action("Set wanted level", Text::WantedSetQueued, Text::WantedSetSent,
        [clamped](native_invoker::Ped ped) {
            native_invoker::invoke<void>(kSetPlayerWantedLevel, ped, clamped);
            gta6master_log::write("Player wanted level requested: " + std::to_string(clamped) + ".");
        });
}

bool set_max_wanted_level(int level) {
    if (!native_invoker::ready() || !native_invoker::find_handler(kSetMaxWantedLevel)) {
        g_status.store(Text::MaxWantedHandlerUnavailable, std::memory_order_release);
        return false;
    }
    const int clamped = (std::clamp)(level, 0, 6);
    if (!native_invoker::queue([clamped] {
        native_invoker::invoke<void>(kSetMaxWantedLevel, static_cast<std::int32_t>(clamped));
        gta6master_log::write("Maximum wanted level set to " + std::to_string(clamped) + ".");
        g_status.store(Text::MaxWantedUpdated, std::memory_order_release);
    })) {
        g_status.store(Text::ActionQueueUnavailable, std::memory_order_release);
        return false;
    }
    g_status.store(Text::MaxWantedQueued, std::memory_order_release);
    return true;
}

bool waypoint_teleport_available() noexcept {
    return native_invoker::ready() &&
        native_invoker::find_handler(kIsWaypointActive) &&
        native_invoker::find_handler(kGetWaypointCoords) &&
        native_invoker::find_handler(kGetPlayerPed) &&
        native_invoker::find_handler(kGetVehiclePedIsIn) &&
        native_invoker::find_handler(kGetEntityCoords) &&
        native_invoker::find_handler(kSetEntityCoords);
}

bool teleport_to_waypoint() {
    if (!waypoint_teleport_available()) {
        g_status.store(Text::WaypointHandlersUnavailable, std::memory_order_release);
        return false;
    }
    if (g_player_action_pending.exchange(true, std::memory_order_acq_rel)) {
        g_status.store(Text::PlayerActionPending, std::memory_order_release);
        return false;
    }
    g_status.store(Text::WaypointQueued, std::memory_order_release);
    if (!native_invoker::queue([] {
        if (!native_invoker::invoke<bool>(kIsWaypointActive)) {
            g_status.store(Text::WaypointRequired, std::memory_order_release);
            gta6master_log::write("Waypoint teleport skipped: no active map waypoint.");
            g_player_action_pending.store(false, std::memory_order_release);
            return;
        }

        const auto waypoint = native_invoker::invoke<NativeVector3>(kGetWaypointCoords);
        if (!std::isfinite(waypoint.x) || !std::isfinite(waypoint.y) ||
            !std::isfinite(waypoint.z) || (waypoint.x == 0.0f && waypoint.y == 0.0f)) {
            g_status.store(Text::WaypointInvalid, std::memory_order_release);
            gta6master_log::write("Waypoint teleport skipped: waypoint coordinates are invalid.");
            g_player_action_pending.store(false, std::memory_order_release);
            return;
        }
        const auto ped = native_invoker::invoke<native_invoker::Ped>(
            kGetPlayerPed, std::int32_t{0});
        if (!ped.IsValid()) {
            g_status.store(Text::LocalPlayerNotReady, std::memory_order_release);
            gta6master_log::write("Waypoint teleport failed: local player Ped is invalid.");
            g_player_action_pending.store(false, std::memory_order_release);
            return;
        }

        const auto vehicle = native_invoker::invoke<native_invoker::Entity>(
            kGetVehiclePedIsIn, ped, /*includeLast=*/false);
        const bool in_vehicle = vehicle.IsValid();
        const auto entity = in_vehicle ? vehicle : ped;
        const auto before = native_invoker::invoke<NativeVector3>(kGetEntityCoords, entity, true);
        native_invoker::invoke<void>(kSetEntityCoords, entity, waypoint,
            false, false, false, 0.0f);
        const auto after = native_invoker::invoke<NativeVector3>(kGetEntityCoords, entity, true);

        char message[320]{};
        sprintf_s(message,
            "Waypoint teleport requested for %s. target=(%.3f, %.3f, %.3f), before=(%.3f, %.3f, %.3f), after=(%.3f, %.3f, %.3f).",
            in_vehicle ? "vehicle" : "player",
            waypoint.x, waypoint.y, waypoint.z,
            before.x, before.y, before.z,
            after.x, after.y, after.z);
        gta6master_log::write(message);

        const auto distance = [](const NativeVector3& left, const NativeVector3& right) {
            const auto x = left.x - right.x;
            const auto y = left.y - right.y;
            const auto z = left.z - right.z;
            return std::sqrt(x * x + y * y + z * z);
        };
        if (distance(after, waypoint) < 5.0f && distance(before, after) > 1.0f) {
            g_status.store(Text::WaypointVerified, std::memory_order_release);
        } else {
            g_status.store(Text::WaypointCheckLogs, std::memory_order_release);
        }
        g_player_action_pending.store(false, std::memory_order_release);
    })) {
        g_player_action_pending.store(false, std::memory_order_release);
        g_status.store(Text::ActionQueueUnavailable, std::memory_order_release);
        return false;
    }
    return true;
}

bool cash_available() noexcept {
    return native_invoker::ready() && cash_functions_available(native_invoker::game_image_base());
}

bool set_cash(std::int64_t amount) {
    if (amount < 0) {
        g_status.store(Text::CashInvalidAmount, std::memory_order_release);
        return false;
    }
    if (!cash_available()) {
        g_status.store(Text::CashUnavailable, std::memory_order_release);
        return false;
    }
    if (g_player_action_pending.exchange(true, std::memory_order_acq_rel)) {
        g_status.store(Text::PlayerActionPending, std::memory_order_release);
        return false;
    }
    g_status.store(Text::CashQueued, std::memory_order_release);
    if (!native_invoker::queue([amount] {
        const auto base = native_invoker::game_image_base();
        std::int64_t previous{};
        std::int64_t actual{};
        const char* error = cash_functions_available(base)
            ? apply_cash(base, amount, previous, actual) : "cash functions are unavailable";
        g_status.store(error ? Text::CashFailed : Text::CashUpdated, std::memory_order_release);
        g_player_action_pending.store(false, std::memory_order_release);
        if (error) {
            gta6master_log::write(std::string("Set cash failed: ") + error);
        } else {
            gta6master_log::write("Cash updated. previous=" + std::to_string(previous) +
                ", requested=" + std::to_string(amount) + ", readback=" + std::to_string(actual));
        }
    })) {
        g_player_action_pending.store(false, std::memory_order_release);
        g_status.store(Text::ActionQueueUnavailable, std::memory_order_release);
        return false;
    }
    return true;
}

i18n::Text status() noexcept {
    return g_status.load(std::memory_order_acquire);
}

} // namespace game_features
