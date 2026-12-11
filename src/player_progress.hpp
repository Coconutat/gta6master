#pragma once
#include <cstdint>

namespace player_progress {
enum class MoneyAction { AddCash, DepositBuckMe, WithdrawBuckMe, RemoveCash };
inline constexpr std::int64_t max_money_amount = 10'000'000;

bool attributes_available() noexcept;
bool set_attributes(int character, const int* ranks); // character: 0 Lucia, 1 Jason; four ranks.
bool relationship_available() noexcept;
bool set_relationship(int points);
bool criminal_record_available() noexcept;
bool set_criminal_record(int character, int level);
bool money_action_available(MoneyAction action) noexcept;
bool change_money(MoneyAction action, std::int64_t amount);
bool money_busy() noexcept;
void tick();
void shutdown();
}
