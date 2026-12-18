// ============================================================
// Person.cpp —— 实体层实现
// ============================================================

#include "Person.h"

#include <iomanip>
#include <iostream>

#include "Utils.h"   // 显示宽度对齐工具：中文占 2 列，setw 无法正确对齐

// ---------------- Person ----------------

Person::Person() : id_(""), name_(""), gender_('?') {}

Person::Person(const std::string& id, const std::string& name, char gender)
    : id_(id), name_(name), gender_(gender) {}

Person::~Person() = default;  // 虚析构：通过基类指针释放派生对象时安全

// 公共字段：使用统一网格，姓名再长也不会影响性别列的位置
void Person::display(std::ostream& os) const {
    util::writeFieldPair(os, "姓名:", name_, "性别:", util::genderText(gender_));
}

// ---------------- Student ----------------

Student::Student() : Person(), grade_(""), className_(""), phone_("") {}

Student::Student(const std::string& id, const std::string& name, char gender,
                 const std::string& grade, const std::string& className,
                 const std::string& phone)
    : Person(id, name, gender),
      grade_(grade),
      className_(className),
      phone_(phone) {}

Student::Student(const std::string& id) : Person(id, "", '?') {}

Student::~Student() = default;

void Student::setScore(const std::string& subject, int score) {
    // 抛出对象异常，由界面层捕获并提示，非法成绩不会写入容器
    if (score < 0 || score > 100) throw InvalidScoreException(score);
    scores_[subject] = score;
}

bool Student::removeScore(const std::string& subject) {
    return scores_.erase(subject) > 0;
}

bool Student::getScore(const std::string& subject, int& outScore) const {
    auto it = scores_.find(subject);
    if (it == scores_.end()) return false;
    outScore = it->second;  // 通过引用写出结果
    return true;
}

double Student::total() const {
    double sum = 0.0;
    for (const auto& item : scores_) {
        sum += item.second;
    }
    return sum;
}

double Student::average() const {
    if (scores_.empty()) return 0.0;
    return total() / static_cast<double>(scores_.size());
}

double Student::gradePointAverage() const {
    if (scores_.empty()) return 0.0;
    double sum = 0.0;
    for (const auto& item : scores_) {
        sum += util::gradePoint(item.second);
    }
    return sum / static_cast<double>(scores_.size());
}

// 学生详情：所有字段共用同一网格，手机号等长数据不会挤歪后面的列
void Student::display(std::ostream& os) const {
    util::writeFieldPair(os, "学号:", id_);
    Person::display(os);  // 复用公共字段输出，避免格式重复
    util::writeFieldPair(os, "年级:", grade_, "班级:", className_);
    util::writeFieldPair(os, "联系方式:", phone_.empty() ? "未填写" : phone_,
                         "总分:", util::formatNumber(total(), 2));
    util::writeFieldPair(os, "平均分:", util::formatNumber(average(), 2));
}

std::ostream& operator<<(std::ostream& os, const Student& student) {
    student.display(os);
    return os;
}

// 输入运算符重载：按空白分隔读取学号、姓名、性别、年级、班级、联系方式
std::istream& operator>>(std::istream& is, Student& student) {
    std::string id, name, gender, grade, className, phone;
    if (is >> id >> name >> gender >> grade >> className >> phone) {
        student = Student(id, name, util::genderFromText(gender), grade, className, phone);
    }
    return is;
}

// ---------------- Teacher ----------------

Teacher::Teacher() : Person(), className_(""), title_("班主任") {}

Teacher::Teacher(const std::string& id, const std::string& name, char gender,
                 const std::string& className, const std::string& title)
    : Person(id, name, gender), className_(className), title_(title) {}

Teacher::~Teacher() = default;

// 教师详情：与学生详情使用完全相同的网格
void Teacher::display(std::ostream& os) const {
    util::writeFieldPair(os, "工号:", id_);
    Person::display(os);
    util::writeFieldPair(os, "所辖班级:", className_, "职称:", title_);
}

std::ostream& operator<<(std::ostream& os, const Teacher& teacher) {
    teacher.display(os);
    return os;
}
