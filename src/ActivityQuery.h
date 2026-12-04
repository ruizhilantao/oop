#ifndef ACTIVITY_QUERY_H
#define ACTIVITY_QUERY_H

#include "Activity.h"

#include <string>
#include <utility>
#include <vector>

// 组合查询条件：每个字段留空表示“该项不限制”，多个条件同时生效（逻辑与）。
struct ActivityFilter {
    enum class RegistrationState { Any, Available, Full };

    std::string nameKeyword;  // 名称关键字（大小写不敏感，空表示不限）
    std::string typeName;     // 活动类型（来自 typeName()，空表示不限）
    std::string timeKeyword;  // 举办时间关键字（空表示不限，例："2026-03"）
    RegistrationState state = RegistrationState::Any;  // 报名状态
};

// 排序依据
enum class SortKey { ByTime, ByRegisteredCount, ByRemainingSeats };

// 统计结果
struct ActivityStatistics {
    int totalActivities = 0;        // 活动总数
    int totalRegistrations = 0;     // 总报名人次
    int totalRemainingSeats = 0;    // 剩余名额合计
    // 各类型活动数量：类型名 -> 数量，由 std::map 统计后转成有序的 vector
    std::vector<std::pair<std::string, int>> countByType;
};

// 排序依据的中文名称（用于显示）
std::string sortKeyName(SortKey key);

// 大小写不敏感的子串匹配（keyword 为空时返回 true）。
bool containsKeyword(const std::string& text, const std::string& keyword);

// 以下三个函数都是纯函数：只读传入的活动集合，不修改任何数据。
// 组合查询：按名称关键字、类型、时间关键字、报名状态过滤。
std::vector<const Activity*> filterActivities(const std::vector<Activity*>& activities,
                                              const ActivityFilter& filter);

// 排序：返回排好序的副本，原集合的顺序不变（满足“排序前后数量与内容不变”）。
std::vector<const Activity*> sortActivities(const std::vector<Activity*>& activities, SortKey key,
                                            bool descending);

// 统计：活动总数、总报名人次、剩余名额合计、各类型数量。
ActivityStatistics computeStatistics(const std::vector<Activity*>& activities);

#endif
