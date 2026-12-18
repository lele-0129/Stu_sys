#pragma once

// ============================================================
// Permission.h —— 权限控制层（仅基础功能）
// 三类用户的权限在此集中定义，所有敏感操作统一经过本层校验。
// ============================================================

#include <string>

#include "GradeSystem.h"

enum class Action {
    ViewOwnData,
    ChangeOwnPassword,
    EditScore,
    ViewRanking,
    ViewStatistics,
    ExportReport,
    ViewLoginRecords,
    ManageAccounts,
    ManageAllData
};

class PermissionGuard {
public:
    // 判断某角色是否允许执行指定操作
    static bool can(Role role, Action action);

    // 教师只能管理所辖班级学生，管理员不受班级限制
    static bool canManageStudent(Role role, const std::string& teacherId,
                                 const GradeSystem& sys, const std::string& studentId,
                                 std::string& reason);

    static std::string actionName(Action action);
};
