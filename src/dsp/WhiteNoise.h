#pragma once

#include <cstdint>

namespace cz101
{
/** White noise for the CZ "noise" switch. */
class WhiteNoise
{
public:
    float next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) ((int32_t) state) * (1.0f / 2147483648.0f);
    }

private:
    uint32_t state = 0x12345678u;
};

} // namespace cz101
