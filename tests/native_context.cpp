#include "native_invoker.hpp"

#include <cstdint>

int main() {
    native_invoker::CallContext context;
    if (!context.valid() || context.argument_count() != 0 ||
        context.result<std::uint64_t>() != 0) return 1;

    const native_invoker::scrGuid entity{0x1122334455667788ULL, 0x99AABBCCDDEEFF00ULL};
    context.push(entity);
    if (!context.valid() || context.argument_count() != 2 ||
        context.argument_data()[0] != entity.Low ||
        context.argument_data()[1] != entity.High) return 2;

    context.reset();
    for (std::uint64_t i = 0; i < native_invoker::CallContext::max_argument_slots; ++i)
        context.push(i + 1);
    if (!context.valid() || context.argument_count() != 32 ||
        context.argument_data()[31] != 32) return 3;

    context.push(std::uint64_t{33});
    if (context.valid() || context.argument_count() != 32) return 4;
    context.push(std::uint64_t{34});
    if (context.valid() || context.argument_count() != 32) return 5;

    context.reset();
    if (!context.valid() || context.argument_count() != 0) return 6;
    for (int i = 0; i < 31; ++i) context.push(static_cast<std::uint64_t>(i));
    context.push(entity);
    if (context.valid() || context.argument_count() != 31) return 7;

    return 0;
}
