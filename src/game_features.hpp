#pragma once

#include "i18n.hpp"
#include "saved_locations.hpp"

#include <cstdint>
#include <optional>
#include <functional>

namespace game_features {

struct PlayerHealth {
    std::int32_t current;
    std::int32_t maximum;
    std::optional<float> stamina;
    std::optional<float> maximum_stamina;
};

bool queue_action(i18n::Text queued_status, std::function<i18n::Text()> action);
void report_status(i18n::Text value);
void tick();
bool shutdown();
[[nodiscard]] bool vehicle_controls_available() noexcept;
bool set_vehicle_engine(bool enabled);
[[nodiscard]] bool vehicle_handbrake_available() noexcept;
[[nodiscard]] bool vehicle_burnout_available() noexcept;
[[nodiscard]] bool vehicle_alarm_available() noexcept;
[[nodiscard]] bool vehicle_seatbelt_available() noexcept;
bool set_vehicle_handbrake(bool enabled);
bool set_vehicle_burnout(bool enabled);
bool set_vehicle_alarm(bool enabled);
bool set_vehicle_seatbelt(bool enabled);
[[nodiscard]] bool vehicle_lights_available() noexcept;
bool set_vehicle_lights(int mode);
[[nodiscard]] bool vehicle_doors_available() noexcept;
bool open_vehicle_doors();
bool close_vehicle_doors();
[[nodiscard]] bool vehicle_hazards_available() noexcept;
[[nodiscard]] bool vehicle_interior_light_available() noexcept;
bool set_vehicle_hazards(bool enabled);
bool set_vehicle_interior_light(bool enabled);
[[nodiscard]] bool vehicle_boost_available() noexcept;
bool boost_current_vehicle();
bool clean_current_vehicle();
bool upright_current_vehicle();
[[nodiscard]] bool vehicle_extra_available() noexcept;
bool toggle_vehicle_extra(int extra_id);
[[nodiscard]] bool vehicle_no_gravity_available() noexcept;
[[nodiscard]] bool vehicle_no_gravity_enabled() noexcept;
[[nodiscard]] bool vehicle_no_gravity_pending() noexcept;
bool set_vehicle_no_gravity_enabled(bool enabled);
[[nodiscard]] bool location_controls_available() noexcept;
bool save_current_location(std::string name);
bool remove_saved_location(std::string name);
bool teleport_to_location(saved_locations::Location location);
[[nodiscard]] bool stamina_modifiers_available() noexcept;
bool set_stamina_modifiers(float depletion, float recharge);
bool reset_stamina_modifiers();
[[nodiscard]] bool infinite_ammo_available() noexcept;
[[nodiscard]] bool infinite_ammo_enabled() noexcept;
bool set_infinite_ammo(bool enabled);
[[nodiscard]] bool health_available() noexcept;
void refresh_player_health();
[[nodiscard]] std::optional<PlayerHealth> player_health();
bool restore_health();
[[nodiscard]] bool launch_upward_available() noexcept;
bool launch_upward();
[[nodiscard]] bool player_clean_available() noexcept;
bool clean_player();
[[nodiscard]] bool move_rate_available() noexcept;
[[nodiscard]] bool fast_run_enabled() noexcept;
[[nodiscard]] bool fast_run_pending() noexcept;
void set_move_rate_multiplier(float multiplier) noexcept;
bool set_fast_run_enabled(bool enabled);
[[nodiscard]] bool no_gravity_available() noexcept;
[[nodiscard]] bool no_gravity_enabled() noexcept;
[[nodiscard]] bool no_gravity_pending() noexcept;
bool set_no_gravity_enabled(bool enabled);
[[nodiscard]] bool vehicle_repair_available() noexcept;
bool repair_current_vehicle();
[[nodiscard]] bool ammo_refill_available() noexcept;
bool refill_current_weapon();
[[nodiscard]] bool weapon_acquisition_available() noexcept;
[[nodiscard]] bool weapon_acquisition_pending() noexcept;
bool acquire_weapon(std::uint32_t weapon, std::uint32_t ammo_quantity);
[[nodiscard]] bool weapon_equip_available() noexcept;
bool equip_weapon(std::uint32_t weapon);
[[nodiscard]] bool invincibility_available() noexcept;
[[nodiscard]] bool invincibility_enabled() noexcept;
bool toggle_invincibility();
[[nodiscard]] bool stamina_available() noexcept;
[[nodiscard]] bool infinite_stamina_enabled() noexcept;
bool set_infinite_stamina(bool enabled);
bool restore_stamina();
[[nodiscard]] bool wanted_level_available() noexcept;
void refresh_player_wanted_level();
[[nodiscard]] std::optional<int> player_wanted_level();
bool clear_wanted_level();
[[nodiscard]] bool get_unstuck_available() noexcept;
bool get_unstuck();
bool set_wanted_level(int level);
bool set_max_wanted_level(int level);
[[nodiscard]] bool never_wanted_available() noexcept;
[[nodiscard]] bool never_wanted_enabled() noexcept;
[[nodiscard]] bool never_wanted_pending() noexcept;
bool toggle_never_wanted();
[[nodiscard]] bool waypoint_teleport_available() noexcept;
bool teleport_to_waypoint();
[[nodiscard]] bool teleport_undo_available() noexcept;
bool undo_last_teleport();
[[nodiscard]] bool cash_available() noexcept;
bool set_cash(std::int64_t amount);
[[nodiscard]] i18n::Text status() noexcept;

} // namespace game_features
