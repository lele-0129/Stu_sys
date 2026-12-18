// ============================================================
// Permission.cpp —— 权限控制层实现（仅基础功能）
// ============================================================

#include "Permission.h"

bool PermissionGuard::can(Role role, Action action) {
    switch (action) {
        case Action::ViewOwnData:
        case Action::ChangeOwnPassword:
        case Action::ViewRanking:
        case Action::ExportReport:
        case Action::ViewLoginRecords:
            return true;

        case Action::EditScore:
        case Action::ViewStatistics:
            return role == Role::Teacher || role == Role::Admin;

        case Action::ManageAccounts:
        case Action::ManageAllData:
            return role == Role::Admin;

        default:
            return false;
    }
}

bool PermissionGuard::canManageStudent(Role role, const std::string& teacherId,
                                       const GradeSystem& sys, const std::string& studentId,
                                       std::string& reason) {
    if (!can(role, Action::EditScore)) {
        reason = "当前角色无权管理成绩";
        return false;
    }
    if (role == Role::Admin) return true;

    const Teacher* teacher = sys.findTeacher(teacherId);
    const Student* student = sys.findStudent(studentId);
    if (!teacher) {
        reason = "未找到当前教师的档案";
        return false;
    }
    if (!student) {
        reason = "未找到该学生";
        return false;
    }
    if (teacher->className() != student->className()) {
        reason = "该学生不属于您所辖班级";
        return false;
    }
    return true;
}

std::string PermissionGuard::actionName(Action action) {
    switch (action) {
        case Action::ViewOwnData: return "查看个人数据";
        case Action::ChangeOwnPassword: return "修改登录密码";
        case Action::EditScore: return "录入/修改成绩";
        case Action::ViewRanking: return "查看排名";
        case Action::ViewStatistics: return "班级数据统计";
        case Action::ExportReport: return "导出成绩报表";
        case Action::ViewLoginRecords: return "查看个人登录记录";
        case Action::ManageAccounts: return "账号管理";
        case Action::ManageAllData: return "全量数据管理";
        default: return "未知操作";
    }
}
