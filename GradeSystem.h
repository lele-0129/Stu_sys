#pragma once

// ============================================================
// GradeSystem.h —— 数据 / 业务层（仅基础功能）
// 负责：学生、教师、账号、班级、科目数据的持久化与增删改查
// 演示：vector、引用、const 正确性、模板算法、文件流、析构函数
// ============================================================

#include <string>
#include <vector>

#include "Person.h"

// 角色枚举：三类独立用户
enum class Role {
    Student = 0,
    Teacher = 1,
    Admin = 2
};

// 账号信息
struct Account {
    std::string username;
    std::string password;
    std::string realName;
    std::string bindId;   // 关联的学生学号 / 教师工号，管理员为空
    Role role = Role::Student;
    bool enabled = true;
};

// 单科班级统计数据
struct ClassStat {
    std::string subject;
    int count = 0;
    double average = 0.0;
    int highest = 0;
    int lowest = 0;
    int passCount = 0;
    int failCount = 0;
    double passRate = 0.0;
};

class GradeSystem {
public:
    GradeSystem();
    ~GradeSystem();  // 析构时统一保存数据

    // 持久化
    void load();
    void save() const;

    // 数据访问（引用返回，避免拷贝）
    std::vector<Student>& students() { return students_; }
    std::vector<Teacher>& teachers() { return teachers_; }
    std::vector<Account>& accounts() { return accounts_; }
    std::vector<std::string>& classes() { return classes_; }
    std::vector<std::string>& subjects() { return subjects_; }
    const std::vector<Student>& students() const { return students_; }
    const std::vector<Teacher>& teachers() const { return teachers_; }
    const std::vector<Account>& accounts() const { return accounts_; }
    const std::vector<std::string>& classes() const { return classes_; }
    const std::vector<std::string>& subjects() const { return subjects_; }

    // 查找
    Account* findAccount(const std::string& username);
    Student* findStudent(const std::string& id);
    Teacher* findTeacher(const std::string& id);
    const Account* findAccount(const std::string& username) const;
    const Student* findStudent(const std::string& id) const;
    const Teacher* findTeacher(const std::string& id) const;

    // 学生 / 教师 / 账号 CRUD
    bool addStudent(const Student& student);
    bool removeStudent(const std::string& id);
    bool updateStudent(const std::string& id, const std::string& name, char gender,
                       const std::string& grade, const std::string& className,
                       const std::string& phone);
    bool addTeacher(const Teacher& teacher);
    bool removeTeacher(const std::string& id);
    bool updateTeacher(const std::string& id, const std::string& name, char gender,
                       const std::string& className, const std::string& title);
    bool addAccount(const Account& account);
    bool removeAccount(const std::string& username);
    bool updateAccount(const std::string& username, const std::string& password,
                       const std::string& realName, const std::string& bindId, Role role,
                       bool enabled);

    // 班级 CRUD
    bool addClass(const std::string& className);
    bool removeClass(const std::string& className);
    bool updateClassName(const std::string& oldName, const std::string& newName);

    // 科目 CRUD
    bool addSubject(const std::string& subject);
    bool removeSubject(const std::string& subject);
    bool updateSubject(const std::string& oldName, const std::string& newName);

    // 成绩 CRUD（非法成绩抛出 InvalidScoreException）
    bool setScore(const std::string& studentId, const std::string& subject, int score);
    bool removeScore(const std::string& studentId, const std::string& subject);

    // 统计与排名
    std::vector<ClassStat> classStatistics(const std::string& className) const;
    int classRank(const std::string& studentId, const std::string& subject = "") const;
    int classAverageRank(const std::string& studentId) const;

    // 基础报表导出（个人 / 班级）
    void exportStudent(const std::string& studentId, const std::string& subject = "") const;
    void exportClass(const std::string& className) const;

    // 登录与操作记录（用于学生查看个人登录记录）
    void appendLog(const std::string& username, const std::string& role,
                   const std::string& action) const;
    std::vector<std::string> readLogs(const std::string& username = "") const;

private:
    std::vector<Student> students_;
    std::vector<Teacher> teachers_;
    std::vector<Account> accounts_;
    std::vector<std::string> classes_;
    std::vector<std::string> subjects_;

    void initDemoData();
};
