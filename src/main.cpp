#include "ActivityManager.h"
#include "ActivityQuery.h"
#include "Competition.h"
#include "Input.h"
#include "Lecture.h"
#include "Sport.h"
#include "Storage.h"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// 主程序：只负责菜单、输入提示和结果显示。
// 业务规则（尤其是各活动类型不同的报名规则）由 Activity 派生类的虚函数完成。
namespace {

// ==================== 菜单显示 ====================

void printMainMenu() {
    std::cout << "\n========== 校园活动组织与协同平台 ==========\n"
                 " 1. 用户管理        2. 活动管理          3. 浏览活动\n"
                 " 4. 报名            5. 取消报名          6. 查询 / 统计\n"
                 " 7. 数据存档\n"
                 " 0. 退出\n"
              << std::endl;
}

void printStorageMenu() {
    std::cout << "\n--- 数据存档 ---\n"
                 " 1. 保存到文件（默认 activity_data.txt）\n"
                 " 2. 从文件读取（覆盖当前数据）\n"
                 " 0. 返回上一级\n"
              << std::endl;
}

void printUserMenu() {
    std::cout << "\n--- 用户管理 ---\n"
                 " 1. 新建用户        2. 修改用户信息      3. 显示全部用户\n"
                 " 4. 删除用户        0. 返回上一级\n"
              << std::endl;
}

void printActivityMenu() {
    std::cout << "\n--- 活动管理 ---\n"
                 " 1. 发布新活动      2. 修改活动信息      3. 删除活动\n"
                 " 0. 返回上一级\n"
              << std::endl;
}

void printActivityTypeMenu() {
    std::cout << "可选活动类型: 1. 讲座   2. 竞赛   3. 体育" << std::endl;
}

void printBrowseMenu() {
    std::cout << "\n--- 浏览活动 ---\n"
                 " 1. 显示全部活动    2. 只查看某一类活动  0. 返回上一级\n"
              << std::endl;
}

void printQueryMenu() {
    std::cout << "\n--- 查询 / 统计 ---\n"
                 " 1. 查询某活动的报名用户\n"
                 " 2. 查询某用户已报名的活动\n"
                 " 3. 统计汇总（总数 / 各类型 / 总报名人次 / 剩余名额）\n"
                 " 4. 报名前试算（检查资格与费用，不改变数据）\n"
                 " 5. 组合查询活动（名称 / 类型 / 时间 / 报名状态）\n"
                 " 6. 活动排序显示（时间 / 报名人数 / 剩余名额）\n"
                 " 0. 返回上一级\n"
              << std::endl;
}

// ==================== 输入辅助 ====================

// 读取一个必填字段：空输入时说明原因并取消本次操作，绝不会带着空值创建数据。
bool readRequired(const std::string& prompt, const std::string& fieldName, std::string& out) {
    if (!input::readLine(prompt, out)) {
        return false;  // 输入结束，交给上层结束循环
    }
    if (input::isBlank(out)) {
        std::cout << "输入无效：" << fieldName << "不能为空，本次操作已取消。" << std::endl;
        return false;
    }
    return true;
}

// 读取参赛等级；直接回车表示使用 defaultValue。
bool readLevel(const std::string& prompt, int defaultValue, int& level) {
    std::string text;
    if (!input::readLine(prompt, text)) {
        return false;
    }
    if (text.empty()) {
        level = defaultValue;
        return true;
    }
    int parsed = 0;
    if (!input::parseInt(text, parsed) || parsed < User::kMinLevel || parsed > User::kMaxLevel) {
        std::cout << "输入无效：参赛等级必须是 " << User::kMinLevel << " ~ " << User::kMaxLevel
                  << " 的整数，本次操作已取消。" << std::endl;
        return false;
    }
    level = parsed;
    return true;
}

// ==================== 显示辅助 ====================

// 单个活动的完整信息 = 基类公共信息 + 虚函数给出的特有信息 + 本类型报名规则。
void printActivityDetail(const Activity& activity) {
    std::cout << "  " << activity.describeCommon() << " | " << activity.specificInfo() << std::endl;
    std::cout << "     报名规则: " << activity.ruleText() << std::endl;
}

void showUserList(const ActivityManager& manager) {
    const std::vector<User>& users = manager.getUsers();
    if (users.empty()) {
        std::cout << "当前没有用户记录。" << std::endl;
        return;
    }
    std::cout << "---- 用户列表（共 " << users.size() << " 人）----" << std::endl;
    for (std::size_t i = 0; i < users.size(); ++i) {
        std::cout << "  " << users[i].describe() << std::endl;
    }
}

void showAllActivities(const ActivityManager& manager) {
    const std::vector<Activity*>& activities = manager.getActivities();
    if (activities.empty()) {
        std::cout << "当前没有活动记录。" << std::endl;
        return;
    }
    std::cout << "---- 活动列表（共 " << activities.size() << " 个）----" << std::endl;
    for (std::size_t i = 0; i < activities.size(); ++i) {
        printActivityDetail(*activities[i]);
    }
}

// 分类浏览：可选类型来自各活动的 typeName()，菜单里没有写死任何类型。
void showActivitiesByType(const ActivityManager& manager) {
    const std::vector<std::string> names = manager.activityTypeNames();
    if (names.empty()) {
        std::cout << "当前没有活动记录。" << std::endl;
        return;
    }
    std::cout << "可选类型: ";
    for (std::size_t i = 0; i < names.size(); ++i) {
        std::cout << (i + 1) << ". " << names[i] << "   ";
    }
    std::cout << "0. 返回" << std::endl;

    int choice = 0;
    if (!input::readIntInRange("请选择类型编号: ", 0, static_cast<int>(names.size()), choice)) {
        return;
    }
    if (choice == 0) {
        return;
    }
    const std::string& typeName = names[static_cast<std::size_t>(choice - 1)];

    const std::vector<const Activity*> matched = manager.findActivitiesByTypeName(typeName);
    if (matched.empty()) {
        std::cout << "当前没有" << typeName << "类活动。" << std::endl;
        return;
    }
    std::cout << "---- " << typeName << "类活动（共 " << matched.size() << " 个）----" << std::endl;
    for (std::size_t i = 0; i < matched.size(); ++i) {
        printActivityDetail(*matched[i]);
    }
}

// ==================== 用户相关操作 ====================

void createUser(ActivityManager& manager) {
    std::string id;
    std::string name;
    std::string contact;
    std::string message;
    int level = User::kMinLevel;

    if (!readRequired("用户编号: ", "用户编号", id)) {
        return;
    }
    if (!readRequired("用户姓名: ", "用户姓名", name)) {
        return;
    }
    if (!readRequired("联系方式: ", "联系方式", contact)) {
        return;
    }
    if (!readLevel("参赛等级 1~10（直接回车表示 1）: ", User::kMinLevel, level)) {
        return;
    }
    if (!manager.addUser(id, name, contact, level, message)) {
        std::cout << "创建失败：" << message << std::endl;
        return;
    }
    std::cout << message << std::endl;
}

void modifyUser(ActivityManager& manager) {
    std::string id;
    if (!readRequired("要修改的用户编号: ", "用户编号", id)) {
        return;
    }
    const User* existing = manager.findUser(id);
    if (existing == nullptr) {
        std::cout << "修改失败：用户不存在：" << id << "（未做任何修改）。" << std::endl;
        return;
    }
    const std::string oldName = existing->getName();
    const std::string oldContact = existing->getContact();
    const int oldLevel = existing->getLevel();
    std::cout << "当前信息: " << existing->describe() << std::endl;

    std::string name;
    std::string contact;
    if (!input::readLine("新的姓名（直接回车表示不修改）: ", name)) {
        return;
    }
    if (!input::readLine("新的联系方式（直接回车表示不修改）: ", contact)) {
        return;
    }
    int level = oldLevel;
    if (!readLevel("新的参赛等级 1~10（直接回车表示不修改）: ", oldLevel, level)) {
        return;
    }
    if (name.empty()) {
        name = oldName;
    }
    if (contact.empty()) {
        contact = oldContact;
    }

    std::string message;
    if (!manager.modifyUser(id, name, contact, level, message)) {
        std::cout << "修改失败：" << message << std::endl;
        return;
    }
    std::cout << message << std::endl;
}

void deleteUser(ActivityManager& manager) {
    std::string id;
    if (!readRequired("要删除的用户编号: ", "用户编号", id)) {
        return;
    }
    std::string message;
    if (!manager.removeUser(id, message)) {
        std::cout << "删除失败：" << message << std::endl;
        return;
    }
    std::cout << message << std::endl;
}

void handleUserMenu(ActivityManager& manager) {
    printUserMenu();
    std::string choice;
    while (input::readLine("请选择操作编号: ", choice)) {
        if (choice == "0") {
            return;
        }
        if (choice == "1") {
            createUser(manager);
        } else if (choice == "2") {
            modifyUser(manager);
        } else if (choice == "3") {
            showUserList(manager);
        } else if (choice == "4") {
            deleteUser(manager);
        } else {
            std::cout << "无效的菜单编号：" << choice << "，请重新输入。" << std::endl;
        }
        printUserMenu();
    }
}

// ==================== 活动相关操作 ====================

// 创建活动时的“工厂”：按菜单选择生成对应派生类对象。
// 这里的分支只发生在**创建**时（用户选了什么类型就 new 什么类型），
// 之后的所有行为都通过基类指针 + 虚函数完成，不再判断类型。
Activity* createActivityByType(const std::string& typeChoice, const std::string& id,
                               const std::string& name, const std::string& time,
                               const std::string& place, int capacity) {
    if (typeChoice == "1") {
        std::string speaker;
        if (!readRequired("主讲人: ", "主讲人", speaker)) {
            return nullptr;
        }
        return new Lecture(id, name, time, place, capacity, speaker);
    }
    if (typeChoice == "2") {
        std::string requirement;
        if (!readRequired("参赛要求: ", "参赛要求", requirement)) {
            return nullptr;
        }
        int requiredLevel = 1;
        if (!input::readIntInRange("最低参赛等级 1~10: ", User::kMinLevel, User::kMaxLevel,
                                   requiredLevel)) {
            return nullptr;
        }
        int fee = 0;
        if (!input::readIntInRange("报名费用（元，0 表示免费）: ", 0, 1000000, fee)) {
            return nullptr;
        }
        return new Competition(id, name, time, place, capacity, requirement, requiredLevel, fee);
    }
    std::string sportName;
    if (!readRequired("体育项目: ", "体育项目", sportName)) {
        return nullptr;
    }
    int fee = 0;
    if (!input::readIntInRange("固定费用（元，0 表示免费）: ", 0, 1000000, fee)) {
        return nullptr;
    }
    return new Sport(id, name, time, place, capacity, sportName, fee);
}

void createActivity(ActivityManager& manager) {
    printActivityTypeMenu();
    std::string typeChoice;
    if (!input::readLine("请选择活动类型编号: ", typeChoice)) {
        return;
    }
    if (typeChoice == "0") {
        return;
    }
    if (typeChoice != "1" && typeChoice != "2" && typeChoice != "3") {
        std::cout << "无效的活动类型编号：" << typeChoice << "，本次操作已取消。" << std::endl;
        return;
    }

    std::string id;
    std::string name;
    std::string time;
    std::string place;
    if (!readRequired("活动编号: ", "活动编号", id)) {
        return;
    }
    if (!readRequired("活动名称: ", "活动名称", name)) {
        return;
    }
    if (!readRequired("举办时间: ", "举办时间", time)) {
        return;
    }
    if (!readRequired("举办地点: ", "举办地点", place)) {
        return;
    }
    int capacity = 0;
    if (!input::readPositiveInt("活动容量: ", capacity)) {
        return;
    }

    Activity* activity = createActivityByType(typeChoice, id, name, time, place, capacity);
    if (activity == nullptr) {
        return;
    }

    std::string message;
    if (!manager.addActivity(activity, message)) {
        delete activity;  // 管理器没有接管对象，由这里释放，避免内存泄漏
        std::cout << "创建失败：" << message << std::endl;
        return;
    }
    std::cout << "创建成功。" << std::endl;
    const Activity* saved = manager.findActivity(id);
    if (saved != nullptr) {
        printActivityDetail(*saved);
    }
}

// 修改活动的公共信息：编号不变，直接回车表示保留原值。
void modifyActivity(ActivityManager& manager) {
    std::string id;
    if (!readRequired("要修改的活动编号: ", "活动编号", id)) {
        return;
    }
    const Activity* existing = manager.findActivity(id);
    if (existing == nullptr) {
        std::cout << "修改失败：活动不存在：" << id << "（未做任何修改）。" << std::endl;
        return;
    }
    std::cout << "当前信息: " << existing->describeCommon() << " | " << existing->specificInfo()
              << std::endl;

    const std::string oldName = existing->getName();
    const std::string oldTime = existing->getTime();
    const std::string oldPlace = existing->getPlace();
    const int oldCapacity = existing->getCapacity();

    std::string name;
    std::string time;
    std::string place;
    std::string capacityText;
    if (!input::readLine("新的名称（直接回车表示不修改）: ", name)) {
        return;
    }
    if (!input::readLine("新的举办时间（直接回车表示不修改）: ", time)) {
        return;
    }
    if (!input::readLine("新的举办地点（直接回车表示不修改）: ", place)) {
        return;
    }
    if (!input::readLine("新的容量（直接回车表示不修改）: ", capacityText)) {
        return;
    }

    int capacity = oldCapacity;
    if (!capacityText.empty() && !input::parseInt(capacityText, capacity)) {
        std::cout << "修改失败：容量格式错误（未做任何修改）。" << std::endl;
        return;
    }
    if (name.empty()) {
        name = oldName;
    }
    if (time.empty()) {
        time = oldTime;
    }
    if (place.empty()) {
        place = oldPlace;
    }

    std::string message;
    if (!manager.modifyActivity(id, name, time, place, capacity, message)) {
        std::cout << "修改失败：" << message << std::endl;
        return;
    }
    std::cout << message << std::endl;
}

void deleteActivity(ActivityManager& manager) {
    std::string id;
    if (!readRequired("要删除的活动编号: ", "活动编号", id)) {
        return;
    }
    std::string message;
    if (!manager.removeActivity(id, message)) {
        std::cout << "删除失败：" << message << std::endl;
        return;
    }
    std::cout << message << std::endl;
}

void handleActivityMenu(ActivityManager& manager) {
    printActivityMenu();
    std::string choice;
    while (input::readLine("请选择操作编号: ", choice)) {
        if (choice == "0") {
            return;
        }
        if (choice == "1") {
            createActivity(manager);
        } else if (choice == "2") {
            modifyActivity(manager);
        } else if (choice == "3") {
            deleteActivity(manager);
        } else {
            std::cout << "无效的菜单编号：" << choice << "，请重新输入。" << std::endl;
        }
        printActivityMenu();
    }
}

void handleBrowseMenu(ActivityManager& manager) {
    printBrowseMenu();
    std::string choice;
    while (input::readLine("请选择操作编号: ", choice)) {
        if (choice == "0") {
            return;
        }
        if (choice == "1") {
            showAllActivities(manager);
        } else if (choice == "2") {
            showActivitiesByType(manager);
        } else {
            std::cout << "无效的菜单编号：" << choice << "，请重新输入。" << std::endl;
        }
        printBrowseMenu();
    }
}

// ==================== 报名 / 取消报名 ====================

void doRegister(ActivityManager& manager) {
    std::string userId;
    std::string activityId;
    if (!readRequired("报名用户编号: ", "用户编号", userId)) {
        return;
    }
    if (!readRequired("报名活动编号: ", "活动编号", activityId)) {
        return;
    }
    std::string message;
    manager.registerForActivity(userId, activityId, message);
    std::cout << message << std::endl;
}

void doCancel(ActivityManager& manager) {
    std::string userId;
    std::string activityId;
    if (!readRequired("取消报名的用户编号: ", "用户编号", userId)) {
        return;
    }
    if (!readRequired("取消报名的活动编号: ", "活动编号", activityId)) {
        return;
    }
    std::string message;
    manager.cancelRegistration(userId, activityId, message);
    std::cout << message << std::endl;
}

// ==================== 查询 / 统计 ====================

void showRegistrantsOfActivity(const ActivityManager& manager) {
    std::string activityId;
    if (!readRequired("活动编号: ", "活动编号", activityId)) {
        return;
    }
    const Activity* activity = manager.findActivity(activityId);
    if (activity == nullptr) {
        std::cout << "活动不存在：" << activityId << std::endl;
        return;
    }
    const std::vector<std::string>& registrants = activity->getRegistrants();
    std::cout << "活动 " << activity->getId() << "（" << activity->getName() << "）的报名用户共 "
              << registrants.size() << " 人: ";
    if (registrants.empty()) {
        std::cout << "（空）" << std::endl;
        return;
    }
    for (std::size_t i = 0; i < registrants.size(); ++i) {
        if (i > 0) {
            std::cout << ", ";
        }
        std::cout << registrants[i];
        const User* user = manager.findUser(registrants[i]);
        if (user != nullptr) {
            std::cout << "(" << user->getName() << ")";
        }
    }
    std::cout << std::endl;
}

void showActivitiesOfUser(const ActivityManager& manager) {
    std::string userId;
    if (!readRequired("用户编号: ", "用户编号", userId)) {
        return;
    }
    const User* user = manager.findUser(userId);
    if (user == nullptr) {
        std::cout << "用户不存在：" << userId << std::endl;
        return;
    }
    std::vector<const Activity*> matched = manager.findActivitiesOfUser(userId);
    if (matched.empty()) {
        std::cout << "用户 " << userId << " 目前没有报名任何活动（空）。" << std::endl;
        return;
    }
    std::cout << "用户 " << userId << "（" << user->getName() << "）已报名 " << matched.size()
              << " 个活动:" << std::endl;
    for (std::size_t i = 0; i < matched.size(); ++i) {
        printActivityDetail(*matched[i]);
    }
}

// 查询/排序结果的紧凑行：编号、名称、类型、容量、当前报名人数、剩余名额。
void printQueryRow(const Activity& activity) {
    std::cout << "  [" << activity.getId() << "] " << activity.getName()
              << " | 类型: " << activity.typeName()
              << " | 容量: " << activity.getCapacity()
              << " | 已报名: " << activity.getRegisteredCount()
              << " | 剩余: " << activity.remainingSeats() << std::endl;
}

void showStatistics(const ActivityManager& manager) {
    // 统计由 ActivityQuery.cpp 的 computeStatistics 完成（std::map + std::for_each + Lambda）。
    const ActivityStatistics stats = computeStatistics(manager.getActivities());
    std::cout << "---- 活动统计 ----" << std::endl;
    std::cout << "  活动总数: " << stats.totalActivities << " 个" << std::endl;
    std::cout << "  总报名人次: " << stats.totalRegistrations << " 次" << std::endl;
    std::cout << "  剩余名额合计: " << stats.totalRemainingSeats << " 个" << std::endl;
    if (stats.countByType.empty()) {
        std::cout << "  各类活动数量: （当前没有活动）" << std::endl;
    } else {
        std::cout << "  各类活动数量:" << std::endl;
        for (std::size_t i = 0; i < stats.countByType.size(); ++i) {
            std::cout << "    " << stats.countByType[i].first << ": " << stats.countByType[i].second
                      << " 个" << std::endl;
        }
    }
    std::cout << "  用户总数: " << manager.getUsers().size() << " 人" << std::endl;

    // 同时显示“已报名人数”和“报名记录条数”，两者由同一份数据算出，因此必然一致。
    const std::vector<Activity*>& activities = manager.getActivities();
    if (!activities.empty()) {
        std::cout << "  各活动报名情况:" << std::endl;
        for (std::size_t i = 0; i < activities.size(); ++i) {
            std::cout << "    [" << activities[i]->getId() << "] " << activities[i]->getName()
                      << "（" << activities[i]->typeName() << "）"
                      << " 已报名 " << activities[i]->getRegisteredCount() << "/"
                      << activities[i]->getCapacity() << "，剩余 "
                      << activities[i]->remainingSeats() << "，报名记录 "
                      << activities[i]->getRegistrants().size() << " 条" << std::endl;
        }
    }
}

// 报名前试算：调用虚函数做规则检查，但不写任何记录（可反复调用得到相同结果）。
void doPreview(const ActivityManager& manager) {
    std::string userId;
    std::string activityId;
    if (!readRequired("试算用户编号: ", "用户编号", userId)) {
        return;
    }
    if (!readRequired("试算活动编号: ", "活动编号", activityId)) {
        return;
    }
    std::string message;
    manager.previewRegistration(userId, activityId, message);
    std::cout << "检查结果：" << message << std::endl;
}

// 组合查询：名称关键字、类型、时间关键字、报名状态四个条件可任意组合（留空 = 不限）。
// 过滤逻辑在 ActivityQuery.cpp 的 filterActivities 中，用 std::copy_if + Lambda 实现。
void doCombinedQuery(const ActivityManager& manager) {
    ActivityFilter filter;
    if (!input::readLine("名称关键字（直接回车 = 不限）: ", filter.nameKeyword)) {
        return;
    }

    const std::vector<std::string> names = manager.activityTypeNames();
    std::cout << "活动类型: ";
    for (std::size_t i = 0; i < names.size(); ++i) {
        std::cout << (i + 1) << ". " << names[i] << "   ";
    }
    std::cout << "0. 不限" << std::endl;
    int typeChoice = 0;
    if (!input::readIntInRange("请选择类型（0 = 不限）: ", 0, static_cast<int>(names.size()),
                               typeChoice)) {
        return;
    }
    if (typeChoice > 0) {
        filter.typeName = names[static_cast<std::size_t>(typeChoice - 1)];
    }

    if (!input::readLine("举办时间关键字（直接回车 = 不限，例如 2026-03）: ", filter.timeKeyword)) {
        return;
    }

    std::cout << "报名状态: 1. 不限   2. 还有余量   3. 已满" << std::endl;
    int stateChoice = 1;
    if (!input::readIntInRange("请选择报名状态: ", 1, 3, stateChoice)) {
        return;
    }
    if (stateChoice == 2) {
        filter.state = ActivityFilter::RegistrationState::Available;
    } else if (stateChoice == 3) {
        filter.state = ActivityFilter::RegistrationState::Full;
    }

    const std::vector<const Activity*> matched =
        filterActivities(manager.getActivities(), filter);
    if (matched.empty()) {
        std::cout << "没有匹配的活动，请调整查询条件后重试。" << std::endl;
        return;
    }
    std::cout << "---- 查询结果（共 " << matched.size() << " 个）----" << std::endl;
    for (std::size_t i = 0; i < matched.size(); ++i) {
        printQueryRow(*matched[i]);
    }
}

// 排序显示：按时间 / 报名人数 / 剩余名额，可升序或降序。
// 排序逻辑在 ActivityQuery.cpp 的 sortActivities 中，用 std::sort + Lambda 实现；
// 只对指针副本排序，原集合顺序不变。
void doSortActivities(const ActivityManager& manager) {
    std::cout << "排序依据: 1. 举办时间   2. 报名人数   3. 剩余名额" << std::endl;
    int keyChoice = 1;
    if (!input::readIntInRange("请选择排序依据: ", 1, 3, keyChoice)) {
        return;
    }
    std::cout << "排序方向: 1. 升序   2. 降序" << std::endl;
    int orderChoice = 1;
    if (!input::readIntInRange("请选择排序方向: ", 1, 2, orderChoice)) {
        return;
    }

    SortKey key = SortKey::ByTime;
    if (keyChoice == 2) {
        key = SortKey::ByRegisteredCount;
    } else if (keyChoice == 3) {
        key = SortKey::ByRemainingSeats;
    }
    const bool descending = (orderChoice == 2);

    const std::vector<const Activity*> sorted =
        sortActivities(manager.getActivities(), key, descending);
    if (sorted.empty()) {
        std::cout << "当前没有活动记录。" << std::endl;
        return;
    }
    std::cout << "---- 排序结果（按" << sortKeyName(key) << (descending ? "降序" : "升序")
              << "，共 " << sorted.size() << " 个；只改变显示顺序，活动数据不变）----" << std::endl;
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        printQueryRow(*sorted[i]);
    }
}

void handleQueryMenu(ActivityManager& manager) {
    printQueryMenu();
    std::string choice;
    while (input::readLine("请选择操作编号: ", choice)) {
        if (choice == "0") {
            return;
        }
        if (choice == "1") {
            showRegistrantsOfActivity(manager);
        } else if (choice == "2") {
            showActivitiesOfUser(manager);
        } else if (choice == "3") {
            showStatistics(manager);
        } else if (choice == "4") {
            doPreview(manager);
        } else if (choice == "5") {
            doCombinedQuery(manager);
        } else if (choice == "6") {
            doSortActivities(manager);
        } else {
            std::cout << "无效的菜单编号：" << choice << "，请重新输入。" << std::endl;
        }
        printQueryMenu();
    }
}

// ==================== 数据存档（第 7 次上机） ====================

// 保存：全部用户、活动（含派生类型特有信息）和报名记录写入文本文件。
// 写入失败由 saveAll 抛 StorageError，这里捕获后只提示，不中断程序。
void doSave(const ActivityManager& manager) {
    std::string path;
    if (!input::readLine("数据文件路径（直接回车 = activity_data.txt）: ", path)) {
        return;
    }
    if (path.empty()) {
        path = "activity_data.txt";
    }
    try {
        const SaveReport report = saveAll(manager, path);
        std::cout << "保存成功：" << path << "（用户 " << report.users << " 人，活动 "
                  << report.activities << " 个，报名记录 " << report.registrations << " 条）"
                  << std::endl;
    } catch (const StorageError& error) {
        std::cout << "保存失败：" << error.what() << std::endl;
    }
}

// 读取：整份替换当前数据。
// 文件不存在时提示并按空数据继续；单条坏记录跳过并逐条说明，合法记录照常恢复。
void doLoad(ActivityManager& manager) {
    std::string path;
    if (!input::readLine("数据文件路径（直接回车 = activity_data.txt）: ", path)) {
        return;
    }
    if (path.empty()) {
        path = "activity_data.txt";
    }
    try {
        const LoadReport report = loadAll(manager, path);
        if (report.fileMissing) {
            std::cout << "读取失败：数据文件不存在（" << path << "），已按空数据继续运行。"
                      << std::endl;
            return;
        }
        std::cout << "读取完成：" << path << "（用户 " << report.usersLoaded << " 人，活动 "
                  << report.activitiesLoaded << " 个，报名记录 " << report.registrationsLoaded
                  << " 条）" << std::endl;
        if (report.warnings.empty()) {
            std::cout << "全部记录读取成功，没有跳过任何记录。" << std::endl;
        } else {
            std::cout << "以下 " << report.warnings.size() << " 处记录被跳过：" << std::endl;
            for (std::size_t i = 0; i < report.warnings.size(); ++i) {
                std::cout << "  - " << report.warnings[i] << std::endl;
            }
        }
    } catch (const StorageError& error) {
        std::cout << "读取失败：" << error.what() << std::endl;
    }
}

void handleStorageMenu(ActivityManager& manager) {
    printStorageMenu();
    std::string choice;
    while (input::readLine("请选择操作编号: ", choice)) {
        if (choice == "0") {
            return;
        }
        if (choice == "1") {
            doSave(manager);
        } else if (choice == "2") {
            doLoad(manager);
        } else {
            std::cout << "无效的菜单编号：" << choice << "，请重新输入。" << std::endl;
        }
        printStorageMenu();
    }
}

}  // namespace

int main() {
    ActivityManager manager;
    std::cout << "欢迎使用校园活动组织与协同平台（第 7 次上机版本：数据保存与错误处理）"
              << std::endl;

    printMainMenu();
    std::string choice;
    while (input::readLine("请选择操作编号: ", choice)) {
        if (choice == "0") {
            break;
        }
        if (choice == "1") {
            handleUserMenu(manager);
        } else if (choice == "2") {
            handleActivityMenu(manager);
        } else if (choice == "3") {
            handleBrowseMenu(manager);
        } else if (choice == "4") {
            doRegister(manager);
        } else if (choice == "5") {
            doCancel(manager);
        } else if (choice == "6") {
            handleQueryMenu(manager);
        } else if (choice == "7") {
            handleStorageMenu(manager);
        } else {
            std::cout << "无效的菜单编号：" << choice << "，请重新输入。" << std::endl;
        }
        printMainMenu();
    }

    std::cout << "程序结束。" << std::endl;
    return 0;
}
