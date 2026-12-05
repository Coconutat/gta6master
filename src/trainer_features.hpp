#pragma once

#include "i18n.hpp"
#include "native_invoker.hpp"
#include <cstdint>
#include <optional>
#include <string_view>

namespace trainer_features {

enum class Toggle {
    NoRagdoll, Invisible, AutoHeal, NoDamage, FreezePosition, NoCollision, OnlyPlayerDamage,
    InfiniteBreath, BulletproofTyres,
    VehicleInvincible, AutoRepair, Noclip, Nitro, VehicleInvisible, EntityGravity, Count
};
struct alignas(16) Vector3 { float x{}, y{}, z{}, reserved{}; };
struct VehicleEngineCondition { float current{}, maximum{}; };

bool available(Toggle feature) noexcept;
bool enabled(Toggle feature) noexcept;
bool set_enabled(Toggle feature, bool value);
bool armour_available() noexcept;
bool refill_armour();
bool tracker_available() noexcept;
bool tracker_pending() noexcept;
bool remove_vehicle_tracker();
bool ped_spawn_available() noexcept;
bool spawn_ped(std::string_view model_key_hex);
bool spawn_player_clone_available() noexcept;
bool spawn_player_clone();
bool ped_spawn_pending() noexcept;
std::size_t spawned_ped_count() noexcept;
bool delete_spawned_peds();
void set_menu_window(void* window) noexcept;
void set_noclip_speed(float speed) noexcept;
std::optional<float> current_vehicle_speed_kmh() noexcept;
std::optional<VehicleEngineCondition> current_vehicle_engine_condition() noexcept;
void tick(); // Game script thread only.
void restore(); // Game script thread only.

bool teleport_available() noexcept;
bool teleport_busy() noexcept;
bool teleport_undo_available() noexcept;
bool undo_teleport(native_invoker::Ped ped, native_invoker::Entity entity);
i18n::Text begin_teleport(native_invoker::Ped ped, native_invoker::Entity entity,
    Vector3 position, float heading, bool ground);
bool cancel_teleport();

} // namespace trainer_features
