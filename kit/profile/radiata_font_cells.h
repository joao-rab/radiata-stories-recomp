#pragma once

// XXH3 of the 32x32 indices of each glyph, in the order of the dialogue sheet (16 a row).
#include <cstdint>

constexpr uint32_t kFontRows = 9;
constexpr uint64_t kBalloonHash = 0xe49ceb6a236c46e8ull; // 320x64 at 0,192
constexpr uint64_t kFontCells[] = {
    0xb68af097d742575cull, 0xf9ff37dad4e8cdddull, 0x9d954bc37f7050dfull, 0xf7781f15e1705944ull,
    0xee0a0aef0ad2daf0ull, 0x73ddf640fe4d7e76ull, 0x34a53502db33f280ull, 0x4185b18d54f89a08ull,
    0x0ff32c3e173f3da8ull, 0x27d05bced067b515ull, 0xf6850bbf00bdd492ull, 0x71ce538c49433982ull,
    0x826af8899430e52bull, 0x549800684708989eull, 0xc8833b86508d7ed2ull, 0xfc28a9aee677c5bfull,
    0x39d14dbfac11c2b5ull, 0x01d5b857899cb8b2ull, 0xaf2d3c93bc92d477ull, 0xd6887d1ace4d53fdull,
    0xe2c4699b341d8616ull, 0x58cf7fa46fc234ebull, 0xbba2a55ad9811c37ull, 0x04afa0a976fae87cull,
    0x495f6faef8e97c08ull, 0x9188936b80623637ull, 0x83057a53e1a9daf6ull, 0x891d8f699d34cd01ull,
    0x6b48432ab2ebe2beull, 0x2a2d6a3c433293cfull, 0x2fb44a8750689371ull, 0xd3c62f14c9f2ff66ull,
    0xf0300dd0fe74e81dull, 0x43f4b953c42af29bull, 0xf34fea5babe59e14ull, 0x18d7be9100e4bbe7ull,
    0xfb4981592f31ff5full, 0x4cbab12fd096dd4eull, 0x49e74102e1277a68ull, 0x57b51c47bfca5df2ull,
    0xf4279bca89562e70ull, 0x4b53c3a92de07713ull, 0x866d3eb0618439beull, 0x59c8b8d59ee42d8full,
    0x05b573deb6731577ull, 0xb48bf6b0ba4864caull, 0x4fca37dbc10813a1ull, 0x613f41ca31f50578ull,
    0x1e7c71cf559f35b8ull, 0x5c69c867c3401a72ull, 0x247fac339086af8cull, 0xf110a3c721ed8752ull,
    0x1c834799ceb7675aull, 0x19f33b26ea46054cull, 0x4f7c940b3706fa25ull, 0xf686a6acbf5f9367ull,
    0x1ca1131d3bc1cd83ull, 0x89b64b8610e9ad05ull, 0x7ce7f1d436791c7dull, 0x3207801e47cdd851ull,
    0x283cfdc646f42b32ull, 0x27713787355f35a1ull, 0xe6eb55c67bca948aull, 0x86400eece3394c99ull,
    0x144404344a185bcfull, 0x48558d4fafcd1187ull, 0x1c41dcc966dd24aaull, 0x5178e3b13a53980dull,
    0x2b9713f7b80ca3c8ull, 0xcc1b93011524bc67ull, 0x036f27bb7c0df900ull, 0xc867f88542449011ull,
    0x5b5fe5adb7a33cb2ull, 0x09b307124476f41eull, 0x58dbf16296b9e831ull, 0x6ba72e5e0450390aull,
    0x3f3fe4a514b108cdull, 0x0a96c7c4c571119full, 0x563c358e09be48bbull, 0x85c5cbdeb45d6ba2ull,
    0x55e4f28f1953afcbull, 0xd048a6d10e8a2826ull, 0x17881c81f894ea95ull, 0x0997c8a71a06e373ull,
    0x48d9889ca80e09e5ull, 0xe8fb57d28e496a3cull, 0xfbc8d59a18198e61ull, 0x5d57188307c3f272ull,
    0x3919f114d374814cull, 0x12b00200a68e8ab3ull, 0xa8c51bc48dd3e32aull, 0x9dcb05148329bcc0ull,
    0xcb075570ef587406ull, 0x93c04451b27f5a9eull, 0x781e848a3b5c6d65ull, 0x5389d17aff487330ull,
    0xf8d83d5cfa3eefd2ull, 0x5b9d0c9cfba637f7ull, 0x972d69b45e9c041eull, 0x2097d5708dd04a6eull,
    0xdc6219f4e796580full, 0xa59f786e8f81463aull, 0x900894fcc5c93002ull, 0x8e54fabc110832e9ull,
    0xb4369fdf0d4ed1fbull, 0x018a2a18af488b0full, 0xc398517d2c782e4eull, 0xdb681059600ba81eull,
    0x7c3e1e83aedfbf64ull, 0x3365ed979a9b855aull, 0x63c9e618ae04e6e7ull, 0xe986a7d704c3e6b3ull,
    0x154f1a56ea4b39abull, 0xe0032f3cad436fb8ull, 0x2f02431512ae3f1cull, 0x30475040a652a8bdull,
    0x4efbcebe8651aedcull, 0x5d14bcb3139c451eull, 0xcef0dc3b3c185fc0ull, 0xbdf6a8c5956fafe3ull,
    0x8dfc9e5439e3b83bull, 0x95ec853114b46274ull, 0xe747bced31563c43ull, 0x9adda170d4a566b6ull,
    0x8b4e8b048da9169dull, 0x2d928253b12a9bbcull, 0xe4b4c89aa8027b45ull, 0xa7c03fcc2711b6a6ull,
    0x93fdc1af67f622adull, 0x18a07c4e790d8f6dull, 0x7b19f2d4681e83e3ull, 0xafa045ddf5fc4e12ull,
    0xa924d0f14528e839ull, 0xf21d6a160beb5e04ull, 0x2472c25cbf6447d2ull, 0xc69e88658c2cce7full,
};
