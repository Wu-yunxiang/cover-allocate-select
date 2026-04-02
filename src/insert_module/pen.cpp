#include <cmath>
#include <unordered_set>
#include <unordered_map>
#include <vector>

#include "config.h"

// LLVM CmpInst Predicates
enum Predicate {
  ICMP_EQ = 32, ICMP_NE = 33, ICMP_UGT = 34, ICMP_UGE = 35, ICMP_ULT = 36, ICMP_ULE = 37,
  ICMP_SGT = 38, ICMP_SGE = 39, ICMP_SLT = 40, ICMP_SLE = 41,
  FCMP_FALSE = 0, FCMP_OEQ = 1, FCMP_OGT = 2, FCMP_OGE = 3, FCMP_OLT = 4, FCMP_OLE = 5,
  FCMP_ONE = 6, FCMP_ORD = 7, FCMP_UNO = 8, FCMP_UEQ = 9, FCMP_UGT = 10, FCMP_UGE = 11,
  FCMP_ULT = 12, FCMP_ULE = 13, FCMP_UNE = 14, FCMP_TRUE = 15
};

static inline bool getTruth(double LHS, double RHS, int cmpId) {
    bool isNan = std::isnan(LHS) || std::isnan(RHS);
    switch (cmpId) {
        case FCMP_FALSE: return false;
        case FCMP_TRUE:  return true;
        case ICMP_EQ: return LHS == RHS;
        case FCMP_OEQ: return !isNan && (LHS == RHS);
        case FCMP_UEQ: return isNan || (LHS == RHS);
        case ICMP_NE: return LHS != RHS;
        case FCMP_ONE: return !isNan && (LHS != RHS);
        case FCMP_UNE: return isNan || (LHS != RHS);
        case ICMP_SGT: case ICMP_UGT: return LHS > RHS;
        case FCMP_OGT: return !isNan && (LHS > RHS);
        case FCMP_UGT: return isNan || (LHS > RHS);
        case ICMP_SGE: case ICMP_UGE: return LHS >= RHS;
        case FCMP_OGE: return !isNan && (LHS >= RHS);
        case FCMP_UGE: return isNan || (LHS >= RHS);
        case ICMP_SLT: case ICMP_ULT: return LHS < RHS;
        case FCMP_OLT: return !isNan && (LHS < RHS);
        case FCMP_ULT: return isNan || (LHS < RHS);
        case ICMP_SLE: case ICMP_ULE: return LHS <= RHS;
        case FCMP_OLE: return !isNan && (LHS <= RHS);
        case FCMP_ULE: return isNan || (LHS <= RHS);
        case FCMP_ORD: return !isNan;
        case FCMP_UNO: return isNan;
        default: return false;
    }
}

static inline double calculate_distance(double LHS, double RHS, int cmpId, bool currentTruth, bool targetTruth) {
    // 情况 1: 不满足目标条件 -> 返回正值（距离/惩罚）
    if (currentTruth != targetTruth) {
        bool isNan = std::isnan(LHS) || std::isnan(RHS);
        bool isInf = std::isinf(LHS) || std::isinf(RHS);

        // 处理 NaN/Inf 的惩罚
        if ((isNan || isInf) && (cmpId != FCMP_ORD && cmpId != FCMP_UNO)) {
            return CANNOT_CMP_PENALTY;
        }

        switch (cmpId) {
            case FCMP_FALSE: return targetTruth ? CANNOT_CMP_PENALTY : 0.0;
            case FCMP_TRUE:  return targetTruth ? 0.0 : CANNOT_CMP_PENALTY;

            case ICMP_EQ: case FCMP_OEQ: case FCMP_UEQ:
                // 当前为 !=, 目标为 == -> 距离 abs; 当前为 ==, 目标为 != -> 距离 EPS
                return targetTruth ? std::abs(LHS - RHS) : EPS;
            
            case ICMP_NE: case FCMP_ONE: case FCMP_UNE:
                // 当前为 ==, 目标为 != -> 距离 EPS; 当前为 !=, 目标为 == -> 距离 abs
                return targetTruth ? EPS : std::abs(LHS - RHS);

            case ICMP_SGT: case ICMP_UGT: case FCMP_OGT: case FCMP_UGT:
                // 目标 > (T): 距离 RHS-LHS+EPS; 目标 <= (F): 距离 LHS-RHS
                return targetTruth ? (RHS - LHS + EPS) : (LHS - RHS);

            case ICMP_SGE: case ICMP_UGE: case FCMP_OGE: case FCMP_UGE:
                // 目标 >= (T): 距离 RHS-LHS; 目标 < (F): 距离 LHS-RHS+EPS
                return targetTruth ? (RHS - LHS) : (LHS - RHS + EPS);

            case ICMP_SLT: case ICMP_ULT: case FCMP_OLT: case FCMP_ULT:
                // 目标 < (T): 距离 LHS-RHS+EPS; 目标 >= (F): 距离 RHS-LHS
                return targetTruth ? (LHS - RHS + EPS) : (RHS - LHS);

            case ICMP_SLE: case ICMP_ULE: case FCMP_OLE: case FCMP_ULE:
                // 目标 <= (T): 距离 LHS-RHS; 目标 > (F): 距离 RHS-LHS+EPS
                return targetTruth ? (LHS - RHS) : (RHS - LHS + EPS);

            case FCMP_ORD: case FCMP_UNO:
                return CANNOT_CMP_PENALTY;

            default: return CANNOT_CMP_PENALTY;
        }
    }

    return 0.0;
}

extern int brCount, target;


extern "C" {
    void __pen(double LHS, double RHS, int brId, int cmpId) {
        bool currentTruth = getTruth(LHS, RHS, cmpId);
        int current = currentTruth ? brId : (brId + brCount); // 当前进入的节点
        bool targetTruth = target < brCount ? true : false; // target < brCount 代表目标是 True 出口，否则是 False 出口

        
    }
}
