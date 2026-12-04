#include "ActivityQuery.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <iterator>
#include <map>

std::string sortKeyName(SortKey key) {
    switch (key) {
        case SortKey::ByTime:
            return "举办时间";
        case SortKey::ByRegisteredCount:
            return "报名人数";
        case SortKey::ByRemainingSeats:
            return "剩余名额";
    }
    return "未知";
}

bool containsKeyword(const std::string& text, const std::string& keyword) {
    if (keyword.empty()) {
        return true;
    }
    // std::search + Lambda：逐个字符做大小写不敏感比较。
    // 中文是按 UTF-8 字节比较，tolower 对非 ASCII 字节不做改变，因此中文子串同样能匹配。
    const std::string::const_iterator found =
        std::search(text.begin(), text.end(), keyword.begin(), keyword.end(),
                    [](char left, char right) {
                        return std::tolower(static_cast<unsigned char>(left)) ==
                               std::tolower(static_cast<unsigned char>(right));
                    });
    return found != text.end();
}

std::vector<const Activity*> filterActivities(const std::vector<Activity*>& activities,
                                              const ActivityFilter& filter) {
    std::vector<const Activity*> matched;
    matched.reserve(activities.size());

    // std::copy_if + Lambda：四个条件写在同一个谓词里，任一不满足就跳过。
    std::copy_if(activities.begin(), activities.end(), std::back_inserter(matched),
                 [&filter](const Activity* activity) {
                     if (activity == nullptr) {
                         return false;
                     }
                     if (!containsKeyword(activity->getName(), filter.nameKeyword)) {
                         return false;
                     }
                     if (!filter.typeName.empty() && activity->typeName() != filter.typeName) {
                         return false;
                     }
                     if (!containsKeyword(activity->getTime(), filter.timeKeyword)) {
                         return false;
                     }
                     switch (filter.state) {
                         case ActivityFilter::RegistrationState::Available:
                             return !activity->isFull();
                         case ActivityFilter::RegistrationState::Full:
                             return activity->isFull();
                         case ActivityFilter::RegistrationState::Any:
                             break;
                     }
                     return true;
                 });
    return matched;
}

std::vector<const Activity*> sortActivities(const std::vector<Activity*>& activities, SortKey key,
                                            bool descending) {
    // 拷贝一份指针再排序：原集合的顺序保持不动，满足“排序前后活动数量和内容不变”。
    std::vector<const Activity*> sorted(activities.begin(), activities.end());

    // std::sort + Lambda：按选的键比较；值相同时按编号升序，保证结果稳定可复现。
    std::sort(sorted.begin(), sorted.end(), [key, descending](const Activity* left,
                                                              const Activity* right) {
        int compare = 0;
        if (key == SortKey::ByTime) {
            compare = left->getTime().compare(right->getTime());  // 时间按 YYYY-MM-DD HH:MM 录入
        } else if (key == SortKey::ByRegisteredCount) {
            const int leftCount = left->getRegisteredCount();
            const int rightCount = right->getRegisteredCount();
            compare = (leftCount < rightCount) ? -1 : ((leftCount > rightCount) ? 1 : 0);
        } else {
            const int leftSeats = left->remainingSeats();
            const int rightSeats = right->remainingSeats();
            compare = (leftSeats < rightSeats) ? -1 : ((leftSeats > rightSeats) ? 1 : 0);
        }
        if (compare == 0) {
            return left->getId() < right->getId();
        }
        return descending ? (compare > 0) : (compare < 0);
    });
    return sorted;
}

ActivityStatistics computeStatistics(const std::vector<Activity*>& activities) {
    ActivityStatistics stats;
    stats.totalActivities = static_cast<int>(activities.size());

    // std::map 统计各类型数量；std::for_each + Lambda 一次遍历把三项合计算完。
    std::map<std::string, int> typeCounts;
    std::for_each(activities.begin(), activities.end(), [&](const Activity* activity) {
        if (activity == nullptr) {
            return;
        }
        stats.totalRegistrations += activity->getRegisteredCount();
        stats.totalRemainingSeats += activity->remainingSeats();
        ++typeCounts[activity->typeName()];
    });

    stats.countByType.assign(typeCounts.begin(), typeCounts.end());
    return stats;
}
