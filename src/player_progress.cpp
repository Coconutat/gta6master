#include "player_progress.hpp"
#include "fault_guard.hpp"
#include "game_features.hpp"
#include "native_invoker.hpp"
#include "process_memory.hpp"
#include "logger.hpp"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <string>

namespace player_progress {
namespace {
using namespace native_invoker;
using i18n::Text;
constexpr std::uint32_t characters[]{0x2FE5AF54, 0x257E5BAC};
constexpr std::uint32_t scopes[]{0xB3634B85, 0x25350E5C};
constexpr std::uint32_t attribute_items[]{0x9DCAFF51, 0xBCE54899, 0x5370CE85, 0x3FCF821A};
constexpr std::uint64_t rank_set = 0xC9441974E6FA0BD7, stat_set = 0x6A19A1115B220A20;
constexpr std::uint64_t relation_set = 0xE511D254B392363D, relation_grade = 0x3F29BC097139E9E0;
constexpr std::uint64_t relation_get = 0x90E741FD01D39097;
constexpr std::uint64_t criminal_score = 0x4FA3A918D3A62600, criminal_level = 0x6FD083FFCF8D1155;
constexpr std::uint64_t criminal_state = 0x8E7E5529D775CC9F, criminal_reset = 0xB99BA0E3611EFFBB;
constexpr std::uint64_t criminal_transition = 0x708516B9C4A33070;
constexpr std::uint64_t get_player = 0x2DFE46C8D8A0DAA1;
constexpr std::uint32_t currency = 0x7C407083;
constexpr std::uint32_t cash_location = 0x96F2DE61, buckme_location = 0x545AA73A;
constexpr std::uint32_t default_inventory_slot = 0xA1212100;
constexpr std::uint32_t credit_reason = 0xE9458527, debit_reason = 0x73988B76;
constexpr std::uintptr_t plan_add_rva = 0x008F8C70, plan_remove_rva = 0x02EC22C0;
constexpr std::uintptr_t create_group_rva = 0x02EC2410, submit_group_rva = 0x00DAABA0;
constexpr std::uintptr_t construct_add_rva = 0x02EBA520, destroy_add_rva = 0x00BFE920;
constexpr std::uintptr_t append_add_rva = 0x015A4F20, append_remove_rva = 0x05B66D00;
constexpr std::uintptr_t location_definition_rva = 0x03338D40, resolve_item_rva = 0x05416470;
constexpr std::uintptr_t free_plan_rva = 0x04D9C130, invalid_transaction_rva = 0x0AB3CD80;
std::atomic<bool> money_active{};
struct MoneyTransaction {
    Ped ped{};
    void* inventory{};
    MoneyAction action{};
    std::int64_t remaining{}, expected{};
    ULONGLONG submitted{};
} money;
int pending_relation{-1};
ULONGLONG relation_due{};
std::uintptr_t relation_owner{};
struct Record {
    bool active{};
    int target{}, steps{};
    bool fallback{};
    ULONGLONG started{}, due{};
} records[2];
struct alignas(16) NativeVector { float x{}, y{}, z{}, padding{}; };

template<class T> bool read(std::uintptr_t at, T& value) noexcept {
    return at && !process_memory::read(at, {reinterpret_cast<char*>(&value), sizeof(value)});
}
bool executable(std::uintptr_t rva) noexcept {
    const auto base = game_image_base();
    MEMORY_BASIC_INFORMATION info{};
    return base && VirtualQuery(reinterpret_cast<void*>(base + rva), &info, sizeof(info)) &&
        info.State == MEM_COMMIT && info.AllocationBase == reinterpret_cast<void*>(base) &&
        !(info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
        (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}
template<class F> F game_function(std::uintptr_t rva) {
    return reinterpret_cast<F>(game_image_base() + rva);
}
bool handlers(std::initializer_list<std::uint64_t> values) noexcept {
    return ready() && std::all_of(values.begin(), values.end(), [](auto value) { return find_handler(value) != nullptr; });
}
std::uintptr_t relationship() {
    std::uintptr_t result{};
    read(game_image_base() + 0x0A94B7A8, result); // Used by the three relationship workers.
    return result;
}
// Restore temporary bounds even if a worker fails. The requested relationship value persists.
bool submit_relationship(int points, std::uintptr_t object) noexcept {
    int high{}, low{};
    std::uint8_t blocked{};
    if (!read(object + 0x188, high) || !read(object + 0x18C, low) || !read(object + 0x191, blocked)) return false;
    return fault_guard::guarded_with_cleanup([&] {
        *reinterpret_cast<int*>(object + 0x188) = std::max(high, points);
        *reinterpret_cast<int*>(object + 0x18C) = std::min(low, points);
        *reinterpret_cast<std::uint8_t*>(object + 0x191) = 0;
        invoke<void>(relation_set, points, std::uint32_t{0});
    }, [&] {
        *reinterpret_cast<int*>(object + 0x188) = high;
        *reinterpret_cast<int*>(object + 0x18C) = low;
        *reinterpret_cast<std::uint8_t*>(object + 0x191) = blocked;
    });
}
bool submit_grade(int grade, std::uintptr_t object) noexcept {
    std::uint8_t blocked{};
    if (!read(object + 0x191, blocked)) return false;
    return fault_guard::guarded_with_cleanup([&] {
        *reinterpret_cast<std::uint8_t*>(object + 0x191) = 0;
        invoke<void>(relation_grade, grade);
    }, [&] {
        *reinterpret_cast<std::uint8_t*>(object + 0x191) = blocked;
    });
}
void* inventory() noexcept {
    void* result{};
    fault_guard::guarded([&] { result = reinterpret_cast<void* (*)()>(game_image_base() + 0x02EDE700)(); });
    return result;
}
std::uint32_t location(MoneyAction action) {
    return action == MoneyAction::DepositBuckMe || action == MoneyAction::WithdrawBuckMe ?
        buckme_location : cash_location;
}
bool money_balance(void* owner, MoneyAction action, std::int64_t& result) noexcept {
    bool valid = false;
    fault_guard::guarded([&] {
        result = reinterpret_cast<std::int64_t (*)(void*, std::uint32_t, std::uint32_t)>(
            game_image_base() + 0x00B1EF00)(owner, currency, location(action));
        valid = result >= 0;
    });
    return valid;
}
struct CashReward { std::uint32_t hash; float amount; std::uint32_t flags; };
struct RewardRequest {
    std::uintptr_t vtable; // Inventory grant request; constructor at the caller 0x0333C930.
    std::uint64_t context;
    std::uint32_t type;
    std::uint32_t flags;
    std::uint32_t reason;
    std::uint32_t reserved;
    std::uint32_t capacity, count;
    CashReward* rewards;
    std::uint32_t extra_capacity, extra_count;
    void* extra;
};
static_assert(sizeof(CashReward) == 12);
static_assert(sizeof(RewardRequest) == 0x40 && offsetof(RewardRequest, rewards) == 0x28);
bool grant_cash(void* owner, std::int64_t amount, std::uint32_t& transaction) noexcept {
    CashReward reward{0x64C35A35, static_cast<float>(amount), 0};
    RewardRequest request{game_image_base() + 0x0670ED20, 0, 0xBC9403C8, 0, credit_reason,
        0, 1, 1, &reward, 0, 0, nullptr};
    bool granted = false;
    fault_guard::guarded([&] {
        // The worker deep-copies both arrays before enqueueing its owned transaction object.
        reinterpret_cast<void (*)(void*, std::uint32_t*, const RewardRequest*, std::uint8_t)>(
            game_image_base() + 0x01BDFAB0)(owner, &transaction, &request, 2);
        std::uint32_t invalid{};
        granted = read(game_image_base() + invalid_transaction_rva, invalid) && transaction != invalid;
    });
    return granted;
}
// The two location planners return the same small array of concrete inventory operations.
struct InventoryGuid {
    std::uint64_t low{}, high{};
    bool valid() const { return low != 0 && high != 0; }
};
struct InventoryPlanEntry {
    InventoryGuid parent, item;
    std::int64_t amount;
    std::byte reserved[8];
    std::uint32_t slot;
};
struct InventoryPlan {
    std::uint32_t capacity{4}, count{};
    InventoryPlanEntry* entries{storage};
    InventoryPlanEntry storage[4]{};
};
struct RemoveRequest {
    std::uintptr_t vtable;
    std::uint64_t context;
    std::uint32_t reason;
    std::uint8_t flags;
    InventoryGuid item;
    std::int64_t amount;
    std::uint32_t currency_item;
};
static_assert(sizeof(InventoryPlanEntry) == 0x38 && offsetof(InventoryPlanEntry, slot) == 0x30);
static_assert(offsetof(InventoryPlan, storage) == 0x10);
static_assert(offsetof(RemoveRequest, item) == 0x18 && offsetof(RemoveRequest, currency_item) == 0x30);

bool append_credit(void* group, const InventoryPlanEntry& entry) noexcept {
    // The constructor binds the planned parent GUID and slot to the owned add request.
    alignas(16) std::byte request[0x1E8]{};
    bool constructed = false, appended = false;
    const bool completed = fault_guard::guarded_with_cleanup([&] {
        const auto* empty_guid = reinterpret_cast<const InventoryGuid*>(game_image_base() + 0x0ABB6900);
        game_function<void* (*)(void*, std::uint32_t, std::int64_t, const InventoryGuid*, std::uint32_t,
            std::uint8_t, std::uint32_t, const InventoryGuid*, void*, std::uint8_t)>(construct_add_rva)(
                request, currency, entry.amount, &entry.parent, entry.slot, 0, credit_reason, empty_guid, nullptr, 1);
        constructed = true;
        appended = game_function<bool (*)(void*, const void*, std::uint8_t)>(append_add_rva)(group, request, 0);
    }, [&] {
        if (constructed) game_function<void (*)(void*)>(destroy_add_rva)(request);
    });
    return completed && appended;
}

Text submit_account_transaction(void* owner, MoneyAction action, std::int64_t amount, std::uint32_t& id) {
    const bool deposit = action == MoneyAction::DepositBuckMe;
    InventoryPlan plan;
    void* group{};
    bool submitting = false;
    Text result = Text::MoneyTransactionFailed;
    const bool completed = fault_guard::guarded_with_cleanup([&] {
        std::uint32_t invalid{};
        if (!read(game_image_base() + invalid_transaction_rva, invalid)) return;
        const auto* definition = game_function<const void* (*)(std::uint32_t)>(location_definition_rva)(location(action));
        if (!definition) return;
        const auto planner = game_function<bool (*)(void*, std::uint32_t, std::int64_t, InventoryPlan*,
            const void*, void*)>(deposit ? plan_add_rva : plan_remove_rva);
        const bool planned = planner(owner, currency, amount, &plan, definition, nullptr);
        if (!planned || !plan.entries || plan.count > plan.capacity) {
            if (deposit && !planned) result = Text::BuckMeDepositUnavailable;
            return;
        }

        void* items{};
        if (!read(reinterpret_cast<std::uintptr_t>(owner) + 0x10, items) || !items) return;
        const auto resolve_item = game_function<void* (*)(void*, const InventoryGuid*)>(resolve_item_rva);
        auto remaining = amount;
        for (std::uint32_t i = 0; i < plan.count; ++i) {
            const auto& entry = plan.entries[i];
            if (entry.amount == 0) continue;
            if (entry.amount < 0 || entry.amount > remaining || !entry.slot || !entry.parent.valid()) return;
            if (deposit && entry.slot == default_inventory_slot) {
                result = Text::BuckMeDepositUnavailable;
                return;
            }
            // Require an existing destination or source, including when the BuckMe balance is zero.
            const auto& guid = deposit ? entry.parent : entry.item;
            if (!guid.valid() || !resolve_item(items, &guid)) return;
            remaining -= entry.amount;
        }
        if (remaining != 0) {
            if (deposit) result = Text::BuckMeDepositUnavailable;
            return;
        }

        group = game_function<void* (*)(void*, std::uint32_t, std::uint8_t, std::uint8_t)>(create_group_rva)(
            owner, deposit ? credit_reason : debit_reason, 0, 0);
        if (!group) return;
        for (std::uint32_t i = 0; i < plan.count; ++i) {
            const auto& entry = plan.entries[i];
            if (entry.amount == 0) continue;
            if (deposit) {
                if (!append_credit(group, entry)) return;
            } else {
                const RemoveRequest request{game_image_base() + 0x066E4B30, 0, debit_reason, 0,
                    entry.item, entry.amount, currency};
                if (!game_function<bool (*)(void*, const RemoveRequest*, std::uint8_t)>(append_remove_rva)(
                    group, &request, 0)) return;
            }
        }

        // The submit worker takes ownership and destroys the group on rejection.
        auto* submitted_group = group;
        group = nullptr;
        id = invalid;
        submitting = true;
        game_function<void (*)(void*, std::uint32_t*, void**)>(submit_group_rva)(owner, &id, &submitted_group);
        submitting = false;
        if (id != invalid) result = Text::MoneyTransactionPending;
    }, [&] {
        if (group) {
            // Same cancellation and destruction sequence as the game's group submit worker.
            const auto* vtable = *static_cast<const std::uintptr_t**>(group);
            fault_guard::guarded([&] { reinterpret_cast<void (*)(void*)>(vtable[0x48 / 8])(group); });
            fault_guard::guarded([&] { reinterpret_cast<void (*)(void*, int)>(vtable[0x18 / 8])(group, 1); });
        }
        if (plan.entries && plan.entries != plan.storage)
            game_function<void (*)(void*)>(free_plan_rva)(plan.entries);
    });
    // If submission faulted, it may already have been queued. Wait for balance confirmation.
    if (submitting || result == Text::MoneyTransactionPending) return Text::MoneyTransactionPending;
    return completed ? result : Text::MoneyTransactionFailed;
}

void finish_money(Text result) {
    money = {};
    money_active.store(false);
    game_features::report_status(result);
}
Text submit_money() {
    std::int64_t before{};
    if (!money_balance(money.inventory, money.action, before)) return Text::MoneyTransactionFailed;
    const auto amount = money.action == MoneyAction::AddCash ?
        std::min<std::int64_t>(money.remaining, 100000) : money.remaining;
    const bool debit = money.action == MoneyAction::WithdrawBuckMe || money.action == MoneyAction::RemoveCash;
    if (debit && before < amount) return Text::MoneyInsufficientBalance;
    if (!debit && before > INT64_MAX - amount) return Text::MoneyTransactionFailed;

    std::uint32_t transaction{};
    if (money.action == MoneyAction::AddCash) {
        if (!grant_cash(money.inventory, amount, transaction)) return Text::MoneyTransactionFailed;
    } else if (const auto status = submit_account_transaction(money.inventory, money.action, amount, transaction);
               status != Text::MoneyTransactionPending) {
        return status;
    }
    money.expected = debit ? before - amount : before + amount;
    money.remaining -= amount;
    money.submitted = GetTickCount64();
    gta6master_log::write("Currency transaction " + std::to_string(transaction) + " submitted to " +
        (location(money.action) == buckme_location ? "BuckMe" : "cash") + ", awaiting balance " +
        std::to_string(money.expected));
    return Text::MoneyTransactionPending;
}
} // namespace

bool attributes_available() noexcept { return handlers({rank_set, stat_set}); }
bool set_attributes(int character, const int* ranks) {
    if (!attributes_available() || character < 0 || character > 1 || !ranks) return false;
    std::array<int, 4> values{};
    for (int i = 0; i < 4; ++i) values[i] = std::clamp(ranks[i], 0, 100);
    return game_features::queue_action(Text::ActionQueued, [character, values] {
        for (int attribute = 0; attribute < 4; ++attribute) {
            invoke<void>(rank_set, characters[character], attribute, values[attribute]);
            invoke<void>(rank_set, characters[character], attribute + 30, values[attribute]);
            struct StatId { std::uint32_t kind, item, scope; std::int32_t index; };
            for (auto kind : {0xE118B47Eu, 0x87F41B44u}) {
                StatId id{kind, attribute_items[attribute], scopes[character], -1};
                if (!invoke<bool>(stat_set, &id, values[attribute])) return Text::ProgressFailed;
            }
        }
        return Text::AttributesSent;
    });
}
bool relationship_available() noexcept { return handlers({relation_set, relation_grade, relation_get}); }
bool set_relationship(int points) {
    if (!relationship_available()) return false;
    points = std::clamp(points, 0, 100);
    return game_features::queue_action(Text::ActionQueued, [points] {
        const auto object = relationship();
        if (!object || !submit_relationship(points, object)) return Text::ProgressFailed;
        pending_relation = points;
        relation_due = GetTickCount64() + 250;
        relation_owner = object;
        return Text::ProgressPending;
    });
}
bool criminal_record_available() noexcept {
    return handlers({criminal_score, criminal_level, criminal_state, criminal_reset, criminal_transition});
}
bool set_criminal_record(int character, int level) {
    if (!criminal_record_available() || character < 0 || character > 1 || level < 0 || level > 3) return false;
    return game_features::queue_action(Text::ActionQueued, [character, level] {
        if (records[character].active) return Text::ProgressPending;
        const auto now = GetTickCount64();
        records[character] = {true, level, 0, false, now, now};
        return Text::ProgressPending;
    });
}
bool money_action_available(MoneyAction action) noexcept {
    if (!handlers({get_player}) || !executable(0x02EDE700) || !executable(0x00B1EF00)) return false;
    if (action == MoneyAction::AddCash) return executable(0x01BDFAB0);
    if (!executable(location_definition_rva) || !executable(resolve_item_rva) || !executable(free_plan_rva) ||
        !executable(create_group_rva) || !executable(submit_group_rva)) return false;
    if (action == MoneyAction::DepositBuckMe)
        return executable(plan_add_rva) && executable(construct_add_rva) && executable(destroy_add_rva) &&
            executable(append_add_rva);
    return executable(plan_remove_rva) && executable(append_remove_rva);
}
bool change_money(MoneyAction action, std::int64_t amount) {
    if (amount <= 0 || amount > max_money_amount || money_busy() || !money_action_available(action)) return false;
    return game_features::queue_action(Text::ActionQueued, [action, amount] {
        if (money_busy()) return Text::PlayerActionAlreadyQueued;
        const auto ped = invoke<Ped>(get_player, 0);
        auto* owner = inventory();
        if (!ped.IsValid() || !owner) return Text::LocalPlayerNotReady;
        money = {ped, owner, action, amount};
        const auto status = submit_money();
        if (status == Text::MoneyTransactionPending) money_active.store(true);
        else money = {};
        return status;
    });
}
bool money_busy() noexcept { return money_active.load(); }
void tick() {
    if (pending_relation >= 0 && GetTickCount64() >= relation_due) {
        const auto points = pending_relation;
        pending_relation = -1;
        const int grade = points < 21 ? 0 : points < 61 ? 1 : points < 86 ? 2 : 3;
        if (relationship() != relation_owner || !submit_grade(grade, relation_owner)) {
            game_features::report_status(Text::ProgressFailed);
        } else {
            const auto actual = invoke<float>(relation_get);
            game_features::report_status(std::isfinite(actual) && std::abs(actual - points) < 0.5f ?
                Text::RelationshipApplied : Text::ProgressFailed);
        }
    }
    for (int character = 0; character < 2; ++character) {
        auto& record = records[character];
        if (!record.active) continue;
        const auto now = GetTickCount64();
        if (now < record.due) continue;
        const int actual = invoke<int>(criminal_level, characters[character]);
        // The menu maps game values 2,4,5,7 to its four record levels.
        const int mapped = actual == 2 ? 0 : actual == 4 ? 1 : actual == 5 ? 2 : actual == 7 ? 3 : -1;
        if (mapped == record.target) {
            record.active = false;
            game_features::report_status(Text::CriminalRecordApplied);
        } else if (mapped < 0 || record.fallback || now - record.started > 20000) {
            record.active = false;
            gta6master_log::write("Criminal record change unconfirmed: character=" + std::to_string(character) +
                ", requested=" + std::to_string(record.target) + ", game enum=" + std::to_string(actual));
            game_features::report_status(Text::ProgressFailed);
        } else if (record.steps >= 6) {
            constexpr float scores[]{-85.0f, -56.0f, -26.0f, 0.0f};
            invoke<void>(criminal_score, characters[character], scores[record.target]);
            record.fallback = true;
            record.due = now + 1500;
        } else {
            // Same incremental event path as PS5, with time-based waits instead of frame counts.
            if (invoke<int>(criminal_state, characters[character]) == 3)
                invoke<void>(criminal_reset, characters[character], 0);
            const std::uint32_t action = mapped < record.target ? 0xA03E7082u :
                (actual == 4 ? 0x6D9937B9u : 0x5BF31C91u);
            invoke<void>(criminal_transition, characters[character], action, NativeVector{});
            ++record.steps;
            record.due = now + 1500;
        }
    }
    if (!money_busy()) return;
    if (!(invoke<Ped>(get_player, 0) == money.ped) || inventory() != money.inventory) {
        finish_money(Text::MoneyTransactionInterrupted); return;
    }
    std::int64_t balance{};
    if (!money_balance(money.inventory, money.action, balance)) {
        finish_money(Text::MoneyTransactionInterrupted); return;
    }
    if (balance == money.expected) {
        if (money.remaining == 0) finish_money(Text::MoneyTransactionComplete);
        else if (const auto status = submit_money(); status != Text::MoneyTransactionPending) finish_money(status);
    } else if (GetTickCount64() - money.submitted > 10000) finish_money(Text::MoneyTransactionUnconfirmed);
}
void shutdown() {
    pending_relation = -1;
    for (auto& record : records) record.active = false;
    if (money_busy()) finish_money(Text::MoneyTransactionInterrupted);
}
} // namespace player_progress
