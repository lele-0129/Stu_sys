#include "permissions.h"

#include <algorithm>

namespace {
class StudentPolicy final : public AccessPolicy {
public:
    const std::vector<Page>& pages() const override
    {
        static const std::vector<Page> tabs{Page::Personal, Page::Security};
        return tabs;
    }

    bool manages(const Account&, const Text&) const override { return false; }
};

class TeacherPolicy final : public AccessPolicy {
public:
    const std::vector<Page>& pages() const override
    {
        static const std::vector<Page> tabs{Page::Grades, Page::Students, Page::Rankings,
                                            Page::Stats, Page::Security};
        return tabs;
    }

    bool manages(const Account& actor, const Text& group) const override
    {
        return actor.group == group;
    }
};

class AdminPolicy final : public AccessPolicy {
public:
    const std::vector<Page>& pages() const override
    {
        static const std::vector<Page> tabs{Page::Accounts, Page::Catalog, Page::Students, Page::Grades,
                                            Page::Rankings, Page::Stats, Page::Security, Page::Audit};
        return tabs;
    }

    bool manages(const Account&, const Text&) const override { return true; }
};
}

bool AccessPolicy::allows(Page page) const
{
    const auto& tabs = pages();
    return std::find(tabs.begin(), tabs.end(), page) != tabs.end();
}

const AccessPolicy& policyFor(Role role)
{
    static const StudentPolicy student;
    static const TeacherPolicy teacher;
    static const AdminPolicy admin;
    switch (role) {
    case Role::Student: return student;
    case Role::Teacher: return teacher;
    case Role::Admin: return admin;
    }
    throw InputError{L"账号身份无效。"};
}

void checkGroup(const Account& actor, const Text& group)
{
    require(!actor.disabled && policyFor(actor.role).manages(actor, group), L"没有该班级的操作权限。");
}

const wchar_t* pageTitle(Page page)
{
    switch (page) {
    case Page::Accounts: return L"师生账号";
    case Page::Catalog: return L"班级与科目";
    case Page::Students: return L"学生档案";
    case Page::Grades: return L"成绩录入";
    case Page::Rankings: return L"成绩排名";
    case Page::Stats: return L"统计图表";
    case Page::Personal: return L"我的成绩";
    case Page::Security: return L"个人账号";
    case Page::Audit: return L"日志与备份";
    }
    throw InputError{L"页面不存在。"};
}
