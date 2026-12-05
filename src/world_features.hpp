#pragma once

#include "i18n.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace world_features {

enum class RandomWorldFeature { Police, Trains, Boats };
enum class WorldDensity { Traffic, Pedestrians, AmbientPedestrians };

struct WorldState {
    int hour{-1};
    int minute{-1};
    int milliseconds_per_game_minute{-1};
    std::vector<std::uint32_t> weather_types;
};

bool clock_available() noexcept;
bool clock_hold_enabled() noexcept;
bool clock_pause_available() noexcept;
bool clock_pause_enabled() noexcept;
bool clock_speed_available() noexcept;
bool time_scale_available() noexcept;
bool weather_available() noexcept;
void refresh();
std::optional<WorldState> state();
bool set_clock(int hour, int minute);
bool set_clock_hold(bool enabled, int hour, int minute);
[[nodiscard]] bool clock_sync_available() noexcept;
[[nodiscard]] bool clock_sync_enabled() noexcept;
bool set_clock_sync_enabled(bool enabled) noexcept;
bool set_clock_paused(bool paused);
bool set_clock_speed(float multiplier);
bool restore_clock_speed();
void tick();
bool set_time_scale(float scale);
bool restore_time_scale();
bool set_weather(std::uint32_t hash);
bool restore_weather();
[[nodiscard]] bool weather_hold_available() noexcept;
[[nodiscard]] bool weather_hold_enabled() noexcept;
bool set_weather_hold_enabled(bool enabled, std::uint32_t hash) noexcept;
[[nodiscard]] bool wind_direction_available() noexcept;
bool set_wind_direction(float direction);
[[nodiscard]] bool random_weather_available() noexcept;
bool set_random_weather();
[[nodiscard]] bool clear_weather_override_available() noexcept;
bool clear_weather_override();
[[nodiscard]] bool gravity_level_available() noexcept;
bool set_gravity_level(std::int32_t level);
[[nodiscard]] bool game_pause_available() noexcept;
[[nodiscard]] bool game_paused() noexcept;
bool set_game_paused(bool paused);
[[nodiscard]] bool far_lights_available() noexcept;
[[nodiscard]] bool far_lights_disabled() noexcept;
bool set_far_lights_disabled(bool disabled);
i18n::Text weather_name(std::uint32_t hash) noexcept;
[[nodiscard]] bool random_world_feature_available(RandomWorldFeature feature) noexcept;
[[nodiscard]] bool random_world_feature_enabled(RandomWorldFeature feature) noexcept;
bool set_random_world_feature_enabled(RandomWorldFeature feature, bool enabled);
[[nodiscard]] bool world_density_available(WorldDensity density) noexcept;
[[nodiscard]] bool world_density_enabled(WorldDensity density) noexcept;
void set_world_density_enabled(WorldDensity density, bool enabled) noexcept;
void set_world_density_multiplier(WorldDensity density, float multiplier) noexcept;
void restore_temporary_settings();

} // namespace world_features
