#include "world_features.hpp"

#include "game_features.hpp"
#include "logger.hpp"
#include "native_invoker.hpp"
#include "process_memory.hpp"

#include <Windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

namespace world_features {
namespace {

using i18n::Text;
constexpr std::uint64_t kGetHours = 0x3D4E6E6637D30DF7;
constexpr std::uint64_t kGetMinutes = 0x47DC2440B1E9DDCE;
constexpr std::uint64_t kSetClock = 0x04D21127C5AD3A60;
constexpr std::uint64_t kPauseClock = 0x6D40C881B2E5A6F3;
constexpr std::uint64_t kIsClockPaused = 0xE140157F368C1995;
constexpr std::uint64_t kGetMillisecondsPerGameMinute = 0x9AFE13AD1B3472ED;
constexpr std::uint64_t kSetMillisecondsPerGameMinute = 0xB7253097FB1124C7;
constexpr std::uint64_t kSetTimeScale = 0xAF7AB7A9697D509F;
constexpr std::uint64_t kGetWeather = 0xCBD0EB0DF539864D;
constexpr std::uint64_t kSetWeather = 0x5E2192A205C1C357;

// Globals read by the verified Scarlett clock/weather workers.
constexpr std::uintptr_t kTimeScaleRequestRva = 0x06DD88F4;
constexpr std::uintptr_t kWeatherCountRva = 0x0AB45E80;
constexpr std::uintptr_t kWeatherTableRva = 0x0AB45EB8;
constexpr std::uintptr_t kWeatherFrozenRva = 0x0AB461D0;

struct WeatherState {
    std::uint32_t previous{};
    std::uint32_t next{};
    float blend{};
    std::uint8_t frozen{};
};

std::optional<float> g_original_time_scale;
std::optional<float> g_applied_time_scale;
std::optional<bool> g_original_clock_pause;
std::atomic<bool> g_clock_pause_requested{};
std::uint64_t g_world_tick{};
std::uint64_t g_time_scale_next_tick{};
unsigned int g_time_scale_failures{};
std::optional<std::int32_t> g_original_clock_interval;
std::optional<std::int32_t> g_applied_clock_interval;
std::optional<WeatherState> g_original_weather;
std::atomic<bool> g_clock_hold_enabled{};
std::atomic<bool> g_clock_hold_requested{};
std::atomic<int> g_clock_hold_hour{};
std::atomic<int> g_clock_hold_minute{};
ULONGLONG g_clock_hold_next_check{};
unsigned int g_clock_hold_failures{};
std::mutex g_state_mutex;
std::optional<WorldState> g_state;
ULONGLONG g_updated_at{};
std::atomic<bool> g_refresh_pending{};

template<typename T>
bool read_value(std::uintptr_t address, T& value) {
    return !process_memory::read(address, {reinterpret_cast<char*>(&value), sizeof(value)});
}

bool time_scale_matches(float actual, float expected) noexcept {
    return std::isfinite(actual) && std::isfinite(expected) && std::fabs(actual - expected) <= 0.004f;
}

bool read_time_scale(float& value) noexcept {
    const auto base = native_invoker::game_image_base();
    return base && read_value(base + kTimeScaleRequestRva, value) && std::isfinite(value) && value > 0.0f;
}

void tick_time_scale() noexcept {
    ++g_world_tick;
    if (!g_original_time_scale || !g_applied_time_scale || g_world_tick < g_time_scale_next_tick) return;
    g_time_scale_next_tick = g_world_tick + 30;

    const auto fail = [] {
        if (++g_time_scale_failures < 64) return;
        g_original_time_scale.reset();
        g_applied_time_scale.reset();
        g_time_scale_next_tick = 0;
        g_time_scale_failures = 0;
        gta6master_log::write("Time-scale hold stopped after 64 consecutive readback failures.");
    };

    if (!time_scale_available()) {
        fail();
        return;
    }

    float current{};
    if (!read_time_scale(current)) {
        fail();
        return;
    }
    if (time_scale_matches(current, *g_applied_time_scale)) {
        g_time_scale_failures = 0;
        return;
    }

    native_invoker::invoke<void>(kSetTimeScale, *g_applied_time_scale);
    if (!read_time_scale(current) || !time_scale_matches(current, *g_applied_time_scale)) {
        fail();
        return;
    }
    g_time_scale_failures = 0;
    g_time_scale_next_tick = g_world_tick + 300;
    gta6master_log::write("Time-scale re-applied after the game changed its value.");
}

bool restore_time_scale_if_owned() noexcept {
    if (!g_original_time_scale || !g_applied_time_scale) {
        g_original_time_scale.reset();
        g_applied_time_scale.reset();
        g_time_scale_next_tick = 0;
        g_time_scale_failures = 0;
        return true;
    }

    float current{};
    if (!read_time_scale(current)) return false;
    if (!time_scale_matches(current, *g_applied_time_scale)) {
        g_original_time_scale.reset();
        g_applied_time_scale.reset();
        g_time_scale_next_tick = 0;
        g_time_scale_failures = 0;
        return true;
    }

    native_invoker::invoke<void>(kSetTimeScale, *g_original_time_scale);
    if (!read_time_scale(current) || !time_scale_matches(current, *g_original_time_scale)) return false;
    g_original_time_scale.reset();
    g_applied_time_scale.reset();
    g_time_scale_next_tick = 0;
    g_time_scale_failures = 0;
    return true;
}

bool restore_clock_pause_if_owned() noexcept {
    if (!g_original_clock_pause) return true;
    if (!clock_pause_available()) return false;
    const bool current = native_invoker::invoke<bool>(kIsClockPaused);
    if (!current) {
        g_original_clock_pause.reset();
        return true;
    }
    native_invoker::invoke<void>(kPauseClock, *g_original_clock_pause);
    if (native_invoker::invoke<bool>(kIsClockPaused) != *g_original_clock_pause) return false;
    g_original_clock_pause.reset();
    return true;
}

bool valid_clock_interval(std::int32_t milliseconds) noexcept {
    return milliseconds >= 1 && milliseconds <= 600000;
}

bool restore_clock_speed_if_owned() noexcept {
    if (!g_original_clock_interval || !g_applied_clock_interval) {
        g_original_clock_interval.reset();
        g_applied_clock_interval.reset();
        return true;
    }

    const auto current = native_invoker::invoke<std::int32_t>(kGetMillisecondsPerGameMinute);
    if (current != *g_applied_clock_interval) {
        g_original_clock_interval.reset();
        g_applied_clock_interval.reset();
        return true;
    }

    native_invoker::invoke<void>(kSetMillisecondsPerGameMinute, *g_original_clock_interval);
    const auto restored = native_invoker::invoke<std::int32_t>(kGetMillisecondsPerGameMinute);
    if (restored != *g_original_clock_interval) return false;
    g_original_clock_interval.reset();
    g_applied_clock_interval.reset();
    return true;
}

std::vector<std::uint32_t> loaded_weather_types() {
    const auto base = native_invoker::game_image_base();
    std::uint32_t count{};
    std::uintptr_t table{};
    if (!base || !read_value(base + kWeatherCountRva, count) || count > 512 ||
        !read_value(base + kWeatherTableRva, table) || !table) return {};
    std::vector<std::uint32_t> hashes;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t hash{};
        if (!read_value(table + i * 0x38, hash)) return {};
        if (hash && std::find(hashes.begin(), hashes.end(), hash) == hashes.end()) hashes.push_back(hash);
    }
    return hashes;
}

constexpr std::uint32_t joaat(const char* name) {
    std::uint32_t hash{};
    for (; *name; ++name) {
        hash += static_cast<unsigned char>(*name);
        hash += hash << 10;
        hash ^= hash >> 6;
    }
    hash += hash << 3;
    hash ^= hash >> 11;
    hash += hash << 15;
    return hash;
}

} // namespace

bool clock_available() noexcept {
    return native_invoker::ready() && native_invoker::find_handler(kGetHours) &&
        native_invoker::find_handler(kGetMinutes) && native_invoker::find_handler(kSetClock);
}

bool clock_hold_enabled() noexcept {
    return g_clock_hold_requested.load(std::memory_order_acquire);
}

bool clock_pause_available() noexcept {
    return native_invoker::ready() && native_invoker::find_handler(kPauseClock) &&
        native_invoker::find_handler(kIsClockPaused);
}

bool clock_pause_enabled() noexcept {
    return g_clock_pause_requested.load(std::memory_order_acquire);
}

bool clock_speed_available() noexcept {
    return native_invoker::ready() && native_invoker::find_handler(kGetMillisecondsPerGameMinute) &&
        native_invoker::find_handler(kSetMillisecondsPerGameMinute);
}

bool time_scale_available() noexcept {
    return native_invoker::ready() && native_invoker::find_handler(kSetTimeScale);
}

bool weather_available() noexcept {
    return native_invoker::ready() && native_invoker::find_handler(kGetWeather) &&
        native_invoker::find_handler(kSetWeather);
}

void refresh() {
    if (!native_invoker::ready() || g_refresh_pending.exchange(true)) return;
    if (!native_invoker::queue([] {
        WorldState result;
        if (clock_available()) {
            result.hour = native_invoker::invoke<int>(kGetHours);
            result.minute = native_invoker::invoke<int>(kGetMinutes);
        }
        if (clock_speed_available()) {
            const auto interval = native_invoker::invoke<std::int32_t>(kGetMillisecondsPerGameMinute);
            if (valid_clock_interval(interval)) result.milliseconds_per_game_minute = interval;
        }
        if (weather_available()) result.weather_types = loaded_weather_types();
        {
            std::lock_guard lock(g_state_mutex);
            g_state = std::move(result);
            g_updated_at = GetTickCount64();
        }
        g_refresh_pending.store(false);
    })) g_refresh_pending.store(false);
}

std::optional<WorldState> state() {
    std::lock_guard lock(g_state_mutex);
    if (!native_invoker::ready() || GetTickCount64() - g_updated_at > 2000) return std::nullopt;
    return g_state;
}

bool set_clock(int hour, int minute) {
    if (!clock_available() || hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
    return game_features::queue_action(Text::ActionQueued, [hour, minute] {
        native_invoker::invoke<void>(kSetClock, hour, minute, 0, true);
        const auto actual_hour = native_invoker::invoke<int>(kGetHours);
        const auto actual_minute = native_invoker::invoke<int>(kGetMinutes);
        if (actual_hour != hour || actual_minute != minute) return Text::ActionFailed;
        if (g_clock_hold_enabled.load(std::memory_order_acquire)) {
            g_clock_hold_hour.store(hour, std::memory_order_release);
            g_clock_hold_minute.store(minute, std::memory_order_release);
        }
        return Text::ClockApplied;
    });
}

bool set_clock_hold(bool enabled, int hour, int minute) {
    if (!clock_available() || (enabled && (hour < 0 || hour > 23 || minute < 0 || minute > 59))) return false;
    g_clock_hold_requested.store(enabled, std::memory_order_release);
    const bool queued = game_features::queue_action(Text::ActionQueued, [enabled, hour, minute] {
        if (!enabled) {
            g_clock_hold_enabled.store(false, std::memory_order_release);
            g_clock_hold_failures = 0;
            return Text::ClockHoldDisabled;
        }

        native_invoker::invoke<void>(kSetClock, hour, minute, 0, true);
        const auto actual_hour = native_invoker::invoke<int>(kGetHours);
        const auto actual_minute = native_invoker::invoke<int>(kGetMinutes);
        if (actual_hour != hour || actual_minute != minute) {
            g_clock_hold_enabled.store(false, std::memory_order_release);
            g_clock_hold_requested.store(false, std::memory_order_release);
            gta6master_log::write("Clock hold was not enabled because SET_CLOCK_TIME readback differed. requested=" +
                std::to_string(hour) + ":" + std::to_string(minute) + ", actual=" +
                std::to_string(actual_hour) + ":" + std::to_string(actual_minute));
            return Text::ClockHoldFailed;
        }

        g_clock_hold_hour.store(hour, std::memory_order_release);
        g_clock_hold_minute.store(minute, std::memory_order_release);
        g_clock_hold_failures = 0;
        g_clock_hold_next_check = GetTickCount64() + 250;
        g_clock_hold_enabled.store(true, std::memory_order_release);
        gta6master_log::write("Clock hold enabled at " + std::to_string(hour) + ":" + std::to_string(minute) + ".");
        return Text::ClockHoldEnabled;
    });
    if (!queued) g_clock_hold_requested.store(g_clock_hold_enabled.load(std::memory_order_acquire),
        std::memory_order_release);
    return queued;
}

bool set_clock_paused(bool paused) {
    if (!clock_pause_available()) return false;
    const bool previous_request = g_clock_pause_requested.exchange(paused, std::memory_order_acq_rel);
    const auto queued = game_features::queue_action(Text::ActionQueued, [paused] {
        if (paused) {
            const bool current = native_invoker::invoke<bool>(kIsClockPaused);
            if (!g_original_clock_pause) g_original_clock_pause = current;
            native_invoker::invoke<void>(kPauseClock, true);
            const bool confirmed = native_invoker::invoke<bool>(kIsClockPaused);
            if (!confirmed) {
                if (g_original_clock_pause)
                    native_invoker::invoke<void>(kPauseClock, *g_original_clock_pause);
                g_original_clock_pause.reset();
                g_clock_pause_requested.store(false, std::memory_order_release);
                gta6master_log::write("Clock pause request failed Native readback.");
                return Text::ClockPauseFailed;
            }
            gta6master_log::write("Clock pause enabled and Native readback confirmed.");
            return Text::ClockPauseEnabled;
        }

        const bool restored = restore_clock_pause_if_owned();
        g_clock_pause_requested.store(false, std::memory_order_release);
        if (!restored) {
            gta6master_log::write("Clock pause restoration could not be confirmed.");
            return Text::ClockPauseFailed;
        }
        gta6master_log::write("Clock pause disabled and previous state restored when still owned.");
        return Text::ClockPauseDisabled;
    });
    if (!queued) g_clock_pause_requested.store(previous_request, std::memory_order_release);
    return queued;
}

void tick() {
    tick_time_scale();
    if (!g_clock_hold_enabled.load(std::memory_order_acquire)) return;
    if (!clock_available()) {
        g_clock_hold_enabled.store(false, std::memory_order_release);
        g_clock_hold_requested.store(false, std::memory_order_release);
        gta6master_log::write("Clock hold stopped because a required clock Native handler became unavailable.");
        return;
    }
    const auto now = GetTickCount64();
    if (now < g_clock_hold_next_check) return;
    g_clock_hold_next_check = now + 250;

    const auto hour = g_clock_hold_hour.load(std::memory_order_acquire);
    const auto minute = g_clock_hold_minute.load(std::memory_order_acquire);
    const auto actual_hour = native_invoker::invoke<int>(kGetHours);
    const auto actual_minute = native_invoker::invoke<int>(kGetMinutes);
    if (actual_hour < 0 || actual_hour > 23 || actual_minute < 0 || actual_minute > 59) {
        if (++g_clock_hold_failures >= 64) {
            g_clock_hold_enabled.store(false, std::memory_order_release);
            g_clock_hold_requested.store(false, std::memory_order_release);
            gta6master_log::write("Clock hold disabled after 64 invalid clock reads.");
        }
        return;
    }
    if (actual_hour == hour && actual_minute == minute) {
        g_clock_hold_failures = 0;
        return;
    }

    native_invoker::invoke<void>(kSetClock, hour, minute, 0, true);
    const auto confirmed_hour = native_invoker::invoke<int>(kGetHours);
    const auto confirmed_minute = native_invoker::invoke<int>(kGetMinutes);
    if (confirmed_hour == hour && confirmed_minute == minute) {
        g_clock_hold_failures = 0;
        return;
    }
    if (++g_clock_hold_failures >= 64) {
        g_clock_hold_enabled.store(false, std::memory_order_release);
        g_clock_hold_requested.store(false, std::memory_order_release);
        gta6master_log::write("Clock hold disabled after 64 failed Native readbacks.");
    }
}

bool set_clock_speed(float multiplier) {
    if (!clock_speed_available() || !std::isfinite(multiplier) || multiplier < 0.1f || multiplier > 30.0f)
        return false;
    return game_features::queue_action(Text::ActionQueued, [multiplier] {
        const auto current = native_invoker::invoke<std::int32_t>(kGetMillisecondsPerGameMinute);
        if (!valid_clock_interval(current)) {
            gta6master_log::write("Clock speed request rejected an invalid current interval=" +
                std::to_string(current));
            return Text::ActionFailed;
        }
        if (g_applied_clock_interval && current != *g_applied_clock_interval) {
            g_original_clock_interval.reset();
            g_applied_clock_interval.reset();
            gta6master_log::write("Clock speed ownership released because the game changed the interval to " +
                std::to_string(current) + ".");
            return Text::ClockSpeedChangedByGame;
        }

        if (!g_original_clock_interval) g_original_clock_interval = current;
        const auto requested = static_cast<std::int32_t>(std::clamp(
            std::lround(static_cast<double>(*g_original_clock_interval) / multiplier), 1L, 600000L));
        native_invoker::invoke<void>(kSetMillisecondsPerGameMinute, requested);
        const auto actual = native_invoker::invoke<std::int32_t>(kGetMillisecondsPerGameMinute);
        if (actual != requested) {
            g_original_clock_interval.reset();
            g_applied_clock_interval.reset();
            gta6master_log::write("Clock speed Native readback did not match the requested interval. requested=" +
                std::to_string(requested) + ", actual=" + std::to_string(actual));
            return Text::ActionFailed;
        }
        g_applied_clock_interval = requested;
        gta6master_log::write("Clock speed applied using SET_MILLISECONDS_PER_GAME_MINUTE. interval=" +
            std::to_string(actual) + " ms/game-minute, multiplier=" + std::to_string(multiplier));
        return Text::ClockSpeedApplied;
    });
}

bool restore_clock_speed() {
    if (!clock_speed_available()) return false;
    return game_features::queue_action(Text::ActionQueued, [] {
        if (!g_original_clock_interval) return Text::ClockSpeedRestored;
        if (restore_clock_speed_if_owned()) return Text::ClockSpeedRestored;
        return Text::ActionFailed;
    });
}

bool set_time_scale(float scale) {
    if (!time_scale_available() || !std::isfinite(scale) || scale < 0.1f || scale > 1.0f) return false;
    return game_features::queue_action(Text::ActionQueued, [scale] {
        float current{};
        if (!read_time_scale(current)) return Text::ActionFailed;
        if (g_applied_time_scale && !time_scale_matches(current, *g_applied_time_scale)) {
            g_original_time_scale.reset();
            g_applied_time_scale.reset();
            g_time_scale_next_tick = 0;
            g_time_scale_failures = 0;
            return Text::TimeScaleChangedByGame;
        }
        if (!g_original_time_scale) g_original_time_scale = current;
        native_invoker::invoke<void>(kSetTimeScale, scale);
        if (!read_time_scale(current) || !time_scale_matches(current, scale)) {
            native_invoker::invoke<void>(kSetTimeScale, *g_original_time_scale);
            g_original_time_scale.reset();
            g_applied_time_scale.reset();
            g_time_scale_next_tick = 0;
            g_time_scale_failures = 0;
            return Text::ActionFailed;
        }
        g_applied_time_scale = scale;
        g_time_scale_next_tick = g_world_tick + 30;
        g_time_scale_failures = 0;
        return Text::TimeScaleApplied;
    });
}

bool restore_time_scale() {
    if (!time_scale_available()) return false;
    return game_features::queue_action(Text::ActionQueued, [] {
        if (!g_original_time_scale) return Text::ModifiersRestored;
        float current{};
        if (!read_time_scale(current)) return Text::ActionFailed;
        if (g_applied_time_scale && !time_scale_matches(current, *g_applied_time_scale)) {
            g_original_time_scale.reset();
            g_applied_time_scale.reset();
            g_time_scale_next_tick = 0;
            g_time_scale_failures = 0;
            return Text::TimeScaleChangedByGame;
        }
        return restore_time_scale_if_owned() ? Text::ModifiersRestored : Text::ActionFailed;
    });
}

bool set_weather(std::uint32_t hash) {
    if (!weather_available()) return false;
    return game_features::queue_action(Text::ActionQueued, [hash] {
        const auto types = loaded_weather_types();
        if (std::find(types.begin(), types.end(), hash) == types.end()) return Text::WeatherUnavailable;
        if (!g_original_weather) {
            WeatherState original;
            native_invoker::invoke<void>(kGetWeather, &original.previous, &original.next, &original.blend);
            if (!std::isfinite(original.blend) ||
                !read_value(native_invoker::game_image_base() + kWeatherFrozenRva, original.frozen)) return Text::ActionFailed;
            g_original_weather = original;
        }
        native_invoker::invoke<void>(kSetWeather, hash, hash, 0.0f, true);
        return Text::WeatherApplied;
    });
}

bool restore_weather() {
    if (!weather_available()) return false;
    return game_features::queue_action(Text::ActionQueued, [] {
        if (g_original_weather) {
            const auto& original = *g_original_weather;
            native_invoker::invoke<void>(kSetWeather, original.previous, original.next, original.blend, original.frozen != 0);
        }
        g_original_weather.reset();
        return Text::ModifiersRestored;
    });
}

Text weather_name(std::uint32_t hash) noexcept {
    switch (hash) {
        case joaat("sunny"): case joaat("clear"): case joaat("extrasunny"): return Text::WeatherClear;
        case joaat("clouds"): case joaat("cloudy"): return Text::WeatherClouds;
        case joaat("overcast"): return Text::WeatherOvercast;
        case joaat("rain"): case joaat("drizzle"): return Text::WeatherRain;
        case joaat("thunder"): case joaat("thunderstorm"): return Text::WeatherThunder;
        case joaat("fog"): case joaat("foggy"): case joaat("misty"): return Text::WeatherFog;
        case joaat("snow"): case joaat("snowlight"): case joaat("blizzard"): case joaat("xmas"): return Text::WeatherSnow;
        case joaat("hurricane"): return Text::WeatherHurricane;
        default: return Text::WeatherOther;
    }
}

void restore_temporary_settings() {
    g_clock_hold_enabled.store(false, std::memory_order_release);
    g_clock_hold_requested.store(false, std::memory_order_release);
    g_clock_hold_failures = 0;
    restore_clock_pause_if_owned();
    g_clock_pause_requested.store(false, std::memory_order_release);
    restore_clock_speed_if_owned();
    restore_time_scale_if_owned();
    if (g_original_weather) {
        const auto& original = *g_original_weather;
        native_invoker::invoke<void>(kSetWeather, original.previous, original.next, original.blend, original.frozen != 0);
    }
    g_original_weather.reset();
}

} // namespace world_features
