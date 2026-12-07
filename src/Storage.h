#ifndef STORAGE_H
#define STORAGE_H

#include "ActivityManager.h"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

// 数据文件读写失败时抛出的异常：文件打不开、写不进去、版本不支持。
// 它是业务层能理解的错误类型，界面层捕获后给用户一句提示即可。
class StorageError : public std::runtime_error {
public:
    explicit StorageError(const std::string& message) : std::runtime_error(message) {}
};

// 一次保存的统计结果。
struct SaveReport {
    std::size_t users = 0;
    std::size_t activities = 0;
    std::size_t registrations = 0;
};

// 一次读取的结果：读进来多少、跳过多少、每处跳过或拒绝的原因。
// 单条记录有问题不会让整个读取失败：跳过该条、记下原因，合法记录照常恢复。
struct LoadReport {
    bool fileMissing = false;  // 数据文件不存在：提示后按空数据继续运行
    std::size_t usersLoaded = 0;
    std::size_t activitiesLoaded = 0;
    std::size_t registrationsLoaded = 0;
    std::size_t linesSkipped = 0;       // 被跳过的记录行数
    std::vector<std::string> warnings;  // 每处问题的说明（带行号）
};

// 把全部用户、活动（含派生类型的特有信息）和报名记录写入文本文件。
// 写入失败（路径不可写、字段里出现分隔符 |）时抛 StorageError。
SaveReport saveAll(const ActivityManager& manager, const std::string& path);

// 从文本文件恢复全部数据。调用时会先清空 manager 里已有的数据，恢复失败也不会留下半套数据。
// 文件不存在：返回 fileMissing = true，由调用者提示，程序继续运行，不抛异常。
// 版本不支持、文件读不了：抛 StorageError。
// 单条记录缺字段、编号重复、引用不存在的用户或活动：跳过该条并记入 warnings。
LoadReport loadAll(ActivityManager& manager, const std::string& path);

#endif
