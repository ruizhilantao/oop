#include "Storage.h"

#include "Competition.h"
#include "Lecture.h"
#include "Sport.h"

#include <cstddef>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// ==================== 文件格式 ====================
//
// 纯文本，一行一条记录，字段之间用 | 分隔。首行是注释，第二行是版本号：
//
//   # CampusActivity 存档 v1
//   V|1
//   U|U01|张同学|13800000001|3
//   A|讲座|A01|读书会|2026-03-01 14:00|图书馆报告厅|2|speaker=王教授
//   A|竞赛|A02|编程竞赛|2026-03-10 09:00|实验楼 201|3|requirement=需自带电脑;requiredLevel=2;fee=20
//   R|A01|U02
//
// 行式格式的好处是：某一行格式坏了，只需跳过这一行，其他记录照常恢复。

namespace {

// 当前文件格式版本。读到更高的版本时拒绝加载，避免用旧格式理解新数据。
const int kCurrentVersion = 1;

const char kFieldSeparator = '|';

std::string trim(const std::string& text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && (text[begin] == ' ' || text[begin] == '\t')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

// 按 | 切分一行（保留空字段，保证字段位置不会整体错位）。
std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == kFieldSeparator) {
            fields.push_back(current);
            current.clear();
        } else {
            current.push_back(line[i]);
        }
    }
    fields.push_back(current);
    return fields;
}

// 严格解析整数：必须整串都是数字，杜绝 "12abc" 被当成 12。
bool parseStrictInt(const std::string& text, int& out) {
    const std::string value = trim(text);
    if (value.empty()) {
        return false;
    }
    std::istringstream in(value);
    int parsed = 0;
    in >> parsed;
    if (in.fail()) {
        return false;
    }
    in >> std::ws;
    if (!in.eof()) {
        return false;
    }
    out = parsed;
    return true;
}

// 把 "requirement=需自带电脑;requiredLevel=2;fee=20" 解析成键值表。
std::map<std::string, std::string> parsePairs(const std::string& text) {
    std::map<std::string, std::string> pairs;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t pos = text.find(';', start);
        const std::string item =
            (pos == std::string::npos) ? text.substr(start) : text.substr(start, pos - start);
        if (!item.empty()) {
            const std::size_t equal = item.find('=');
            if (equal == std::string::npos) {
                pairs[trim(item)] = "";
            } else {
                pairs[trim(item.substr(0, equal))] = item.substr(equal + 1);
            }
        }
        if (pos == std::string::npos) {
            break;
        }
        start = pos + 1;
    }
    return pairs;
}

// 取字符串字段：键不存在或值为空都视为缺失，交给调用者报原因。
bool takeText(const std::map<std::string, std::string>& pairs, const std::string& key,
              std::string& out) {
    std::map<std::string, std::string>::const_iterator found = pairs.find(key);
    if (found == pairs.end()) {
        return false;
    }
    const std::string value = trim(found->second);
    if (value.empty()) {
        return false;
    }
    out = value;
    return true;
}

bool takeInt(const std::map<std::string, std::string>& pairs, const std::string& key, int& out) {
    std::map<std::string, std::string>::const_iterator found = pairs.find(key);
    if (found == pairs.end()) {
        return false;
    }
    return parseStrictInt(found->second, out);
}

// 按类型名把一行 A 记录还原成对应的派生对象。
// 这是“从文本恢复对象”的工厂：类型名来自虚函数 typeName()，这里只负责还原数据；
// 各类型的报名规则仍然由派生类的虚函数判断，不受影响。
std::unique_ptr<Activity> createFromFields(const std::vector<std::string>& fields,
                                           std::string& warning) {
    // A|类型|编号|名称|时间|地点|容量|特有字段
    if (fields.size() < 7) {
        warning = "字段不足（应为 A|类型|编号|名称|时间|地点|容量|特有字段）";
        return nullptr;
    }
    const std::string& type = fields[1];
    const std::string& id = fields[2];
    const std::string& name = fields[3];
    const std::string& time = fields[4];
    const std::string& place = fields[5];
    int capacity = 0;
    if (!parseStrictInt(fields[6], capacity)) {
        warning = "容量不是整数：" + fields[6];
        return nullptr;
    }
    const std::string extra = (fields.size() > 7) ? fields[7] : std::string();
    const std::map<std::string, std::string> pairs = parsePairs(extra);

    if (type == "讲座") {
        std::string speaker;
        if (!takeText(pairs, "speaker", speaker)) {
            warning = "讲座记录缺少特有字段 speaker";
            return nullptr;
        }
        return std::unique_ptr<Activity>(
            new Lecture(id, name, time, place, capacity, speaker));
    }
    if (type == "竞赛") {
        std::string requirement;
        int requiredLevel = 0;
        int fee = 0;
        if (!takeText(pairs, "requirement", requirement)) {
            warning = "竞赛记录缺少特有字段 requirement";
            return nullptr;
        }
        if (!takeInt(pairs, "requiredLevel", requiredLevel)) {
            warning = "竞赛记录缺少或无法解析 requiredLevel";
            return nullptr;
        }
        if (!takeInt(pairs, "fee", fee)) {
            warning = "竞赛记录缺少或无法解析 fee";
            return nullptr;
        }
        return std::unique_ptr<Activity>(
            new Competition(id, name, time, place, capacity, requirement, requiredLevel, fee));
    }
    if (type == "体育") {
        std::string sport;
        int fee = 0;
        if (!takeText(pairs, "sport", sport)) {
            warning = "体育记录缺少特有字段 sport";
            return nullptr;
        }
        if (!takeInt(pairs, "fee", fee)) {
            warning = "体育记录缺少或无法解析 fee";
            return nullptr;
        }
        return std::unique_ptr<Activity>(
            new Sport(id, name, time, place, capacity, sport, fee));
    }
    warning = "未知的活动类型：" + type;
    return nullptr;
}

// 保存前检查字段里没有分隔符，否则写出后会被读成别的字段。
void checkWritableField(const std::string& fieldName, const std::string& value) {
    if (value.find(kFieldSeparator) != std::string::npos) {
        throw StorageError(fieldName + " 中包含分隔符 |，无法保存：" + value);
    }
}

struct StagedUser {
    User user;
    std::size_t line = 0;
};

struct StagedActivity {
    std::unique_ptr<Activity> activity;
    std::size_t line = 0;
};

struct StagedRegistration {
    std::string activityId;
    std::string userId;
    std::size_t line = 0;
};

}  // namespace

SaveReport saveAll(const ActivityManager& manager, const std::string& path) {
    SaveReport report;

    std::ofstream out(path.c_str(), std::ios::out | std::ios::trunc);
    if (!out) {
        throw StorageError("无法写入数据文件：" + path + "（路径不可写或所在目录不存在）");
    }

    out << "# CampusActivity 存档 v" << kCurrentVersion << '\n';
    out << "V|" << kCurrentVersion << '\n';

    const std::vector<User>& users = manager.getUsers();
    for (std::size_t i = 0; i < users.size(); ++i) {
        checkWritableField("用户编号", users[i].getId());
        checkWritableField("用户姓名", users[i].getName());
        checkWritableField("联系方式", users[i].getContact());
        out << "U|" << users[i].getId() << '|' << users[i].getName() << '|'
            << users[i].getContact() << '|' << users[i].getLevel() << '\n';
        ++report.users;
    }

    const std::vector<Activity*>& activities = manager.getActivities();
    for (std::size_t i = 0; i < activities.size(); ++i) {
        const Activity& activity = *activities[i];
        checkWritableField("活动编号", activity.getId());
        checkWritableField("活动名称", activity.getName());
        checkWritableField("举办时间", activity.getTime());
        checkWritableField("活动地点", activity.getPlace());

        const std::string extra = activity.storageExtra();
        if (extra.find(kFieldSeparator) != std::string::npos) {
            throw StorageError("活动 " + activity.getId() + " 的特有信息中包含分隔符 |，无法保存。");
        }
        out << "A|" << activity.typeName() << '|' << activity.getId() << '|' << activity.getName()
            << '|' << activity.getTime() << '|' << activity.getPlace() << '|'
            << activity.getCapacity() << '|' << extra << '\n';
        ++report.activities;

        const std::vector<std::string>& registrants = activity.getRegistrants();
        for (std::size_t j = 0; j < registrants.size(); ++j) {
            out << "R|" << activity.getId() << '|' << registrants[j] << '\n';
            ++report.registrations;
        }
    }

    if (!out) {
        throw StorageError("写入数据文件时出错：" + path + "（磁盘已满或文件被占用）");
    }
    return report;
}

LoadReport loadAll(ActivityManager& manager, const std::string& path) {
    LoadReport report;

    std::ifstream in(path.c_str());
    if (!in) {
        // 文件不存在不是错误：提示用户后以空数据继续运行。
        report.fileMissing = true;
        return report;
    }

    std::vector<StagedUser> stagedUsers;
    std::vector<StagedActivity> stagedActivities;
    std::vector<StagedRegistration> stagedRegistrations;

    // 记录一处问题：跳过这一行，并留下带行号的说明。
    const auto skip = [&report](std::size_t lineNo, const std::string& reason) {
        ++report.linesSkipped;
        report.warnings.push_back("第 " + std::to_string(lineNo) + " 行：" + reason);
    };

    bool sawVersion = false;
    int version = 0;
    std::string line;
    std::size_t lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();  // 兼容 Windows 换行
        }
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#') {
            continue;  // 空行与注释行不影响数据
        }

        const std::vector<std::string> fields = splitFields(line);
        const std::string& tag = fields[0];

        if (tag == "V") {
            if (fields.size() < 2 || !parseStrictInt(fields[1], version)) {
                skip(lineNo, "版本行无法解析（应为 V|版本号）");
                continue;
            }
            if (version > kCurrentVersion) {
                throw StorageError("数据文件版本 " + std::to_string(version) + " 高于本程序支持的版本 " +
                                   std::to_string(kCurrentVersion) + "，请升级程序后再读取。");
            }
            sawVersion = true;
            continue;
        }

        if (tag == "U") {
            if (fields.size() < 5) {
                skip(lineNo, "用户记录字段不足（应为 U|编号|姓名|联系方式|等级）");
                continue;
            }
            int level = 0;
            if (!parseStrictInt(fields[4], level)) {
                skip(lineNo, "用户等级不是整数：" + fields[4]);
                continue;
            }
            StagedUser item;
            item.user = User(fields[1], fields[2], fields[3], level);
            item.line = lineNo;
            stagedUsers.push_back(item);
            continue;
        }

        if (tag == "A") {
            std::string warning;
            std::unique_ptr<Activity> activity = createFromFields(fields, warning);
            if (!activity) {
                skip(lineNo, warning);
                continue;
            }
            StagedActivity item;
            item.activity = std::move(activity);
            item.line = lineNo;
            stagedActivities.push_back(std::move(item));
            continue;
        }

        if (tag == "R") {
            if (fields.size() < 3) {
                skip(lineNo, "报名记录字段不足（应为 R|活动编号|用户编号）");
                continue;
            }
            StagedRegistration item;
            item.activityId = fields[1];
            item.userId = fields[2];
            item.line = lineNo;
            stagedRegistrations.push_back(item);
            continue;
        }

        skip(lineNo, "未知的记录类型：" + tag);
    }

    if (in.bad()) {
        throw StorageError("读取数据文件时出错：" + path + "（文件可能已损坏）");
    }
    if (!sawVersion) {
        throw StorageError("数据文件缺少版本行 V|" + std::to_string(kCurrentVersion) +
                           "，无法确认格式。");
    }

    // 全部解析成功后才替换现有数据：中途出错不会留下只有一半的数据。
    manager.clearAll();

    for (std::size_t i = 0; i < stagedUsers.size(); ++i) {
        std::string message;
        if (manager.addUser(stagedUsers[i].user.getId(), stagedUsers[i].user.getName(),
                            stagedUsers[i].user.getContact(), stagedUsers[i].user.getLevel(),
                            message)) {
            ++report.usersLoaded;
        } else {
            skip(stagedUsers[i].line, "用户 " + stagedUsers[i].user.getId() + " 被拒绝 —— " + message);
        }
    }

    for (std::size_t i = 0; i < stagedActivities.size(); ++i) {
        Activity* raw = stagedActivities[i].activity.release();
        const std::string rawId = raw->getId();  // 先取编号：拒绝时要 delete，之后不能再用对象
        std::string message;
        if (manager.addActivity(raw, message)) {
            ++report.activitiesLoaded;
        } else {
            delete raw;  // addActivity 拒绝时所有权仍在这里
            skip(stagedActivities[i].line, "活动 " + rawId + " 被拒绝 —— " + message);
        }
    }

    for (std::size_t i = 0; i < stagedRegistrations.size(); ++i) {
        const StagedRegistration& item = stagedRegistrations[i];
        Activity* activity = manager.findActivity(item.activityId);
        if (activity == nullptr) {
            skip(item.line, "报名记录引用了不存在的活动：" + item.activityId);
            continue;
        }
        if (manager.findUser(item.userId) == nullptr) {
            skip(item.line, "报名记录引用了不存在的用户：" + item.userId);
            continue;
        }
        if (activity->hasRegistrant(item.userId)) {
            skip(item.line, "重复的报名记录：" + item.activityId + " / " + item.userId);
            continue;
        }
        if (activity->isFull()) {
            skip(item.line, "活动 " + item.activityId + " 已满，报名记录被跳过：" + item.userId);
            continue;
        }
        activity->addRegistrant(item.userId);
        ++report.registrationsLoaded;
    }

    return report;
}
