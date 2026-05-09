#pragma once

#include <cstdint>

namespace cmp_encoding {

constexpr std::uint32_t kFcmpFalse = 0;
constexpr std::uint32_t kFcmpOeq = 1;
constexpr std::uint32_t kFcmpOgt = 2;
constexpr std::uint32_t kFcmpOge = 3;
constexpr std::uint32_t kFcmpOlt = 4;
constexpr std::uint32_t kFcmpOle = 5;
constexpr std::uint32_t kFcmpOne = 6;
constexpr std::uint32_t kFcmpOrd = 7;
constexpr std::uint32_t kFcmpUno = 8;
constexpr std::uint32_t kFcmpUeq = 9;
constexpr std::uint32_t kFcmpUgt = 10;
constexpr std::uint32_t kFcmpUge = 11;
constexpr std::uint32_t kFcmpUlt = 12;
constexpr std::uint32_t kFcmpUle = 13;
constexpr std::uint32_t kFcmpUne = 14;
constexpr std::uint32_t kFcmpTrue = 15;

constexpr std::uint32_t kIcmpEq = 32;
constexpr std::uint32_t kIcmpNe = 33;
constexpr std::uint32_t kIcmpUgt = 34;
constexpr std::uint32_t kIcmpUge = 35;
constexpr std::uint32_t kIcmpUlt = 36;
constexpr std::uint32_t kIcmpUle = 37;
constexpr std::uint32_t kIcmpSgt = 38;
constexpr std::uint32_t kIcmpSge = 39;
constexpr std::uint32_t kIcmpSlt = 40;
constexpr std::uint32_t kIcmpSle = 41;

inline bool is_unsigned_icmp(std::uint32_t cmp_id) {
    return cmp_id == kIcmpUgt || cmp_id == kIcmpUge ||
           cmp_id == kIcmpUlt || cmp_id == kIcmpUle;
}

}  // namespace cmp_encoding
