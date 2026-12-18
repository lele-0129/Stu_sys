#pragma once

// ============================================================
// User.h —— 用户 / 权限层
// 演示：抽象基类、纯虚函数、继承、多态、智能指针工厂、引用参数
// ============================================================

#include <memory>
#include <string>

#include "GradeSystem.h"

class User {
public:
    User(const std::string& username, const std::string& password,
         const std::string& realName, const std::string& bindId);
    virtual ~User() = default;

    bool verify(const std::string& inputPassword) const;

    // 修改密码：同时更新内存中与文件中的账号记录
    bool changePassword(const std::string& oldPassword, const std::string& newPassword,
                        GradeSystem& sys);

    virtual std::string roleName() const = 0;  // 纯虚函数
    virtual void run(GradeSystem& sys) = 0;    // 纯虚函数：各角色菜单入口

protected:
    std::string username_;
    std::string password_;
    std::string realName_;
    std::string bindId_;
};

// ---------- 学生用户：只读权限 ----------
class StudentUser : public User {
public:
    using User::User;
    std::string roleName() const override;
    void run(GradeSystem& sys) override;
};

// ---------- 教师用户：班级业务权限 ----------
class TeacherUser : public User {
public:
    using User::User;
    std::string roleName() const override;
    void run(GradeSystem& sys) override;
};

// ---------- 超级管理员：系统最高权限 ----------
class AdminUser : public User {
public:
    using User::User;
    std::string roleName() const override;
    void run(GradeSystem& sys) override;
};

// 工厂函数：根据账号角色多态创建具体用户对象
std::unique_ptr<User> createUser(const Account& account);
