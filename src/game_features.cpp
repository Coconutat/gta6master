#include "game_features.hpp"

#include "logger.hpp"
#include "native_invoker.hpp"

#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <string>

namespace game_features {
namespace {

constexpr std::uint64_t kGetPlayerPed = 0x2DFE46C8D8A0DAA1;
constexpr std::uint64_t kSetEntityInvincible = 0x3BD903475A3C78C9;
constexpr std::uint64_t kSetPedStaminaFullFraction = 0x76405DE098A97F2F;
constexpr std::uint64_t kSetPlayerWantedLevel = 0x88C97E5E37D82C5F;
constexpr std::uint64_t kSetMaxWantedLevel = 0x11DC91E6D75B42D3;
constexpr std::uint64_t kIsWaypointActive = 0x3954A11BDFD4E440;
constexpr std::uint64_t kGetWaypointCoords = 0x3C0878C4D64CF2F8;
constexpr std::uint64_t kGetEntityCoords = 0x6C660BB25792A0F9;
constexpr std::uint64_t kSetEntityCoords = 0x53E25C7ADC65CCAE;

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
std::atomic<const char*> g_status{"Native runtime is starting."};

bool invincibility_handlers_available() noexcept {
    return native_invoker::ready() &&
        native_invoker::find_handler(kGetPlayerPed) &&
        native_invoker::find_handler(kSetEntityInvincible);
}

bool queue_player_action(const char* name, const char* queued_status, const char* success_status,
                         std::function<void(native_invoker::Ped)> action) {
    if (!native_invoker::ready() || !native_invoker::find_handler(kGetPlayerPed)) {
        g_status.store("Player Native handlers are unavailable.", std::memory_order_release);
        return false;
    }
    bool expected = false;
    if (!g_player_action_pending.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        g_status.store("Another player action is already queued.", std::memory_order_release);
        return false;
    }
    if (!native_invoker::queue([name, success_status, action = std::move(action)]() mutable {
        const auto ped = native_invoker::invoke<native_invoker::Ped>(
            kGetPlayerPed, std::int32_t{0});
        if (!ped.IsValid()) {
            gta6master_log::write(std::string(name) + " failed: GET_PLAYER_PED(0) returned an invalid GUID.");
            g_status.store("Local player is not ready.", std::memory_order_release);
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
        g_status.store("The game script action queue is unavailable.", std::memory_order_release);
        return false;
    }
    g_status.store(queued_status, std::memory_order_release);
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
        g_status.store("The invincibility Native handlers are unavailable.",
            std::memory_order_release);
        gta6master_log::write("Invincibility rejected: one or more Native handlers are unavailable.");
        return false;
    }

    bool expected = false;
    if (!g_invincibility_request_pending.compare_exchange_strong(
            expected, true, std::memory_order_acq_rel)) {
        g_status.store("An invincibility request is already queued.", std::memory_order_release);
        return false;
    }

    const bool enabled = !g_invincibility_enabled.load(std::memory_order_acquire);
    if (!native_invoker::queue([enabled] {
        const auto ped = native_invoker::invoke<native_invoker::Ped>(
            kGetPlayerPed, std::int32_t{0});
        if (!ped.IsValid()) {
            gta6master_log::write("Invincibility failed: GET_PLAYER_PED(0) returned an invalid GUID.");
            g_status.store("Local player is not ready. The request was not applied.",
                std::memory_order_release);
            g_invincibility_request_pending.store(false, std::memory_order_release);
            return;
        }

        native_invoker::invoke<void>(kSetEntityInvincible, ped, enabled);
        g_invincibility_enabled.store(enabled, std::memory_order_release);
        g_invincibility_request_pending.store(false, std::memory_order_release);
        g_status.store(enabled ? "Invincibility enabled for player index 0."
                               : "Invincibility disabled for player index 0.",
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
        g_status.store("The invincibility request could not be queued.", std::memory_order_release);
        gta6master_log::write("Invincibility request rejected: the script-thread queue is unavailable.");
        return false;
    }

    g_status.store(enabled ? "Enabling invincibility on the game script thread."
                           : "Disabling invincibility on the game script thread.",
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
        g_status.store("The stamina Native handlers are unavailable.", std::memory_order_release);
        return false;
    }
    return queue_player_action("Restore stamina", "Stamina restore queued.",
        "Stamina restore Native sent for player index 0.",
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
        g_status.store("The wanted-level Native handlers are unavailable.",
            std::memory_order_release);
        return false;
    }
    return queue_player_action("Clear wanted level", "Wanted level clear queued.",
        "Wanted-level clear Native sent for player index 0.",
        [](native_invoker::Ped ped) {
            native_invoker::invoke<void>(kSetPlayerWantedLevel, ped, std::int32_t{0});
        });
}

bool set_max_wanted_level(int level) {
    if (!native_invoker::ready() || !native_invoker::find_handler(kSetMaxWantedLevel)) {
        g_status.store("The maximum wanted-level Native handler is unavailable.",
            std::memory_order_release);
        return false;
    }
    const int clamped = (std::clamp)(level, 0, 5);
    if (!native_invoker::queue([clamped] {
        native_invoker::invoke<void>(kSetMaxWantedLevel, static_cast<std::int32_t>(clamped));
        gta6master_log::write("Maximum wanted level set to " + std::to_string(clamped) + ".");
        g_status.store("Maximum wanted level updated.", std::memory_order_release);
    })) {
        g_status.store("The game script action queue is unavailable.", std::memory_order_release);
        return false;
    }
    g_status.store("Maximum wanted level queued for the game script thread.",
        std::memory_order_release);
    return true;
}

bool waypoint_teleport_available() noexcept {
    return native_invoker::ready() &&
        native_invoker::find_handler(kIsWaypointActive) &&
        native_invoker::find_handler(kGetWaypointCoords) &&
        native_invoker::find_handler(kGetPlayerPed) &&
        native_invoker::find_handler(kGetEntityCoords) &&
        native_invoker::find_handler(kSetEntityCoords);
}

bool teleport_to_waypoint() {
    if (!waypoint_teleport_available()) {
        g_status.store("Waypoint teleport Native handlers are unavailable.",
            std::memory_order_release);
        return false;
    }
    if (g_player_action_pending.exchange(true, std::memory_order_acq_rel)) {
        g_status.store("A player Native action is already pending.", std::memory_order_release);
        return false;
    }
    if (!native_invoker::queue([] {
        if (!native_invoker::invoke<bool>(kIsWaypointActive)) {
            g_status.store("Set a waypoint on the map first.", std::memory_order_release);
            gta6master_log::write("Waypoint teleport skipped: no active map waypoint.");
            g_player_action_pending.store(false, std::memory_order_release);
            return;
        }

        const auto waypoint = native_invoker::invoke<NativeVector3>(kGetWaypointCoords);
        if (!std::isfinite(waypoint.x) || !std::isfinite(waypoint.y) ||
            !std::isfinite(waypoint.z) || (waypoint.x == 0.0f && waypoint.y == 0.0f)) {
            g_status.store("The active waypoint has no usable coordinates.",
                std::memory_order_release);
            gta6master_log::write("Waypoint teleport skipped: waypoint coordinates are invalid.");
            g_player_action_pending.store(false, std::memory_order_release);
            return;
        }
        const auto ped = native_invoker::invoke<native_invoker::Ped>(
            kGetPlayerPed, std::int32_t{0});
        if (!ped.IsValid()) {
            g_status.store("Local player is not ready.", std::memory_order_release);
            gta6master_log::write("Waypoint teleport failed: local player Ped is invalid.");
            g_player_action_pending.store(false, std::memory_order_release);
            return;
        }

        const auto before = native_invoker::invoke<NativeVector3>(kGetEntityCoords, ped, true);
        native_invoker::invoke<void>(kSetEntityCoords, ped, waypoint,
            false, false, false, 0.0f);
        const auto after = native_invoker::invoke<NativeVector3>(kGetEntityCoords, ped, true);

        char message[320]{};
        sprintf_s(message,
            "Waypoint teleport requested. target=(%.3f, %.3f, %.3f), before=(%.3f, %.3f, %.3f), after=(%.3f, %.3f, %.3f).",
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
            g_status.store("Waypoint teleport verified by the coordinate readback.",
                std::memory_order_release);
        } else {
            g_status.store("Position Native returned. Check Logs for coordinate readback.",
                std::memory_order_release);
        }
        g_player_action_pending.store(false, std::memory_order_release);
    })) {
        g_player_action_pending.store(false, std::memory_order_release);
        g_status.store("The game script action queue is unavailable.", std::memory_order_release);
        return false;
    }
    g_status.store("Waypoint teleport queued for the game script thread.",
        std::memory_order_release);
    return true;
}

const char* status() noexcept {
    return g_status.load(std::memory_order_acquire);
}

} // namespace game_features
