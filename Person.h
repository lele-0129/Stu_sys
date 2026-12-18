#pragma once

// ============================================================
// Person.h —— 实体层：人 / 学生 / 教师
// 演示：类与对象、封装、继承、虚函数多态、函数重载、运算符重载
// ============================================================

#include <exception>
#include <iosfwd>
#include <map>
#include <string>

// 抛出对象的异常：成绩非法时由 Student::setScore 抛出
class InvalidScoreException : public std::exception {
public:
    explicit InvalidScoreException(int score) : score_(score) {}
    int score() const { return score_; }
    const char* what() const noexcept override { return "成绩必须在 0-100 之间"; }

private:
    int score_;
};

class Person {
public:
    Person();
    Person(const std::string& id, const std::string& name, char gender);
    virtual ~Person();  // 显式析构函数，保证派生类析构时多态安全

    // 引用返回，避免拷贝
    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    char gender() const { return gender_; }

    void setName(const std::string& name) { name_ = name; }
    void setGender(char gender) { gender_ = gender; }

    // 虚函数：派生类可重写，通过基类指针/引用调用实现多态
    virtual void display(std::ostream& os) const;

protected:
    std::string id_;
    std::string name_;
    char gender_;
};

// ------------------------------------------------------------

class Student : public Person {
public:
    Student();
    Student(const std::string& id, const std::string& name, char gender,
            const std::string& grade, const std::string& className,
            const std::string& phone = "");
    ~Student() override;

    // 构造函数重载：仅用学号构造（查询占位对象）
    explicit Student(const std::string& id);

    const std::string& grade() const { return grade_; }
    const std::string& className() const { return className_; }
    const std::string& phone() const { return phone_; }

    void setGrade(const std::string& grade) { grade_ = grade; }
    void setClassName(const std::string& className) { className_ = className; }
    void setPhone(const std::string& phone) { phone_ = phone; }

    // 成绩管理
    void setScore(const std::string& subject, int score);
    bool removeScore(const std::string& subject);
    bool getScore(const std::string& subject, int& outScore) const;  // 引用作为输出参数

    double total() const;
    double average() const;
    double gradePointAverage() const;  // 个人平均绩点（四分制）

    // 成员函数重载：const 与非 const 版本
    const std::map<std::string, int>& scores() const { return scores_; }
    std::map<std::string, int>& scores() { return scores_; }

    void display(std::ostream& os) const override;

private:
    std::string grade_;
    std::string className_;
    std::string phone_;
    std::map<std::string, int> scores_;  // 科目 -> 分数
};

// 运算符重载：输出学生详情，输入学生基础信息
std::ostream& operator<<(std::ostream& os, const Student& student);
std::istream& operator>>(std::istream& is, Student& student);

// ------------------------------------------------------------

class Teacher : public Person {
public:
    Teacher();
    Teacher(const std::string& id, const std::string& name, char gender,
            const std::string& className, const std::string& title = "班主任");
    ~Teacher() override;

    const std::string& className() const { return className_; }
    const std::string& title() const { return title_; }

    void setClassName(const std::string& className) { className_ = className; }
    void setTitle(const std::string& title) { title_ = title; }

    void display(std::ostream& os) const override;

private:
    std::string className_;
    std::string title_;
};

std::ostream& operator<<(std::ostream& os, const Teacher& teacher);
