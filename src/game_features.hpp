#pragma once

namespace game_features {

[[nodiscard]] bool invincibility_available() noexcept;
[[nodiscard]] bool invincibility_enabled() noexcept;
bool toggle_invincibility();
[[nodiscard]] bool stamina_available() noexcept;
bool restore_stamina();
[[nodiscard]] bool wanted_level_available() noexcept;
bool clear_wanted_level();
bool set_max_wanted_level(int level);
[[nodiscard]] const char* status() noexcept;

} // namespace game_features
