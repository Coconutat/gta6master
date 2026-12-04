#include "trainer_features.hpp"

#include "game_features.hpp"
#include "logger.hpp"
#include "process_memory.hpp"
#include "vehicle_spawn.hpp"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace trainer_features {
namespace {
using namespace native_invoker;
using i18n::Text;
constexpr std::uint64_t player = 0x2DFE46C8D8A0DAA1, exists = 0xD1F0E9882BD42914;
constexpr std::uint64_t current_vehicle = 0xE5D157829F6B52FE;
constexpr std::uint64_t get_entity_speed = 0x5ACC207E04945AEF;
constexpr std::uint64_t set_entity_invincible = 0x3BD903475A3C78C9;
constexpr std::uint64_t set_entity_proofs = 0x9076F4470511F663;
constexpr std::uint64_t get_entity_can_be_damaged = 0x0D0FFA028A20618C;
constexpr std::uint64_t set_vehicle_fixed = 0x562E51A9867EED7D;
constexpr std::uint64_t set_entity_visible = 0x7CD027BC15860A21;
constexpr std::uint64_t ragdoll = 0xA95AB1D54ED7C88F, breath = 0xD7261ADD945BD73A;
constexpr std::uint64_t refill_breath = 0x16CA1E254AE061BD;
constexpr std::uint64_t set_ped_guard_flags = 0x988D727BD996A138;
constexpr std::uint64_t clear_ped_guard_flags = 0x302FF5B42792EFE0;
constexpr std::uint64_t tyres = 0xCAEF901A142F5B16;
constexpr std::uint64_t armour_max = 0x9B2B5774602469A3, armour_set = 0xC3357AF4A6E5DEC9;
constexpr std::uint64_t fuel_set = 0x27AF2B2CB362AC7B;
constexpr std::uint64_t focus = 0x99BABF1DDA091077, clear_focus = 0x1B6C104179335083;
constexpr std::uint64_t collision_request = 0xAF2E76B07C5728E9, collision_ready = 0xEC63BA54940423B9;
constexpr std::uint64_t ground_query = 0x9CE61954D5D63565;
constexpr std::uint64_t coordinates = 0x6C660BB25792A0F9, heading_get = 0x91D0AAF83DCF226A;
constexpr std::uint64_t move = 0xA3DF0FC3F6E71CA9;
constexpr std::uint64_t freeze = 0x294E68AB82610485, is_frozen = 0xA848BFF0F7C2B682;
constexpr std::uint64_t collision = 0xB7EC78A51FA7F137;
constexpr std::uint64_t collision_disabled = 0xF0BA562555D0522C, velocity = 0x91692E90E3664484;
constexpr std::uint64_t camera_rotation = 0xA7D6A859FDAD2D4A;
constexpr std::uint64_t model_is_ped = 0x292E82253C0F6216;
constexpr std::uint64_t model_request = 0x9DB903CF05D701C5;
constexpr std::uint64_t model_loaded = 0x8D3BF9249A7145EE;
constexpr std::uint64_t model_release = 0xD742B065B5269106;
constexpr std::uint64_t create_ped = 0xC3A8018F37C83A00;
constexpr std::uint64_t delete_entity = 0x18DF83E9A16B15F6;
constexpr std::uint64_t is_entity_a_ped = 0xD225B15A307E896E;
constexpr std::uint64_t mod_add = 0xF8D9720AB9633C40, mod_remove = 0xBAF45734DD937C4E;
constexpr std::uint64_t nitro_fill = 0xF8608BD96BB7A1E7;
constexpr std::uint32_t nitro_category = 0xCF237743, nitro_part = 0x587B20F4;
constexpr std::uint64_t tracker_burst_check = 0x0522993D57192214;
constexpr std::uint64_t tracker_tyre_fix = 0xE96DF8FD94B93678;
constexpr std::uint32_t tracker_category = 0x8C570222;
constexpr std::uint32_t known_trackers[]{0x8BC8BE8D, 0xBCD8A25F, 0x3A402C7E, 0x6CFDDD3E};

constexpr auto count = static_cast<std::size_t>(Toggle::Count);
std::array<std::atomic<bool>, count> desired{};
struct Applied {
    Entity entity{};
    bool active{};
    bool flag{};
    float number{};
    int state{};
    unsigned failures{};
};
std::array<Applied, count> applied{};
struct ProofState {
    Ped ped{};
    std::uint8_t initial_mask{};
    std::uint8_t last_requested{};
    bool active{};
};
ProofState proof_state;
struct InfiniteBreathState {
    Ped ped{};
    ULONGLONG last_submit{};
    unsigned failures{};
    bool confirmed{};
} infinite_breath_state;
struct PedSpawnWork {
    Ped player{};
    std::uint64_t model{};
    Vector3 position{};
    float heading{};
    ULONGLONG started{};
    ULONGLONG next_poll{};
    bool active{};
} ped_spawn_work;
std::vector<Ped> spawned_peds;
std::atomic<bool> ped_spawn_pending_state{};
std::atomic<std::size_t> spawned_ped_count_state{};
constexpr std::size_t max_spawned_peds = 8;
struct NoGrabState {
    Ped ped{};
    std::uint32_t applied_mask{};
    ULONGLONG last_update{};
    unsigned failures{};
    bool active{};
} no_grab_state;
std::atomic<float> noclip_speed{10.0f};
std::atomic<HWND> menu_window{};
std::atomic<float> vehicle_speed_mps{std::numeric_limits<float>::quiet_NaN()};
std::atomic<float> vehicle_engine_current{std::numeric_limits<float>::quiet_NaN()};
std::atomic<float> vehicle_engine_maximum{std::numeric_limits<float>::quiet_NaN()};
ULONGLONG vehicle_speed_last_update{};
ULONGLONG vehicle_engine_last_update{};
Entity vehicle_engine_target{};
ULONGLONG last_noclip{};
bool stopping{};
std::atomic<bool> teleport_active{};
std::atomic<bool> tracker_is_pending{};
struct TrackerRemoval {
    Ped ped{};
    Entity vehicle{};
    std::uint32_t entity_id{};
    std::uint32_t part{};
    unsigned attempts{};
    ULONGLONG started{}, last_submit{}, last_check{};
} tracker_removal;
Entity auto_repair_vehicle{};
ULONGLONG auto_repair_last_check{};
ULONGLONG auto_repair_last_repair{};
ULONGLONG vehicle_invincibility_last_check{};
struct Teleport {
    Ped ped{};
    Entity entity{};
    Vector3 target{};
    Vector3 origin{};
    float heading{};
    float origin_heading{};
    bool ground{};
    bool moved{};
    bool origin_valid{};
    bool undo{};
    ULONGLONG started{}, placed{};
    unsigned ready_samples{};
} teleport;
struct TeleportUndo {
    Ped ped{};
    Entity entity{};
    Vector3 position{};
    float heading{};
    bool available{};
} last_teleport;
std::atomic<bool> has_teleport_undo{};
struct Nitro {
    Entity vehicle{};
    std::uint32_t original{};
    enum class Phase { Idle, Installing, Active, Restoring } phase{};
    ULONGLONG submitted{};
} nitro;

template<class T> bool read(std::uintptr_t address, T& value) noexcept {
    return address && !process_memory::read(address, {reinterpret_cast<char*>(&value), sizeof(value)});
}
bool handlers(std::initializer_list<std::uint64_t> hashes) noexcept {
    return ready() && std::all_of(hashes.begin(), hashes.end(), [](auto hash) { return find_handler(hash) != nullptr; });
}
bool proof_toggle(Toggle feature) noexcept {
    return feature == Toggle::BulletProof || feature == Toggle::FireProof ||
        feature == Toggle::ExplosionProof || feature == Toggle::MeleeProof;
}
bool executable(std::uintptr_t rva) noexcept {
    const auto base = game_image_base();
    MEMORY_BASIC_INFORMATION info{};
    return base && VirtualQuery(reinterpret_cast<void*>(base + rva), &info, sizeof(info)) &&
        info.State == MEM_COMMIT && info.AllocationBase == reinterpret_cast<void*>(base) &&
        !(info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
        (info.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}
template<std::size_t Size>
bool code_signature_matches(std::uintptr_t rva, const std::array<int, Size>& signature) noexcept {
    const auto base = game_image_base();
    if (!base || !executable(rva)) return false;
    std::array<std::uint8_t, Size> actual{};
    if (!read(base + rva, actual)) return false;
    for (std::size_t i = 0; i < Size; ++i) {
        if (signature[i] >= 0 && actual[i] != static_cast<std::uint8_t>(signature[i])) return false;
    }
    return true;
}
bool ragdoll_routes_match() noexcept {
    constexpr std::array<int, 36> entity_resolver{
        0x80, 0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, -1, -1, -1, -1,
        0x48, 0x85, 0xC0, 0x74, 0x1E, 0x48, 0x89, 0xC6, 0x48, 0x8B, 0x00,
        0xBA, 0xF1, 0xD2, 0x1D, 0x29, 0x48, 0x89, 0xF1, 0xFF, 0x50, 0x08,
        0x84, 0xC0, 0x74
    };
    constexpr std::array<int, 42> component_getter{
        0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00,
        0x75, 0x3A, 0x81, 0xE1, 0xFF, 0xFF, 0x01, 0x00, 0x0F, 0xAF, 0x0D,
        -1, -1, -1, -1, 0x48, 0x8B, 0x05, -1, -1, -1, -1, 0x83, 0xC1, 0x38,
        0x0F, 0xB7, 0x04, 0x48
    };
    constexpr std::array<int, 42> component_setter{
        0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0x81,
        0xAC, 0x04, 0x00, 0x00, 0x48, 0x89, 0xCE, 0x89, 0xD1, 0x89, 0xD7, 0x83,
        0xE1, 0x0F, 0x89, 0xC5, 0x83, 0xE0, 0xF0, 0x09, 0xC8, 0xC1, 0xE5, 0x1C,
        0x89, 0x86, 0xAC, 0x04, 0x00, 0x00
    };
    return code_signature_matches(0x007BA630, entity_resolver) &&
        code_signature_matches(0x050F21C0, component_getter) &&
        code_signature_matches(0x00EC7D40, component_setter);
}
std::uintptr_t resolve(Entity guid) noexcept;
std::uintptr_t component(Entity guid, std::uintptr_t getter) noexcept;
bool breath_component_resolver_matches() noexcept {
    constexpr std::uintptr_t resolver_rva = 0x04FDF400;
    constexpr std::array<std::uint8_t, 34> signature{
        0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00,
        0x75, 0x3A, 0x81, 0xE1, 0xFF, 0xFF, 0x01, 0x00, 0x0F, 0xAF, 0x0D, 0xB1,
        0xFA, 0xBD, 0x05, 0x48, 0x8B, 0x05, 0xB6, 0xFA, 0xBD, 0x05
    };
    const auto base = game_image_base();
    if (!base || !executable(resolver_rva)) return false;
    std::array<std::uint8_t, signature.size()> actual{};
    if (!read(base + resolver_rva, actual)) return false;
    for (std::size_t i = 0; i < signature.size(); ++i) {
        if ((i >= 23 && i < 27) || (i >= 30 && i < 34)) continue;
        if (actual[i] != signature[i]) return false;
    }
    return true;
}
bool guard_flag_component_resolver_matches() noexcept {
    constexpr std::uintptr_t resolver_rva = 0x04EF6280;
    constexpr std::array<std::uint8_t, 42> signature{
        0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00,
        0x75, 0x3A, 0x81, 0xE1, 0xFF, 0xFF, 0x01, 0x00, 0x0F, 0xAF, 0x0D, 0xB1,
        0xFA, 0xBD, 0x05, 0x48, 0x8B, 0x05, 0xB6, 0xFA, 0xBD, 0x05, 0x83, 0xC1,
        0x40, 0x0F, 0xB7, 0x04, 0x48, 0x48
    };
    const auto base = game_image_base();
    if (!base || !executable(resolver_rva)) return false;
    std::array<std::uint8_t, signature.size()> actual{};
    if (!read(base + resolver_rva, actual)) return false;
    for (std::size_t i = 0; i < signature.size(); ++i) {
        if ((i >= 23 && i < 27) || (i >= 30 && i < 34)) continue;
        if (actual[i] != signature[i]) return false;
    }
    return true;
}
bool visibility_component_resolver_matches() noexcept {
    constexpr std::uintptr_t resolver_rva = 0x04FF0CE0;
    constexpr std::array<std::uint8_t, 24> signature{
        0xB8, 0x11, 0x05, 0x00, 0x00, 0x48, 0x8D, 0x15,
        0xC4, 0xE6, 0xBC, 0x05, 0xC4, 0xE2, 0x78, 0xF7,
        0xC1, 0x4C, 0x69, 0xC0, 0x38, 0x02, 0x00, 0x00
    };
    const auto base = game_image_base();
    if (!base || !executable(resolver_rva)) return false;
    std::array<std::uint8_t, signature.size()> actual{};
    if (!read(base + resolver_rva, actual)) return false;
    for (std::size_t i = 0; i < signature.size(); ++i) {
        if (i >= 8 && i < 12) continue;
        if (actual[i] != signature[i]) return false;
    }
    return true;
}
bool read_visibility_state(Entity guid, std::uint8_t& state) noexcept {
    const auto entity = resolve(guid);
    std::uint32_t handle{};
    if (!entity || !visibility_component_resolver_matches() || !read(entity + 0x9C, handle)) return false;
    std::uintptr_t address{};
    __try {
        address = reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(
            game_image_base() + 0x04FF0CE0)(handle);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
    return address && read(address + 0x28, state);
}
bool set_visibility(Entity entity, bool visible) noexcept {
    std::uint8_t before{};
    if (!read_visibility_state(entity, before)) return false;

    // The second Native argument also controls the neighboring component bit.
    // Pass its inverse so the worker preserves the currently observed bit.
    const bool preserve_neighbor = (before & 0x02) == 0;
    invoke<void>(set_entity_visible, entity, visible, preserve_neighbor);

    std::uint8_t after{};
    return read_visibility_state(entity, after) && ((after & 0x01) != 0) == visible &&
        ((after ^ before) & 0x02) == 0;
}
constexpr std::array<std::uint32_t, 21> guard_flag_descriptors{
    0x0002000F, 0x0002000E, 0x00020011, 0x00020012, 0x000200C2, 0x00020010,
    0x00010006, 0x00010007, 0x0001000A, 0x00010005, 0x0001000C, 0x00010004,
    0x00010000, 0x00010008, 0x00010009, 0x00010003, 0x00010001, 0x0001000B,
    0x00020077, 0x00010002, 0x0002036C
};
constexpr std::uint32_t guard_flag_write_mask = 0x001FF7FF;
bool guard_flag_table_matches() noexcept {
    const auto base = game_image_base();
    if (!base || !guard_flag_component_resolver_matches()) return false;
    std::array<std::uint32_t, guard_flag_descriptors.size()> actual{};
    return read(base + 0x09097100, actual) && actual == guard_flag_descriptors;
}
bool read_guard_flags(Ped ped, std::uint32_t& available_mask, std::uint32_t& active_mask) noexcept {
    const auto base = game_image_base();
    const auto entity = resolve(ped);
    if (!base || !entity || !guard_flag_table_matches()) return false;

    std::uintptr_t component64{};
    for (const auto descriptor : guard_flag_descriptors) {
        if ((descriptor & 0x10000) == 0) {
            component64 = component(ped, 0x04EF6280);
            break;
        }
    }

    available_mask = 0;
    active_mask = 0;
    for (std::size_t index = 0; index < guard_flag_descriptors.size(); ++index) {
        const auto descriptor = guard_flag_descriptors[index];
        const auto bit = 1u << (descriptor & 0x1Fu);
        std::uintptr_t flags_address{};
        if (descriptor & 0x10000) {
            const auto offset = ((descriptor >> 3) & 0x1FFFDFFCu) + 528u;
            if (entity <= std::numeric_limits<std::uintptr_t>::max() - offset) flags_address = entity + offset;
        } else if (component64) {
            const auto offset = ((descriptor >> 3) & 0x1FFF9FFCu) + 16u;
            if (component64 <= std::numeric_limits<std::uintptr_t>::max() - offset)
                flags_address = component64 + offset;
        }

        std::uint32_t word{};
        if (!read(flags_address, word)) continue;
        const auto slot = 1u << index;
        available_mask |= slot;
        if (word & bit) active_mask |= slot;
    }
    return available_mask != 0;
}
void restore_no_grab() noexcept {
    if (!no_grab_state.active) return;
    if (invoke<bool>(exists, no_grab_state.ped)) {
        std::uint32_t available_mask{}, active_mask{};
        if (read_guard_flags(no_grab_state.ped, available_mask, active_mask)) {
            const auto restore_mask = no_grab_state.applied_mask & available_mask & active_mask;
            if (restore_mask) {
                invoke<void>(clear_ped_guard_flags, no_grab_state.ped, restore_mask);
                std::uint32_t verified_available{}, verified_active{};
                if (!read_guard_flags(no_grab_state.ped, verified_available, verified_active) ||
                    (verified_active & restore_mask))
                    gta6master_log::write("Some anti-grab flags could not be restored.");
            }
        } else {
            gta6master_log::write("Anti-grab flags could not be read for restoration.");
        }
    }
    no_grab_state = {};
}
void no_grab_tick(Ped ped) {
    if (!desired[static_cast<std::size_t>(Toggle::NoGrab)].load()) {
        restore_no_grab();
        return;
    }
    if (!ped.IsValid() || !invoke<bool>(exists, ped)) return;
    if (no_grab_state.active && !(no_grab_state.ped == ped)) restore_no_grab();
    if (!no_grab_state.active) {
        std::uint32_t available_mask{}, active_mask{};
        if (!read_guard_flags(ped, available_mask, active_mask)) return;
        no_grab_state.ped = ped;
        no_grab_state.active = true;
    }

    const auto now = GetTickCount64();
    if (no_grab_state.last_update && now - no_grab_state.last_update < 100) return;
    std::uint32_t available_mask{}, active_mask{};
    if (!read_guard_flags(ped, available_mask, active_mask)) return;
    const auto request_mask = available_mask & ~active_mask & guard_flag_write_mask;
    if (!request_mask) {
        no_grab_state.last_update = now;
        return;
    }

    invoke<void>(set_ped_guard_flags, ped, request_mask);
    no_grab_state.last_update = now;
    std::uint32_t verified_available{}, verified_active{};
    if (read_guard_flags(ped, verified_available, verified_active)) {
        const auto applied = request_mask & verified_available & verified_active;
        if (applied) {
            no_grab_state.applied_mask |= applied;
            no_grab_state.failures = 0;
            return;
        }
    }

    ++no_grab_state.failures;
    gta6master_log::write("Anti-grab flag request did not pass readback. failures=" +
        std::to_string(no_grab_state.failures));
    if (no_grab_state.failures >= 3) {
        desired[static_cast<std::size_t>(Toggle::NoGrab)].store(false);
        restore_no_grab();
        game_features::report_status(Text::NoGrabUnconfirmed);
    }
}
bool air_timer(Ped ped, float& seconds) noexcept {
    const auto base = game_image_base();
    const auto entity = resolve(ped);
    std::uint32_t handle{};
    if (!entity || !base || !breath_component_resolver_matches() || !read(entity + 0x9C, handle)) return false;
    std::uintptr_t component_address{};
    __try {
        component_address = reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(base + 0x04FDF400)(handle);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!component_address || !read(component_address + 0x5F14, seconds)) return false;
    return std::isfinite(seconds) && seconds >= 0.0f && seconds <= 600.0f;
}
void infinite_breath_tick(Ped ped) {
    if (!desired[static_cast<std::size_t>(Toggle::InfiniteBreath)].load()) {
        infinite_breath_state = {};
        return;
    }
    if (!ped.IsValid() || !invoke<bool>(exists, ped)) return;
    if (!(infinite_breath_state.ped == ped)) infinite_breath_state = {ped};

    const auto now = GetTickCount64();
    float seconds{};
    if (!air_timer(ped, seconds)) return;
    if (seconds <= 0.25f || (infinite_breath_state.last_submit && now - infinite_breath_state.last_submit < 100)) return;

    invoke<void>(refill_breath, false, 100.0f);
    infinite_breath_state.last_submit = now;
    float verified_seconds{};
    if (air_timer(ped, verified_seconds) && verified_seconds <= 0.05f) {
        infinite_breath_state.failures = 0;
        if (!infinite_breath_state.confirmed) {
            infinite_breath_state.confirmed = true;
            gta6master_log::write("Infinite breath Native reset the drowning timer and passed readback.");
            game_features::report_status(Text::InfiniteBreathActive);
        }
        return;
    }

    ++infinite_breath_state.failures;
    gta6master_log::write("Infinite breath readback did not reset the drowning timer. failures=" +
        std::to_string(infinite_breath_state.failures));
    if (infinite_breath_state.failures >= 3) {
        desired[static_cast<std::size_t>(Toggle::InfiniteBreath)].store(false);
        infinite_breath_state = {};
        game_features::report_status(Text::InfiniteBreathUnconfirmed);
    }
}
// These accessors and offsets were checked against Scarlett workers, not copied from PS5.
std::uintptr_t resolve(Entity guid) noexcept {
    if (!guid.IsValid() || !executable(0x007BA630)) return 0;
    __try {
        return reinterpret_cast<std::uintptr_t (*)(const Entity*)>(game_image_base() + 0x007BA630)(&guid);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
std::uintptr_t component(Entity guid, std::uintptr_t getter) noexcept {
    const auto entity = resolve(guid);
    std::uint32_t id{};
    if (!read(entity ? entity + 0x9C : 0, id) || !executable(getter)) return 0;
    __try {
        return reinterpret_cast<std::uintptr_t (*)(std::uint32_t)>(game_image_base() + getter)(id);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool read_ragdoll_state(Entity guid, int& state) noexcept {
    if (!ragdoll_routes_match()) return false;
    const auto comp = component(guid, 0x050F21C0);
    std::uint32_t flags{};
    if (!read(comp ? comp + 0x4AC : 0, flags)) return false;
    state = static_cast<int>(flags & 0xF);
    return true;
}
enum class RagdollRestoreResult { Restored, StateChanged, Failed };
RagdollRestoreResult restore_ragdoll(Entity guid, int state) noexcept {
    if (!ragdoll_routes_match()) return RagdollRestoreResult::Failed;
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        int current{};
        if (!read_ragdoll_state(guid, current)) return RagdollRestoreResult::Failed;
        if (current != 0) return RagdollRestoreResult::StateChanged;
        const auto comp = component(guid, 0x050F21C0);
        if (!comp) return RagdollRestoreResult::Failed;
        __try {
            reinterpret_cast<void (*)(void*, int)>(game_image_base() + 0x00EC7D40)(
                reinterpret_cast<void*>(comp), state);
        } __except(EXCEPTION_EXECUTE_HANDLER) { return RagdollRestoreResult::Failed; }
        int actual{};
        if (!read_ragdoll_state(guid, actual)) return RagdollRestoreResult::Failed;
        if (actual == (state & 0xF)) return RagdollRestoreResult::Restored;
        if (actual != 0) return RagdollRestoreResult::StateChanged;
    }
    return RagdollRestoreResult::Failed;
}
bool breath_limit(Entity guid, float& limit) noexcept {
    const auto comp = component(guid, 0x05049640);
    std::uintptr_t data{};
    if (comp && read(comp + 0x20, data) && read(data ? data + 0x1C : 0, limit)) return std::isfinite(limit);
    const auto entity = resolve(guid);
    if (!entity || !executable(0x00A78F00)) return false;
    __try {
        limit = reinterpret_cast<float (*)(void*)>(game_image_base() + 0x00A78F00)(reinterpret_cast<void*>(entity));
        return std::isfinite(limit);
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
std::uintptr_t proof_component(Entity guid) noexcept {
    const auto entity = resolve(guid);
    if (!entity || !executable(0x0157B710)) return 0;
    __try {
        return reinterpret_cast<std::uintptr_t (*)(void*)>(game_image_base() + 0x0157B710)(
            reinterpret_cast<void*>(entity));
    } __except(EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool proof_flags(Ped ped, std::uint32_t& flags) noexcept {
    const auto component = proof_component(ped);
    return read(component ? component + 0x10 : 0, flags);
}
std::uint8_t proof_mask_from_flags(std::uint32_t flags) noexcept {
    return static_cast<std::uint8_t>(
        ((flags >> 0) & 1u) | (((flags >> 1) & 1u) << 1) | (((flags >> 6) & 1u) << 2) |
        (((flags >> 2) & 1u) << 3) | (((flags >> 3) & 1u) << 4) | (((flags >> 8) & 1u) << 5) |
        (((flags >> 9) & 1u) << 6) | (((flags >> 11) & 1u) << 7));
}
std::uint8_t requested_proof_mask() noexcept {
    std::uint8_t mask{};
    if (desired[static_cast<std::size_t>(Toggle::BulletProof)].load()) mask |= 1u << 0;
    if (desired[static_cast<std::size_t>(Toggle::FireProof)].load()) mask |= 1u << 1;
    if (desired[static_cast<std::size_t>(Toggle::ExplosionProof)].load()) mask |= 1u << 2;
    if (desired[static_cast<std::size_t>(Toggle::MeleeProof)].load()) mask |= 1u << 3;
    return mask;
}
void release_proofs() noexcept {
    if (!proof_state.active) return;
    std::uint32_t flags{};
    if (invoke<bool>(exists, proof_state.ped) && proof_flags(proof_state.ped, flags)) {
        const auto current = proof_mask_from_flags(flags);
        const auto next = static_cast<std::uint8_t>(current &
            ~(proof_state.last_requested & ~proof_state.initial_mask));
        if (next != current) {
            invoke<void>(set_entity_proofs, proof_state.ped, static_cast<std::uint32_t>(next),
                (flags & 0x400u) != 0);
        }
    }
    proof_state = {};
}
void proof_tick(Ped ped) {
    const auto requested = requested_proof_mask();
    if (proof_state.active && !(proof_state.ped == ped)) release_proofs();
    if (!requested && !proof_state.active) return;
    if (!ped.IsValid() || !invoke<bool>(exists, ped)) {
        if (proof_state.active) proof_state = {};
        return;
    }
    if (!proof_state.active) {
        std::uint32_t flags{};
        if (!proof_flags(ped, flags)) return;
        proof_state = {ped, proof_mask_from_flags(flags), 0, true};
    }

    std::uint32_t flags{};
    if (!proof_flags(ped, flags)) return;
    const auto current = proof_mask_from_flags(flags);
    const auto next = static_cast<std::uint8_t>((requested | current) &
        ~(proof_state.last_requested & ~requested & ~proof_state.initial_mask));
    if (next != current) {
        invoke<void>(set_entity_proofs, ped, static_cast<std::uint32_t>(next), (flags & 0x400u) != 0);
        std::uint32_t verified{};
        if (!proof_flags(ped, verified) || proof_mask_from_flags(verified) != next ||
            ((verified ^ flags) & 0x400u) != 0) {
            gta6master_log::write("Damage-proof Native did not read back the requested mask.");
        }
    }
    proof_state.last_requested = requested;
    if (!requested) proof_state = {};
}
bool vehicle_part(Entity guid, std::uint32_t category, std::uint32_t& part) noexcept {
    const auto entity = resolve(guid);
    std::uint32_t id{};
    if (!read(entity ? entity + 0x9C : 0, id) || !component(guid, 0x04E681D0) ||
        !executable(0x01244DC0)) return false;
    __try {
        // Scarlett's accessor reads the part at +0x20, unlike the PS5 menu's +0x1C.
        reinterpret_cast<void (*)(std::uint32_t*, std::uint32_t, std::uint32_t)>(
            game_image_base() + 0x01244DC0)(&part, id, category);
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return false; }
}
enum class TrackerScan { Failed, Absent, Found, NotRemovable };
struct TrackerPart { std::uint32_t id{}; bool removable{}; };
TrackerScan scan_tracker(Entity guid, TrackerPart& tracker) noexcept {
    const auto entity = resolve(guid);
    std::uint32_t entity_id{}, count{};
    std::uintptr_t comp{}, entries{};
    if (!read(entity ? entity + 0x9C : 0, entity_id) || !(comp = component(guid, 0x04E681D0)) ||
        !read(comp + 0x304, count) || !read(comp + 0x308, entries) || count > 256 ||
        (count != 0 && !entries) || entries > std::numeric_limits<std::uintptr_t>::max() -
            static_cast<std::uintptr_t>(count) * sizeof(std::uintptr_t)) return TrackerScan::Failed;

    for (std::uint32_t i = 0; i < count; ++i) {
        std::uintptr_t entry{}, definition{};
        std::uint32_t category{}, part{};
        std::uint8_t removable{};
        if (!read(entries + static_cast<std::uintptr_t>(i) * sizeof(entry), entry) || !entry ||
            !read(entry + 0x10, definition)) return TrackerScan::Failed;
        if (!definition) continue;
        if (!read(definition + 0x0C, category)) return TrackerScan::Failed;
        if (category != tracker_category) continue;
        if (!read(entry + 0x20, part) || !read(entry + 0x19, removable)) return TrackerScan::Failed;
        if (std::find(std::begin(known_trackers), std::end(known_trackers), part) == std::end(known_trackers))
            continue;
        tracker = {part, removable == 1};
        return tracker.removable ? TrackerScan::Found : TrackerScan::NotRemovable;
    }
    return TrackerScan::Absent;
}
bool vehicle_entity_id(Entity vehicle, std::uint32_t& id) noexcept {
    const auto entity = resolve(vehicle);
    return entity && read(entity + 0x9C, id);
}
void auto_repair_tick(Entity vehicle) {
    auto& wanted = desired[static_cast<std::size_t>(Toggle::AutoRepair)];
    auto& state = applied[static_cast<std::size_t>(Toggle::AutoRepair)];
    if (!wanted.load() || !vehicle.IsValid() || !invoke<bool>(exists, vehicle)) {
        state = {};
        auto_repair_vehicle = {};
        auto_repair_last_check = 0;
        auto_repair_last_repair = 0;
        return;
    }
    if (!(auto_repair_vehicle == vehicle)) {
        auto_repair_vehicle = vehicle;
        auto_repair_last_check = 0;
        auto_repair_last_repair = 0;
    }
    if (!state.active) {
        state.entity = vehicle;
        state.active = true;
    }
    const auto now = GetTickCount64();
    if (auto_repair_last_check && now - auto_repair_last_check < 3000) return;
    auto_repair_last_check = now;
    std::array<bool, 6> burst{};
    std::uint32_t burst_tyres{};
    for (std::size_t tyre = 0; tyre < burst.size(); ++tyre) {
        burst[tyre] = invoke<bool>(tracker_burst_check, vehicle, static_cast<std::int32_t>(tyre), false);
        if (burst[tyre]) ++burst_tyres;
    }
    float engine_current{}, engine_maximum{};
    const bool engine_read = vehicle_spawn::engine_condition(vehicle, engine_current, engine_maximum);
    const bool engine_damaged = engine_read && engine_current < engine_maximum * 0.999f;
    if (burst_tyres == 0 && !engine_damaged && auto_repair_last_repair &&
        now - auto_repair_last_repair < 10000) return;

    invoke<void>(set_vehicle_fixed, vehicle);
    if (find_handler(fuel_set)) invoke<void>(fuel_set, vehicle, 1.0f);
    for (std::size_t tyre = 0; tyre < burst.size(); ++tyre)
        if (burst[tyre]) invoke<void>(tracker_tyre_fix, vehicle, static_cast<std::int32_t>(tyre));
    auto_repair_last_repair = now;
    std::uint32_t burst_tyres_after{};
    for (std::size_t tyre = 0; tyre < burst.size(); ++tyre)
        if (invoke<bool>(tracker_burst_check, vehicle, static_cast<std::int32_t>(tyre), false))
            ++burst_tyres_after;
    float engine_current_after{}, engine_maximum_after{};
    const bool engine_read_after = vehicle_spawn::engine_condition(
        vehicle, engine_current_after, engine_maximum_after);
    gta6master_log::write("Automatic vehicle repair submitted. burst tyres before repair=" +
        std::to_string(burst_tyres) + ", burst tyres after repair readback=" +
        std::to_string(burst_tyres_after) + ", engine read=" + (engine_read ? "yes" : "no") +
        (engine_read ? ", engine condition=" + std::to_string(engine_current) + "/" +
            std::to_string(engine_maximum) : "") + ", engine after read=" +
        (engine_read_after ? "yes" : "no") + (engine_read_after ? ", engine condition after=" +
            std::to_string(engine_current_after) + "/" + std::to_string(engine_maximum_after) : ""));
}
void vehicle_speed_tick(Entity vehicle) {
    const auto window = menu_window.load(std::memory_order_acquire);
    if (!window || !IsWindowVisible(window)) {
        vehicle_speed_mps.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        vehicle_engine_current.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        vehicle_engine_maximum.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        vehicle_speed_last_update = 0;
        vehicle_engine_last_update = 0;
        vehicle_engine_target = {};
        return;
    }

    const auto now = GetTickCount64();
    if (vehicle_speed_last_update && now - vehicle_speed_last_update < 100) return;
    vehicle_speed_last_update = now;
    if (!vehicle.IsValid()) {
        vehicle_speed_mps.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        vehicle_engine_current.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        vehicle_engine_maximum.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        vehicle_engine_last_update = 0;
        vehicle_engine_target = {};
        return;
    }

    if (handlers({get_entity_speed})) {
        const auto speed = invoke<float>(get_entity_speed, vehicle);
        vehicle_speed_mps.store(std::isfinite(speed) && speed >= 0.0f ? speed :
            std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
    } else {
        vehicle_speed_mps.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
    }
    if (!(vehicle == vehicle_engine_target)) {
        vehicle_engine_target = vehicle;
        vehicle_engine_last_update = 0;
        vehicle_engine_current.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        vehicle_engine_maximum.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
    }
    if (!vehicle_engine_last_update || now - vehicle_engine_last_update >= 500) {
        vehicle_engine_last_update = now;
        float current{}, maximum{};
        if (vehicle_spawn::engine_condition(vehicle, current, maximum) && maximum > 0.0f) {
            vehicle_engine_current.store(current, std::memory_order_release);
            vehicle_engine_maximum.store(maximum, std::memory_order_release);
        } else {
            vehicle_engine_current.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
            vehicle_engine_maximum.store(std::numeric_limits<float>::quiet_NaN(), std::memory_order_release);
        }
    }
}
void finish_tracker_removal(Text result) {
    tracker_removal = {};
    tracker_is_pending.store(false, std::memory_order_release);
    game_features::report_status(result);
}
void tracker_tick(Ped ped, Entity vehicle) {
    if (!tracker_is_pending.load(std::memory_order_acquire)) return;
    const auto now = GetTickCount64();
    if (!(ped == tracker_removal.ped) || !(vehicle == tracker_removal.vehicle) ||
        !invoke<bool>(exists, vehicle)) {
        finish_tracker_removal(Text::TrackerCancelled);
        return;
    }
    std::uint32_t entity_id{};
    if (!vehicle_entity_id(vehicle, entity_id) || entity_id != tracker_removal.entity_id) {
        finish_tracker_removal(Text::TrackerCancelled);
        return;
    }
    if (now - tracker_removal.last_check < 100) return;
    tracker_removal.last_check = now;
    TrackerPart current{};
    const auto scan = scan_tracker(vehicle, current);
    if (scan == TrackerScan::Absent) {
        finish_tracker_removal(Text::TrackerRemoved);
        return;
    }
    if (scan == TrackerScan::NotRemovable) {
        finish_tracker_removal(Text::TrackerNotRemovable);
        return;
    }
    if (scan == TrackerScan::Failed) {
        if (now - tracker_removal.started >= 5000) finish_tracker_removal(Text::TrackerUnconfirmed);
        return;
    }
    if (current.id != tracker_removal.part) {
        finish_tracker_removal(Text::TrackerChanged);
        return;
    }
    if (now - tracker_removal.last_submit < 2000) return;
    if (tracker_removal.attempts >= 3) {
        finish_tracker_removal(Text::TrackerUnconfirmed);
        return;
    }
    tracker_removal.last_submit = now;
    ++tracker_removal.attempts;
    invoke<void>(mod_remove, vehicle, tracker_removal.part);
    gta6master_log::write("Tracker removal retry sent. attempt=" + std::to_string(tracker_removal.attempts));
}
void restore_nitro() {
    if (nitro.phase == Nitro::Phase::Idle || nitro.phase == Nitro::Phase::Restoring) return;
    if (!invoke<bool>(exists, nitro.vehicle) || nitro.original == nitro_part) { nitro = {}; return; }
    invoke<void>(mod_remove, nitro.vehicle, nitro_part);
    if (nitro.original) invoke<void>(mod_add, nitro.vehicle, nitro.original);
    nitro.phase = Nitro::Phase::Restoring;
    nitro.submitted = GetTickCount64();
    gta6master_log::write("Original nitro part restoration requested.");
}
void nitro_tick(Entity vehicle) {
    auto& wanted = desired[static_cast<std::size_t>(Toggle::Nitro)];
    const auto now = GetTickCount64();
    if (!wanted.load() || !(nitro.vehicle == vehicle)) restore_nitro();
    if (nitro.phase == Nitro::Phase::Restoring) {
        std::uint32_t actual{};
        if (!invoke<bool>(exists, nitro.vehicle) ||
            (now - nitro.submitted >= 100 && vehicle_part(nitro.vehicle, nitro_category, actual) && actual == nitro.original)) {
            nitro = {};
        } else if (now - nitro.submitted > 5000) {
            gta6master_log::write("Nitro part restoration could not be confirmed; no retry submitted.");
            game_features::report_status(Text::NitroFailed);
            wanted.store(false);
            nitro = {};
        }
        return;
    }
    if (!wanted.load() || !vehicle.IsValid() || !invoke<bool>(exists, vehicle)) return;
    if (nitro.phase == Nitro::Phase::Idle) {
        std::uint32_t original{};
        if (!vehicle_part(vehicle, nitro_category, original)) return;
        nitro = {vehicle, original, Nitro::Phase::Installing, now};
        if (original != nitro_part) {
            if (original) invoke<void>(mod_remove, vehicle, original);
            invoke<void>(mod_add, vehicle, nitro_part);
        }
        game_features::report_status(Text::NitroPending);
    }
    std::uint32_t actual{};
    if (vehicle_part(vehicle, nitro_category, actual) && actual == nitro_part) {
        if (nitro.phase == Nitro::Phase::Installing) {
            nitro.phase = Nitro::Phase::Active;
            game_features::report_status(Text::NitroApplied);
        }
        // Verified handler 0x04A907B0 -> worker 0x04AA0F10: current = capacity * ratio.
        invoke<void>(nitro_fill, vehicle, 1.0f);
    } else if (nitro.phase == Nitro::Phase::Active || now - nitro.submitted > 5000) {
        wanted.store(false);
        restore_nitro();
        game_features::report_status(Text::NitroFailed);
    }
}
void restore_one(Toggle feature) {
    auto& state = applied[static_cast<std::size_t>(feature)];
    if (!state.active) return;
    if (invoke<bool>(exists, state.entity)) {
        switch (feature) {
        case Toggle::Invisible:
            if (!set_visibility(state.entity, state.flag))
                gta6master_log::write("Entity visibility restoration could not be confirmed.");
            break;
        case Toggle::LongBreath: invoke<void>(breath, state.entity, state.number); break;
        case Toggle::NoRagdoll: {
            const auto result = restore_ragdoll(state.entity, state.state);
            if (result == RagdollRestoreResult::StateChanged)
                gta6master_log::write("Ragdoll state changed while NoRagdoll was active. Preserving the game's current state.");
            else if (result == RagdollRestoreResult::Failed)
                gta6master_log::write("Could not restore ragdoll state after readback retries.");
            break;
        }
        case Toggle::BulletproofTyres: invoke<void>(tyres, state.entity, state.flag); break;
        case Toggle::VehicleInvincible:
            invoke<void>(set_entity_invincible, state.entity, state.flag);
            vehicle_invincibility_last_check = 0;
            break;
        case Toggle::Noclip:
            invoke<void>(velocity, state.entity, Vector3{});
            invoke<void>(collision, state.entity, state.flag, true);
            invoke<void>(freeze, state.entity, state.state != 0);
            last_noclip = 0;
            break;
        default: break;
        }
    }
    state = {};
}
bool capture(Toggle feature, Entity entity, Applied& state) {
    state.entity = entity;
    switch (feature) {
    case Toggle::Invisible: {
        std::uint8_t visibility{};
        if (!read_visibility_state(entity, visibility)) return false;
        state.flag = (visibility & 0x01) != 0;
        break;
    }
    case Toggle::NoRagdoll: {
        return read_ragdoll_state(entity, state.state);
    }
    case Toggle::LongBreath: if (!breath_limit(entity, state.number)) return false; break;
    case Toggle::BulletproofTyres: {
        const auto comp = component(entity, 0x0515D910);
        std::uint32_t flags{};
        if (!read(comp ? comp + 0x10 : 0, flags)) return false;
        state.flag = !(flags & 0x20); // can burst
        break;
    }
    case Toggle::VehicleInvincible:
        state.flag = !invoke<bool>(get_entity_can_be_damaged, entity);
        break;
    case Toggle::AutoRepair:
        break;
    case Toggle::Noclip: {
        // _IS_ENTITY_FROZEN reads entity +0x36 bit 1 (worker 0x020842F0).
        // The optional interaction component does not describe this freeze state.
        state.flag = !invoke<bool>(collision_disabled, entity);
        state.state = invoke<bool>(is_frozen, entity) ? 1 : 0;
        break;
    }
    default: return false;
    }
    state.active = true;
    return true;
}
void finish_teleport(Text result) {
    if (result == Text::TeleportVerified) {
        if (teleport.undo) {
            last_teleport = {};
            has_teleport_undo.store(false, std::memory_order_release);
        } else if (teleport.origin_valid) {
            last_teleport = {teleport.ped, teleport.entity, teleport.origin, teleport.origin_heading, true};
            has_teleport_undo.store(true, std::memory_order_release);
        } else {
            last_teleport = {};
            has_teleport_undo.store(false, std::memory_order_release);
        }
    }
    invoke<void>(clear_focus);
    teleport = {};
    teleport_active.store(false);
    game_features::report_status(result);
}
bool finite(Vector3 value) { return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z); }
bool parse_model_key(std::string_view input, std::uint64_t& model) noexcept {
    if (input.starts_with("0x") || input.starts_with("0X")) input.remove_prefix(2);
    if (input.empty() || input.size() > 16) return false;
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), model, 16);
    return error == std::errc{} && end == input.data() + input.size() && model != 0;
}
void release_ped_spawn_model() noexcept {
    if (ped_spawn_work.model && find_handler(model_release))
        invoke<void>(model_release, static_cast<std::uint64_t>(ped_spawn_work.model));
    ped_spawn_work = {};
    ped_spawn_pending_state.store(false, std::memory_order_release);
}
void remove_tracked_peds() noexcept {
    std::vector<Ped> remaining;
    remaining.reserve(spawned_peds.size());
    std::size_t removed{};
    for (const auto ped : spawned_peds) {
        if (!invoke<bool>(exists, ped)) {
            ++removed;
            continue;
        }
        invoke<void>(delete_entity, ped);
        if (invoke<bool>(exists, ped)) remaining.push_back(ped);
        else ++removed;
    }
    spawned_peds = std::move(remaining);
    spawned_ped_count_state.store(spawned_peds.size(), std::memory_order_release);
    gta6master_log::write("Cleanup of tool-spawned Peds. removed=" + std::to_string(removed) +
        ", still present=" + std::to_string(spawned_peds.size()));
}
void ped_spawn_tick() {
    if (!ped_spawn_work.active) return;
    const auto now = GetTickCount64();
    if (!(invoke<Ped>(player, 0) == ped_spawn_work.player) || !invoke<bool>(exists, ped_spawn_work.player)) {
        release_ped_spawn_model();
        game_features::report_status(Text::PedSpawnPlayerChanged);
        return;
    }
    if (now - ped_spawn_work.started > 20000) {
        release_ped_spawn_model();
        game_features::report_status(Text::PedSpawnLoadTimeout);
        return;
    }
    if (now < ped_spawn_work.next_poll) return;
    ped_spawn_work.next_poll = now + 100;
    if (!invoke<bool>(model_loaded, static_cast<std::uint64_t>(ped_spawn_work.model))) return;

    const auto model = ped_spawn_work.model;
    const auto ped = invoke<Ped>(create_ped, static_cast<std::uint64_t>(model),
        ped_spawn_work.position, ped_spawn_work.heading);
    release_ped_spawn_model();
    if (!ped.IsValid() || !invoke<bool>(exists, ped)) {
        game_features::report_status(Text::PedSpawnUnconfirmed);
        gta6master_log::write("CREATE_PED returned no existing entity. model=" + std::to_string(model));
        return;
    }
    if (!invoke<bool>(is_entity_a_ped, ped)) {
        invoke<void>(delete_entity, ped);
        gta6master_log::write("CREATE_PED returned an entity that failed the Ped-type check. model=" +
            std::to_string(model) + ", deleted=" +
            (invoke<bool>(exists, ped) ? "not confirmed" : "yes"));
        game_features::report_status(Text::PedSpawnUnconfirmed);
        return;
    }
    spawned_peds.push_back(ped);
    spawned_ped_count_state.store(spawned_peds.size(), std::memory_order_release);
    gta6master_log::write("Created and tracked Ped. model=" + std::to_string(model) +
        ", guid_low=" + std::to_string(ped.Low) + ", guid_high=" + std::to_string(ped.High));
    game_features::report_status(Text::PedSpawnCreated);
}
void teleport_tick() {
    if (!teleport_active.load()) return;
    const auto ped = invoke<Ped>(player, 0);
    const auto vehicle = ped.IsValid() ? invoke<Entity>(current_vehicle, ped, false) : Entity{};
    const auto target = vehicle.IsValid() ? vehicle : ped;
    if (!(ped == teleport.ped) || !(target == teleport.entity) || !invoke<bool>(exists, target)) {
        finish_teleport(Text::TeleportCancelled); return;
    }
    const auto now = GetTickCount64();
    if (now - teleport.started > 12000) { finish_teleport(Text::TeleportTimedOut); return; }
    if (teleport.moved) {
        if (now - teleport.placed < 100) return;
        const auto after = invoke<Vector3>(coordinates, target, true);
        finish_teleport(finite(after) && std::hypot(after.x - teleport.target.x, after.y - teleport.target.y,
            after.z - teleport.target.z) < 5.0f ? Text::TeleportVerified : Text::TeleportCheckLogs);
        return;
    }
    invoke<void>(collision_request, teleport.target);
    if (teleport.ground) {
        float z{};
        Vector3 normal{};
        auto probe = teleport.target;
        probe.z = std::max(probe.z, 1000.0f);
        if (!invoke<bool>(ground_query, probe, &z, &normal) || !std::isfinite(z)) return;
        teleport.target.z = z + (target == ped ? 0.5f : 1.0f);
    }
    if (!invoke<bool>(collision_ready, teleport.target)) { teleport.ready_samples = 0; return; }
    if (++teleport.ready_samples < 3 || now - teleport.started < 200) return;
    invoke<void>(move, target, teleport.target, teleport.heading, false, std::int32_t{0}, 0.0f);
    teleport.moved = true;
    teleport.placed = now;
}
void noclip_tick(Entity entity) {
    const auto now = GetTickCount64();
    const float elapsed = last_noclip ? std::min((now - last_noclip) / 1000.0f, 0.05f) : 0.0f;
    last_noclip = now;
    invoke<void>(freeze, entity, true);
    invoke<void>(collision, entity, false, true);
    invoke<void>(velocity, entity, Vector3{});
    const auto window = GetForegroundWindow();
    DWORD pid{};
    GetWindowThreadProcessId(window, &pid);
    const auto menu = menu_window.load();
    if (pid != GetCurrentProcessId() || (menu && IsWindowVisible(menu)) || teleport_active.load()) return;
    const auto key = [](int value) { return (GetAsyncKeyState(value) & 0x8000) ? 1.0f : 0.0f; };
    float forward = key('W') - key('S'), side = key('D') - key('A'), up = key(VK_SPACE) - key(VK_CONTROL);
    const float length = std::hypot(forward, side, up);
    if (length <= 0) return;
    const auto rotation = invoke<Vector3>(camera_rotation, 2);
    auto position = invoke<Vector3>(coordinates, entity, true);
    if (!finite(rotation) || !finite(position)) return;
    // Scarlett's camera worker 0x03CE1FF0 returns Euler angles in radians.
    const float yaw = rotation.z, pitch = rotation.x;
    const float step = noclip_speed.load() * elapsed * (key(VK_SHIFT) ? 3.0f : 1.0f) / length;
    position.x += (-std::sin(yaw) * std::cos(pitch) * forward + std::cos(yaw) * side) * step;
    position.y += ( std::cos(yaw) * std::cos(pitch) * forward + std::sin(yaw) * side) * step;
    position.z += (std::sin(pitch) * forward + up) * step;
    invoke<void>(move, entity, position, invoke<float>(heading_get, entity), false, 0, 0.0f);
}
} // namespace

bool available(Toggle feature) noexcept {
    if (!handlers({player, exists})) return false;
    switch (feature) {
    case Toggle::NoRagdoll: return handlers({ragdoll}) && ragdoll_routes_match();
    case Toggle::Invisible: return handlers({set_entity_visible}) && visibility_component_resolver_matches();
    case Toggle::LongBreath: return handlers({breath}) && executable(0x05049640) && executable(0x00A78F00);
    case Toggle::InfiniteBreath: return handlers({refill_breath, exists}) &&
        executable(0x007BA630) && breath_component_resolver_matches();
    case Toggle::NoGrab: return handlers({set_ped_guard_flags, clear_ped_guard_flags, exists}) &&
        executable(0x007BA630) && guard_flag_table_matches();
    case Toggle::BulletproofTyres: return handlers({current_vehicle, tyres}) && executable(0x0515D910);
    case Toggle::BulletProof:
    case Toggle::FireProof:
    case Toggle::ExplosionProof:
    case Toggle::MeleeProof:
        return handlers({set_entity_proofs, exists}) && executable(0x007BA630) && executable(0x0157B710);
    case Toggle::VehicleInvincible:
        return handlers({current_vehicle, set_entity_invincible, get_entity_can_be_damaged});
    case Toggle::AutoRepair:
        return handlers({current_vehicle, set_vehicle_fixed, tracker_burst_check, tracker_tyre_fix});
    case Toggle::Noclip: return handlers({current_vehicle, freeze, is_frozen, collision, collision_disabled,
        velocity, coordinates, move, heading_get, camera_rotation});
    case Toggle::Nitro: return handlers({current_vehicle, mod_add, mod_remove, nitro_fill}) &&
        executable(0x007BA630) && executable(0x04E681D0) && executable(0x01244DC0);
    default: return false;
    }
}
bool enabled(Toggle feature) noexcept {
    const auto index = static_cast<std::size_t>(feature);
    return index < count && desired[index].load();
}
bool set_enabled(Toggle feature, bool value) {
    if (!available(feature)) return false;
    auto action = [feature, value] {
        const auto index = static_cast<std::size_t>(feature);
        desired[index].store(value);
        if (feature == Toggle::InfiniteBreath && !value) infinite_breath_state = {};
        if (feature == Toggle::NoGrab && !value) restore_no_grab();
        if (!value) restore_one(feature);
        tick();
        if (feature == Toggle::Nitro) return value ? (!desired[index].load() ? Text::NitroFailed :
            nitro.phase == Nitro::Phase::Active ? Text::NitroApplied : Text::NitroPending) : Text::VehicleActionSent;
        if (feature == Toggle::Noclip && value)
            return applied[index].active ? Text::NoclipEnabled : Text::NoclipWaiting;
        if (feature == Toggle::InfiniteBreath && value)
            return infinite_breath_state.confirmed ? Text::InfiniteBreathActive : Text::InfiniteBreathWaiting;
        if (feature == Toggle::NoGrab && value)
            return no_grab_state.active ? Text::NoGrabActive : Text::NoGrabWaiting;
        if (proof_toggle(feature) && value)
            return proof_state.active ? Text::ModifiersApplied : Text::ModifierWaiting;
        return !value || applied[index].active ? Text::ModifiersApplied :
            ((feature == Toggle::BulletproofTyres || feature == Toggle::VehicleInvincible) ?
                Text::VehicleRequired : Text::ModifierWaiting);
    };
    // Turning off a temporary modifier must remain possible during a teleport/cash operation.
    if (!value) return queue([action] { game_features::report_status(action()); });
    return game_features::queue_action(Text::ActionQueued, std::move(action));
}
bool armour_available() noexcept { return handlers({player, armour_max, armour_set}); }
bool refill_armour() {
    if (!armour_available()) return false;
    return game_features::queue_action(Text::ActionQueued, [] {
        const auto ped = invoke<Ped>(player, 0);
        if (!ped.IsValid()) return Text::LocalPlayerNotReady;
        int parts{};
        for (int part = 0; part < 6; ++part) {
            const auto maximum = invoke<float>(armour_max, ped, part);
            if (!std::isfinite(maximum) || maximum <= 0) continue;
            invoke<void>(armour_set, ped, maximum, part);
            ++parts;
        }
        gta6master_log::write("Armour refill requested for " + std::to_string(parts) + " body parts.");
        return parts ? Text::ArmourSent : Text::ArmourUnavailable;
    });
}
bool fuel_available() noexcept { return handlers({player, current_vehicle, fuel_set}); }
bool refill_fuel() {
    if (!fuel_available()) return false;
    return game_features::queue_action(Text::ActionQueued, [] {
        const auto ped = invoke<Ped>(player, 0);
        if (!ped.IsValid()) return Text::LocalPlayerNotReady;
        const auto vehicle = invoke<Entity>(current_vehicle, ped, false);
        if (!vehicle.IsValid()) return Text::VehicleRequired;
        invoke<void>(fuel_set, vehicle, 1.0f);
        return Text::VehicleActionSent;
    });
}
bool tracker_available() noexcept {
    return handlers({player, current_vehicle, exists, mod_remove}) &&
        executable(0x007BA630) && executable(0x04E681D0);
}
bool tracker_pending() noexcept { return tracker_is_pending.load(std::memory_order_acquire); }
bool remove_vehicle_tracker() {
    if (!tracker_available() || tracker_pending()) return false;
    return game_features::queue_action(Text::TrackerQueued, [] {
        if (tracker_is_pending.load(std::memory_order_acquire)) return Text::TrackerBusy;
        const auto ped = invoke<Ped>(player, std::int32_t{0});
        if (!ped.IsValid() || !invoke<bool>(exists, ped)) return Text::LocalPlayerNotReady;
        const auto vehicle = invoke<Entity>(current_vehicle, ped, false);
        if (!vehicle.IsValid() || !invoke<bool>(exists, vehicle)) return Text::VehicleRequired;
        TrackerPart part{};
        const auto scan = scan_tracker(vehicle, part);
        if (scan == TrackerScan::Absent) return Text::TrackerNotPresent;
        if (scan == TrackerScan::NotRemovable) return Text::TrackerNotRemovable;
        if (scan != TrackerScan::Found) return Text::TrackerUnconfirmed;
        std::uint32_t id{};
        if (!vehicle_entity_id(vehicle, id)) return Text::TrackerUnconfirmed;
        const auto now = GetTickCount64();
        tracker_removal = {ped, vehicle, id, part.id, 1, now, now, now};
        invoke<void>(mod_remove, vehicle, part.id);
        tracker_is_pending.store(true, std::memory_order_release);
        gta6master_log::write("Tracker removal submitted. part=" + std::to_string(part.id) +
            ", vehicle id=" + std::to_string(id));
        return Text::TrackerPending;
    });
}
bool ped_spawn_available() noexcept {
    return handlers({player, exists, coordinates, heading_get, model_is_ped, model_request,
        model_loaded, model_release, create_ped, delete_entity, is_entity_a_ped});
}
bool ped_spawn_pending() noexcept {
    return ped_spawn_pending_state.load(std::memory_order_acquire);
}
std::size_t spawned_ped_count() noexcept {
    return spawned_ped_count_state.load(std::memory_order_acquire);
}
bool spawn_ped(std::string_view model_key_hex) {
    std::uint64_t model{};
    if (!parse_model_key(model_key_hex, model)) {
        game_features::report_status(Text::PedSpawnInvalidModelKey);
        return false;
    }
    if (!ped_spawn_available() || ped_spawn_pending()) return false;
    return game_features::queue_action(Text::ActionQueued, [model] {
        if (ped_spawn_pending_state.load(std::memory_order_acquire) || ped_spawn_work.active)
            return Text::PedSpawnBusy;
        spawned_peds.erase(std::remove_if(spawned_peds.begin(), spawned_peds.end(),
            [](Ped ped) { return !invoke<bool>(exists, ped); }), spawned_peds.end());
        spawned_ped_count_state.store(spawned_peds.size(), std::memory_order_release);
        if (spawned_peds.size() >= max_spawned_peds) return Text::PedSpawnLimitReached;
        const auto ped = invoke<Ped>(player, 0);
        if (!ped.IsValid() || !invoke<bool>(exists, ped)) return Text::LocalPlayerNotReady;
        if (!invoke<bool>(model_is_ped, model)) return Text::PedSpawnInvalidModel;
        const auto position = invoke<Vector3>(coordinates, ped, true);
        const auto angle = invoke<float>(heading_get, ped);
        if (!finite(position) || !std::isfinite(angle)) return Text::ActionFailed;
        const float radians = angle * 0.01745329251994329577f;
        ped_spawn_work = {ped, model,
            {position.x - std::sin(radians) * 2.5f,
             position.y + std::cos(radians) * 2.5f, position.z},
            angle, GetTickCount64(), 0, true};
        ped_spawn_pending_state.store(true, std::memory_order_release);
        invoke<void>(model_request, model);
        gta6master_log::write("Requested Ped model key=" + std::to_string(model));
        return Text::PedSpawnLoading;
    });
}
bool delete_spawned_peds() {
    if (!ped_spawn_available()) return false;
    return game_features::queue_action(Text::ActionQueued, [] {
        const bool cancelled_pending_spawn = ped_spawn_work.active;
        if (cancelled_pending_spawn) release_ped_spawn_model();
        if (spawned_peds.empty())
            return cancelled_pending_spawn ? Text::PedSpawnCancelled : Text::PedSpawnNothingToDelete;
        remove_tracked_peds();
        return spawned_peds.empty() ? Text::PedSpawnCleanupDone : Text::PedSpawnCleanupUnconfirmed;
    });
}
std::optional<float> current_vehicle_speed_kmh() noexcept {
    const auto speed_mps = vehicle_speed_mps.load(std::memory_order_acquire);
    if (!std::isfinite(speed_mps) || speed_mps < 0.0f) return std::nullopt;
    return speed_mps * 3.6f;
}
std::optional<VehicleEngineCondition> current_vehicle_engine_condition() noexcept {
    const auto current = vehicle_engine_current.load(std::memory_order_acquire);
    const auto maximum = vehicle_engine_maximum.load(std::memory_order_acquire);
    if (!std::isfinite(current) || !std::isfinite(maximum) || maximum <= 0.0f || current < 0.0f)
        return std::nullopt;
    return VehicleEngineCondition{current, maximum};
}
void set_menu_window(void* window) noexcept { menu_window.store(static_cast<HWND>(window)); }
void set_noclip_speed(float speed) noexcept {
    if (std::isfinite(speed)) noclip_speed.store(std::clamp(speed, 1.0f, 100.0f));
}
void tick() {
    if (stopping) return;
    ped_spawn_tick();
    teleport_tick();
    const auto menu = menu_window.load(std::memory_order_acquire);
    const bool menu_visible = menu && IsWindowVisible(menu);
    Ped ped{};
    Entity vehicle{};
    if (menu_visible) {
        ped = invoke<Ped>(player, 0);
        vehicle = ped.IsValid() ? invoke<Entity>(current_vehicle, ped, false) : Entity{};
    }
    vehicle_speed_tick(vehicle);

    bool needed = false;
    for (std::size_t i = 0; i < count; ++i) needed |= desired[i].load() || applied[i].active;
    needed |= proof_state.active;
    needed |= nitro.phase != Nitro::Phase::Idle;
    needed |= tracker_is_pending.load(std::memory_order_acquire);
    if (!needed) return;
    if (!ped.IsValid()) ped = invoke<Ped>(player, 0);
    if (ped.IsValid() && !vehicle.IsValid()) vehicle = invoke<Entity>(current_vehicle, ped, false);
    tracker_tick(ped, vehicle);
    auto_repair_tick(vehicle);
    nitro_tick(vehicle);
    infinite_breath_tick(ped);
    no_grab_tick(ped);
    proof_tick(ped);
    for (std::size_t i = 0; i < count; ++i) {
        const auto feature = static_cast<Toggle>(i);
        if (feature == Toggle::Nitro || feature == Toggle::InfiniteBreath || feature == Toggle::NoGrab ||
            proof_toggle(feature)) continue;
        const auto target = (feature == Toggle::BulletproofTyres || feature == Toggle::VehicleInvincible) ? vehicle :
            (feature == Toggle::Noclip && vehicle.IsValid() ? vehicle : ped);
        auto& state = applied[i];
        if (!desired[i].load() || !(state.entity == target)) restore_one(feature);
        if (!desired[i].load() || !target.IsValid() || !invoke<bool>(exists, target)) continue;
        if (!state.active) {
            if (!capture(feature, target, state)) continue;
            if (feature == Toggle::Noclip) game_features::report_status(Text::NoclipEnabled);
        }
        switch (feature) {
        case Toggle::NoRagdoll: {
            invoke<void>(ragdoll, target, false);
            int actual{};
            if (read_ragdoll_state(target, actual) && actual == 0) {
                state.failures = 0;
            } else {
                ++state.failures;
                gta6master_log::write("No-ragdoll state readback did not confirm zero. failures=" +
                    std::to_string(state.failures));
                if (state.failures >= 3) {
                    desired[i].store(false);
                    const auto restore = restore_ragdoll(state.entity, state.state);
                    if (restore == RagdollRestoreResult::Failed)
                        gta6master_log::write("No-ragdoll original state could not be restored after failed readback.");
                    else if (restore == RagdollRestoreResult::StateChanged)
                        gta6master_log::write("No-ragdoll failure cleanup preserved the game's changed ragdoll state.");
                    state = {};
                    game_features::report_status(Text::RagdollUnconfirmed);
                }
            }
            break;
        }
        case Toggle::Invisible:
            if (!set_visibility(target, false))
                gta6master_log::write("Entity invisibility could not be confirmed after Native call.");
            break;
        case Toggle::LongBreath: invoke<void>(breath, target, 100000.0f); break;
        case Toggle::BulletproofTyres: invoke<void>(tyres, target, false); break;
        case Toggle::VehicleInvincible: {
            const auto now = GetTickCount64();
            if (!vehicle_invincibility_last_check || now - vehicle_invincibility_last_check >= 1000) {
                if (invoke<bool>(get_entity_can_be_damaged, target))
                    invoke<void>(set_entity_invincible, target, true);
                vehicle_invincibility_last_check = now;
            }
            break;
        }
        case Toggle::AutoRepair: break;
        case Toggle::Noclip: noclip_tick(target); break;
        default: break;
        }
    }
}
void restore() {
    if (ped_spawn_work.active) release_ped_spawn_model();
    if (!spawned_peds.empty() && handlers({exists, delete_entity})) remove_tracked_peds();
    restore_nitro(); // Requests are game-owned; they can finish after this DLL unloads.
    if (teleport_active.load()) finish_teleport(Text::TeleportCancelled);
    for (std::size_t i = 0; i < count; ++i) {
        desired[i].store(false);
        restore_one(static_cast<Toggle>(i));
    }
    infinite_breath_state = {};
    restore_no_grab();
    release_proofs();
    stopping = true;
}
bool teleport_available() noexcept {
    return handlers({player, exists, current_vehicle, coordinates, move, focus, clear_focus,
        collision_request, collision_ready, ground_query});
}
bool teleport_busy() noexcept { return teleport_active.load(); }
bool teleport_undo_available() noexcept { return has_teleport_undo.load(std::memory_order_acquire); }
bool undo_teleport(Ped ped, Entity entity) {
    if (!last_teleport.available || teleport_active.load() || !(ped == last_teleport.ped) ||
        !(entity == last_teleport.entity) || !invoke<bool>(exists, entity)) return false;
    const auto destination = last_teleport;
    auto result = Teleport{};
    result.ped = ped;
    result.entity = entity;
    result.target = destination.position;
    result.heading = destination.heading;
    result.ground = false;
    result.undo = true;
    result.started = GetTickCount64();
    teleport = result;
    invoke<void>(focus, result.target, Vector3{});
    invoke<void>(collision_request, result.target);
    teleport_active.store(true);
    game_features::report_status(Text::TeleportLoading);
    return true;
}
Text begin_teleport(Ped ped, Entity entity, Vector3 position, float heading, bool ground) {
    if (teleport_active.load()) return Text::TeleportBusy;
    if (!teleport_available() || !ped.IsValid() || !entity.IsValid() || !finite(position) || !std::isfinite(heading))
        return Text::ActionFailed;
    teleport = {};
    teleport.ped = ped;
    teleport.entity = entity;
    teleport.target = position;
    teleport.heading = heading;
    teleport.ground = ground;
    teleport.started = GetTickCount64();
    teleport.origin = invoke<Vector3>(coordinates, entity, true);
    teleport.origin_heading = invoke<float>(heading_get, entity);
    teleport.origin_valid = finite(teleport.origin) && std::isfinite(teleport.origin_heading);
    invoke<void>(focus, position, Vector3{});
    invoke<void>(collision_request, position);
    teleport_active.store(true);
    return Text::TeleportLoading;
}
bool cancel_teleport() {
    if (!ready() || !teleport_active.load()) return false;
    return queue([] { if (teleport_active.load()) finish_teleport(Text::TeleportCancelled); });
}
} // namespace trainer_features
