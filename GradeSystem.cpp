// ============================================================
// GradeSystem.cpp —— 数据 / 业务层实现（仅基础功能）
// ============================================================

#include "GradeSystem.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "Utils.h"

namespace {

const char* kStudentFile = "students.txt";
const char* kTeacherFile = "teachers.txt";
const char* kAccountFile = "accounts.txt";
const char* kClassFile = "classes.txt";
const char* kSubjectFile = "subjects.txt";
const char* kLogFile = "logs.txt";
const char* kUnassignedClass = "未分配班级";

int roleToInt(Role role) {
    return static_cast<int>(role);
}

Role intToRole(int value) {
    switch (value) {
        case 1: return Role::Teacher;
        case 2: return Role::Admin;
        default: return Role::Student;
    }
}

bool validBind(Role role, const std::string& bindId) {
    if (role == Role::Admin) return bindId.empty();
    return util::isNumericId(bindId, role == Role::Student ? 8 : 4);
}

void appendUnique(std::vector<std::string>& list, const std::string& value) {
    const std::string item = util::trim(value);
    if (item.empty()) return;
    if (std::find(list.begin(), list.end(), item) == list.end()) {
        list.push_back(item);
    }
}

bool readLines(const char* file, std::vector<std::string>& out) {
    std::ifstream is(file);
    if (!is.is_open()) return false;
    std::string line;
    while (std::getline(is, line)) {
        line = util::trim(line);
        if (!line.empty()) out.push_back(line);
    }
    return true;
}

std::string scoresToString(const Student& student) {
    std::ostringstream os;
    bool first = true;
    for (const auto& item : student.scores()) {
        if (!first) os << ';';
        os << item.first << ':' << item.second;
        first = false;
    }
    return os.str();
}

void stringToScores(const std::string& text, Student& student) {
    for (const auto& part : util::split(text, ';')) {
        const std::size_t colon = part.find(':');
        if (colon == std::string::npos) continue;
        try {
            const int score = std::stoi(part.substr(colon + 1));
            if (score >= 0 && score <= 100) student.setScore(part.substr(0, colon), score);
        } catch (...) {
            continue;
        }
    }
}

}  // namespace

GradeSystem::GradeSystem() {
    classes_ = {"计算机2301班", "计算机2302班"};
    subjects_ = {"语文", "数学", "英语", "C++程序设计"};
    initDemoData();
    load();
}

GradeSystem::~GradeSystem() {
    save();  // 析构时统一持久化，演示 RAII 与析构函数
}

// ---------------- 初始化演示数据 ----------------

void GradeSystem::initDemoData() {
    std::ifstream check(kStudentFile);
    if (check.good()) return;

    // 学号统一为 8 位纯数字，工号统一为 4 位纯数字
    students_.push_back(Student("00000001", "张明", 'M', "2023级", "计算机2301班", "13800000001"));
    students_.push_back(Student("00000002", "李红", 'F', "2023级", "计算机2301班", "13800000002"));
    students_.push_back(Student("00000003", "王强", 'M', "2023级", "计算机2301班", "13800000003"));
    students_.push_back(Student("00000004", "赵敏", 'F', "2023级", "计算机2302班", "13800000004"));
    students_.push_back(Student("00000005", "陈静", 'F', "2023级", "计算机2302班", "13800000005"));

    const int demoScores[5][4] = {
        {88, 92, 79, 95},
        {75, 81, 90, 86},
        {63, 72, 68, 77},
        {91, 89, 94, 90},
        {58, 66, 71, 62}
    };
    for (std::size_t i = 0; i < students_.size(); ++i) {
        for (std::size_t j = 0; j < subjects_.size(); ++j) {
            students_[i].setScore(subjects_[j], demoScores[i][j]);
        }
    }

    teachers_.push_back(Teacher("0001", "刘老师", 'M', "计算机2301班"));
    teachers_.push_back(Teacher("0002", "周老师", 'F', "计算机2302班"));

    accounts_.push_back({"admin", "123456", "超级管理员", "", Role::Admin, true});
    accounts_.push_back({"teacher", "123456", "刘老师", "0001", Role::Teacher, true});
    accounts_.push_back({"student", "123456", "张明", "00000001", Role::Student, true});

    save();
}

// ---------------- 文件读写 ----------------

void GradeSystem::load() {
    students_.clear();
    teachers_.clear();
    accounts_.clear();
    classes_.clear();

    // 学生：id|name|gender|grade|class|phone|科目:分数;科目:分数
    std::ifstream sf(kStudentFile);
    std::string line;
    while (std::getline(sf, line)) {
        auto fields = util::split(line, '|');
        if (fields.size() < 6) continue;
        Student s(fields[0], fields[1], fields[2].empty() ? '?' : fields[2][0],
                  fields[3], fields[4], fields[5]);
        if (fields.size() >= 7) stringToScores(fields[6], s);
        students_.push_back(s);
    }

    // 教师：id|name|gender|class|title
    std::ifstream tf(kTeacherFile);
    while (std::getline(tf, line)) {
        auto fields = util::split(line, '|');
        if (fields.size() < 4) continue;
        teachers_.push_back(Teacher(fields[0], fields[1],
                                    fields[2].empty() ? '?' : fields[2][0],
                                    fields[3],
                                    fields.size() >= 5 ? fields[4] : "班主任"));
    }

    // 班级：文件不存在时从已有学生/教师档案中推导，兼容旧数据
    if (!readLines(kClassFile, classes_)) {
        for (const auto& s : students_) appendUnique(classes_, s.className());
        for (const auto& t : teachers_) appendUnique(classes_, t.className());
        if (classes_.empty()) {
            appendUnique(classes_, "计算机2301班");
            appendUnique(classes_, "计算机2302班");
        }
    }

    // 科目：文件不存在时保留构造函数的默认科目
    std::vector<std::string> loadedSubjects;
    if (readLines(kSubjectFile, loadedSubjects)) subjects_ = loadedSubjects;

    // 账号：username|password|realName|bindId|role|enabled
    std::ifstream af(kAccountFile);
    while (std::getline(af, line)) {
        auto fields = util::split(line, '|');
        if (fields.size() < 5) continue;
        Account acc;
        acc.username = fields[0];
        acc.password = fields[1];
        acc.realName = fields[2];
        acc.bindId = fields[3];
        try {
            acc.role = intToRole(std::stoi(fields[4]));
        } catch (...) {
            acc.role = Role::Student;
        }
        acc.enabled = fields.size() >= 6 ? fields[5] != "0" : true;
        accounts_.push_back(acc);
    }

    // 账号文件损坏或为空时重建默认账号，避免递归载入
    if (accounts_.empty()) {
        accounts_.push_back({"admin", "123456", "超级管理员", "", Role::Admin, true});
        accounts_.push_back({"teacher", "123456", "刘老师", "0001", Role::Teacher, true});
        accounts_.push_back({"student", "123456", "张明", "00000001", Role::Student, true});
        save();
    }
}

void GradeSystem::save() const {
    std::ofstream sf(kStudentFile, std::ios::trunc);
    for (const auto& s : students_) {
        sf << s.id() << '|' << s.name() << '|' << s.gender() << '|'
           << s.grade() << '|' << s.className() << '|' << s.phone() << '|'
           << scoresToString(s) << '\n';
    }

    std::ofstream tf(kTeacherFile, std::ios::trunc);
    for (const auto& t : teachers_) {
        tf << t.id() << '|' << t.name() << '|' << t.gender() << '|'
           << t.className() << '|' << t.title() << '\n';
    }

    std::ofstream af(kAccountFile, std::ios::trunc);
    for (const auto& a : accounts_) {
        af << a.username << '|' << a.password << '|' << a.realName << '|'
           << a.bindId << '|' << roleToInt(a.role) << '|'
           << (a.enabled ? 1 : 0) << '\n';
    }

    std::ofstream cf(kClassFile, std::ios::trunc);
    for (const auto& item : classes_) cf << item << '\n';

    std::ofstream subjStream(kSubjectFile, std::ios::trunc);
    for (const auto& subject : subjects_) subjStream << subject << '\n';
}

// ---------------- 查找 ----------------

Account* GradeSystem::findAccount(const std::string& username) {
    return util::findIf(accounts_, [&](const Account& a) { return a.username == username; });
}

Student* GradeSystem::findStudent(const std::string& id) {
    return util::findIf(students_, [&](const Student& s) { return s.id() == id; });
}

Teacher* GradeSystem::findTeacher(const std::string& id) {
    return util::findIf(teachers_, [&](const Teacher& t) { return t.id() == id; });
}

const Account* GradeSystem::findAccount(const std::string& username) const {
    return util::findIf(accounts_, [&](const Account& a) { return a.username == username; });
}

const Student* GradeSystem::findStudent(const std::string& id) const {
    return util::findIf(students_, [&](const Student& s) { return s.id() == id; });
}

const Teacher* GradeSystem::findTeacher(const std::string& id) const {
    return util::findIf(teachers_, [&](const Teacher& t) { return t.id() == id; });
}

// ---------------- 学生 / 教师 / 账号 CRUD ----------------

bool GradeSystem::addStudent(const Student& student) {
    if (!util::isNumericId(student.id(), 8)) return false;
    if (findStudent(student.id())) return false;
    students_.push_back(student);
    appendUnique(classes_, student.className());
    save();
    return true;
}

bool GradeSystem::removeStudent(const std::string& id) {
    auto it = util::findIf(students_, [&](const Student& s) { return s.id() == id; });
    if (!it) return false;
    students_.erase(students_.begin() + (it - students_.data()));
    // 同步删除绑定账号，避免留下无学籍的孤立账号
    auto accountIt = std::find_if(accounts_.begin(), accounts_.end(),
                                  [&](const Account& a) {
                                      return a.role == Role::Student && a.bindId == id;
                                  });
    if (accountIt != accounts_.end()) accounts_.erase(accountIt);
    save();
    return true;
}

bool GradeSystem::updateStudent(const std::string& id, const std::string& name, char gender,
                                const std::string& grade, const std::string& className,
                                const std::string& phone) {
    Student* s = findStudent(id);
    if (!s) return false;
    s->setName(name);
    s->setGender(gender);
    s->setGrade(grade);
    s->setClassName(className);
    appendUnique(classes_, className);
    save();
    return true;
}

bool GradeSystem::addTeacher(const Teacher& teacher) {
    if (!util::isNumericId(teacher.id(), 4)) return false;
    if (findTeacher(teacher.id())) return false;
    teachers_.push_back(teacher);
    appendUnique(classes_, teacher.className());
    save();
    return true;
}

bool GradeSystem::removeTeacher(const std::string& id) {
    auto it = util::findIf(teachers_, [&](const Teacher& t) { return t.id() == id; });
    if (!it) return false;
    teachers_.erase(teachers_.begin() + (it - teachers_.data()));
    auto accountIt = std::find_if(accounts_.begin(), accounts_.end(),
                                  [&](const Account& a) {
                                      return a.role == Role::Teacher && a.bindId == id;
                                  });
    if (accountIt != accounts_.end()) accounts_.erase(accountIt);
    save();
    return true;
}

bool GradeSystem::updateTeacher(const std::string& id, const std::string& name, char gender,
                                const std::string& className, const std::string& title) {
    Teacher* t = findTeacher(id);
    if (!t) return false;
    t->setName(name);
    t->setGender(gender);
    t->setClassName(className);
    t->setTitle(title);
    appendUnique(classes_, className);
    save();
    return true;
}

bool GradeSystem::addAccount(const Account& account) {
    if (account.username.empty() || account.password.empty()) return false;
    if (!validBind(account.role, account.bindId)) return false;
    if (findAccount(account.username)) return false;
    if (account.role == Role::Student && !findStudent(account.bindId)) return false;
    if (account.role == Role::Teacher && !findTeacher(account.bindId)) return false;
    accounts_.push_back(account);
    save();
    return true;
}

bool GradeSystem::removeAccount(const std::string& username) {
    auto it = util::findIf(accounts_, [&](const Account& a) { return a.username == username; });
    if (!it) return false;
    accounts_.erase(accounts_.begin() + (it - accounts_.data()));
    save();
    return true;
}

bool GradeSystem::updateAccount(const std::string& username, const std::string& password,
                                const std::string& realName, const std::string& bindId,
                                Role role, bool enabled) {
    Account* acc = findAccount(username);
    if (!acc || password.empty() || !validBind(role, bindId)) return false;
    if (role == Role::Student && !findStudent(bindId)) return false;
    if (role == Role::Teacher && !findTeacher(bindId)) return false;
    acc->password = password;
    acc->realName = realName;
    acc->bindId = bindId;
    acc->role = role;
    acc->enabled = enabled;
    save();
    return true;
}

// ---------------- 班级 CRUD ----------------

bool GradeSystem::addClass(const std::string& className) {
    const std::string name = util::trim(className);
    if (name.empty()) return false;
    if (std::find(classes_.begin(), classes_.end(), name) != classes_.end()) return false;
    classes_.push_back(name);
    save();
    return true;
}

bool GradeSystem::removeClass(const std::string& className) {
    auto it = std::find(classes_.begin(), classes_.end(), className);
    if (it == classes_.end()) return false;
    classes_.erase(it);
    // 班级删除后，原成员转入“未分配班级”，避免档案悬挂
    int moved = 0;
    for (auto& s : students_) {
        if (s.className() == className) {
            s.setClassName(kUnassignedClass);
            ++moved;
        }
    }
    for (auto& t : teachers_) {
        if (t.className() == className) {
            t.setClassName(kUnassignedClass);
            ++moved;
        }
    }
    if (moved > 0) appendUnique(classes_, kUnassignedClass);
    save();
    return true;
}

bool GradeSystem::updateClassName(const std::string& oldName, const std::string& newName) {
    const std::string updated = util::trim(newName);
    if (oldName.empty() || updated.empty() || oldName == updated) return false;
    auto it = std::find(classes_.begin(), classes_.end(), oldName);
    if (it == classes_.end()) return false;
    if (std::find(classes_.begin(), classes_.end(), updated) != classes_.end()) return false;
    *it = updated;
    for (auto& s : students_) {
        if (s.className() == oldName) s.setClassName(updated);
    }
    for (auto& t : teachers_) {
        if (t.className() == oldName) t.setClassName(updated);
    }
    save();
    return true;
}

// ---------------- 科目 CRUD ----------------

bool GradeSystem::addSubject(const std::string& subject) {
    const std::string name = util::trim(subject);
    if (name.empty()) return false;
    if (std::find(subjects_.begin(), subjects_.end(), name) != subjects_.end()) return false;
    subjects_.push_back(name);
    save();
    return true;
}

bool GradeSystem::removeSubject(const std::string& subject) {
    auto it = std::find(subjects_.begin(), subjects_.end(), subject);
    if (it == subjects_.end() || subjects_.size() <= 1) return false;
    subjects_.erase(it);
    for (auto& s : students_) s.removeScore(subject);
    save();
    return true;
}

bool GradeSystem::updateSubject(const std::string& oldName, const std::string& newName) {
    const std::string updated = util::trim(newName);
    if (oldName.empty() || updated.empty() || oldName == updated) return false;
    auto it = std::find(subjects_.begin(), subjects_.end(), oldName);
    if (it == subjects_.end()) return false;
    if (std::find(subjects_.begin(), subjects_.end(), updated) != subjects_.end()) return false;
    *it = updated;
    for (auto& s : students_) {
        int score = 0;
        if (s.getScore(oldName, score)) {
            s.removeScore(oldName);
            s.setScore(updated, score);
        }
    }
    save();
    return true;
}

// ---------------- 成绩 CRUD ----------------

bool GradeSystem::setScore(const std::string& studentId, const std::string& subject, int score) {
    Student* s = findStudent(studentId);
    if (!s) return false;
    if (std::find(subjects_.begin(), subjects_.end(), subject) == subjects_.end()) return false;
    s->setScore(subject, score);  // 非法成绩抛出 InvalidScoreException 对象
    save();
    return true;
}

bool GradeSystem::removeScore(const std::string& studentId, const std::string& subject) {
    Student* s = findStudent(studentId);
    if (!s || !s->removeScore(subject)) return false;
    save();
    return true;
}

// ---------------- 统计与排名 ----------------

std::vector<ClassStat> GradeSystem::classStatistics(const std::string& className) const {
    std::vector<ClassStat> result;
    for (const auto& subject : subjects_) {
        std::vector<int> values;  // 模板函数 mean 将作用于该容器
        for (const auto& s : students_) {
            if (s.className() != className) continue;
            int score = 0;
            if (s.getScore(subject, score)) values.push_back(score);
        }
        if (values.empty()) continue;

        ClassStat stat;
        stat.subject = subject;
        stat.count = static_cast<int>(values.size());
        stat.average = util::mean(values);
        stat.highest = *std::max_element(values.begin(), values.end());
        stat.lowest = *std::min_element(values.begin(), values.end());
        stat.passCount = static_cast<int>(std::count_if(values.begin(), values.end(),
                                                        [](int v) { return v >= 60; }));
        stat.failCount = stat.count - stat.passCount;
        stat.passRate = 100.0 * stat.passCount / stat.count;
        result.push_back(stat);
    }
    return result;
}

int GradeSystem::classRank(const std::string& studentId, const std::string& subject) const {
    const Student* target = findStudent(studentId);
    if (!target) return -1;

    int self = 0;
    if (subject.empty()) {
        self = static_cast<int>(target->total());
    } else if (!target->getScore(subject, self)) {
        return -1;
    }

    int rank = 1;
    for (const auto& s : students_) {
        if (s.className() != target->className()) continue;
        int other = 0;
        if (subject.empty()) {
            other = static_cast<int>(s.total());
        } else if (!s.getScore(subject, other)) {
            continue;
        }
        if (other > self) ++rank;
    }
    return rank;
}

int GradeSystem::classAverageRank(const std::string& studentId) const {
    const Student* target = findStudent(studentId);
    if (!target || target->scores().empty()) return -1;
    const double self = target->average();
    int rank = 1;
    for (const auto& s : students_) {
        if (s.className() != target->className() || s.scores().empty()) continue;
        if (s.average() > self) ++rank;
    }
    return rank;
}

// ---------------- 基础报表导出（个人 / 班级） ----------------

void GradeSystem::exportStudent(const std::string& studentId,
                                const std::string& subject) const {
    const Student* s = findStudent(studentId);
    if (!s) {
        std::cout << "未找到该学生，导出失败。\n";
        return;
    }

    const std::vector<std::string> selected =
        subject.empty() ? subjects_ : std::vector<std::string>{subject};
    double sum = 0.0;
    int count = 0;
    for (const auto& item : selected) {
        int score = 0;
        if (s->getScore(item, score)) {
            sum += score;
            ++count;
        }
    }
    const double total = sum;
    const double average = count == 0 ? 0.0 : sum / count;

    std::filesystem::create_directories("reports");
    std::string filename = "reports/个人成绩报表_" + s->id() + "_" + s->name();
    if (!subject.empty()) filename += "_" + util::safeFileName(subject);
    filename += ".txt";
    std::ofstream os(std::filesystem::u8path(filename), std::ios::trunc);
    if (!os.is_open()) {
        std::cout << "导出失败：无法创建文件 " << filename << '\n';
        return;
    }

    os << "========== 个人成绩报表 ==========\n";
    util::writeFieldPair(os, "导出时间:", util::nowString());
    util::writeFieldPair(os, "学号:", s->id(), "姓名:", s->name());
    util::writeFieldPair(os, "性别:", util::genderText(s->gender()));
    util::writeFieldPair(os, "班级:", s->className(),
                         "筛选:", subject.empty() ? "全部科目" : subject);
    const std::vector<std::size_t> widths = {24, 12};
    const std::vector<bool> rightFlags = {false, true};
    util::writeRow(os, {"科目", "分数"}, widths, rightFlags);
    os << "----------------------------------------\n";
    for (const auto& item : selected) {
        int score = 0;
        util::writeRow(os,
                       {item, s->getScore(item, score) ? std::to_string(score) : "未录入"},
                       widths, rightFlags);
    }
    os << "----------------------------------------\n";
    util::writeFieldPair(os, "总分:", util::formatNumber(total, 2),
                         "平均分:", util::formatNumber(average, 2));
    util::writeFieldPair(os, "平均绩点:", util::formatNumber(s->gradePointAverage(), 2));
    if (subject.empty()) {
        util::writeFieldPair(os, "班级总分排名:", "第 " + std::to_string(classRank(s->id())) + " 名");
        util::writeFieldPair(os, "班级平均分排名:",
                             "第 " + std::to_string(classAverageRank(s->id())) + " 名");
    } else {
        util::writeFieldPair(os, "班级单科排名:",
                             "第 " + std::to_string(classRank(s->id(), subject)) + " 名");
    }
    std::cout << "已导出: " << filename << '\n';
}

void GradeSystem::exportClass(const std::string& className) const {
    std::filesystem::create_directories("reports");
    std::string filename = "reports/班级成绩报表_" + className + ".txt";
    std::ofstream os(std::filesystem::u8path(filename), std::ios::trunc);
    if (!os.is_open()) {
        std::cout << "导出失败：无法创建文件 " << filename << '\n';
        return;
    }
    os << "========== 班级成绩报表 ==========\n";
    util::writeFieldPair(os, "班级:", className, "导出时间:", util::nowString());
    os << "============================================================\n";
    for (const auto& s : students_) {
        if (s.className() != className) continue;
        os << s;  // Student::operator<< 使用统一网格，长数据不挤歪列
        util::writeFieldPair(os, "班级总分排名:",
                             "第 " + std::to_string(classRank(s.id())) + " 名");
        os << '\n';
    }
    os << "---------- 班级统计 ----------\n";
    const std::vector<std::size_t> widths = {16, 10, 8, 8, 8, 10, 10};
    const std::vector<bool> rightFlags = {false, true, true, true, true, true, true};
    util::writeRow(os, {"科目", "平均分", "最高", "最低", "及格", "不及格", "及格率"},
                   widths, rightFlags);
    for (const auto& stat : classStatistics(className)) {
        util::writeRow(os,
                       {stat.subject, util::formatNumber(stat.average, 2),
                        std::to_string(stat.highest), std::to_string(stat.lowest),
                        std::to_string(stat.passCount), std::to_string(stat.failCount),
                        util::formatNumber(stat.passRate, 2) + "%"},
                       widths, rightFlags);
    }
    std::cout << "已导出: " << filename << '\n';
}

// ---------------- 登录与个人操作记录 ----------------

void GradeSystem::appendLog(const std::string& username, const std::string& role,
                            const std::string& action) const {
    std::ofstream os(kLogFile, std::ios::app);
    os << '[' << util::nowString() << "] " << username << " (" << role << ") " << action << '\n';
}

std::vector<std::string> GradeSystem::readLogs(const std::string& username) const {
    std::vector<std::string> lines;
    std::ifstream is(kLogFile);
    std::string line;
    while (std::getline(is, line)) {
        if (username.empty() || line.find(username) != std::string::npos) {
            lines.push_back(line);
        }
    }
    return lines;
}
