// ============================================================
// User.cpp —— 用户 / 权限层实现（仅基础功能）
// ============================================================

#include "User.h"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "ConsoleUI.h"
#include "Permission.h"
#include "Utils.h"

namespace {

// 统一表格样式：列宽按终端显示列数计，中文占 2 列，长数据固定截断不挤歪后续列。
const std::vector<std::size_t> kStudentWidths = {8, 12, 12, 8, 20, 10, 10};
const std::vector<bool> kStudentRight = {true, false, false, false, false, true, true};

const std::vector<std::size_t> kRankWidths = {10, 14, 14, 14};
const std::vector<bool> kRankRight = {false, false, false, true};

const std::vector<std::size_t> kStatWidths = {16, 10, 8, 8, 8, 10, 10};
const std::vector<bool> kStatRight = {false, true, true, true, true, true, true};

const std::vector<std::size_t> kTeacherWidths = {12, 12, 8, 22, 14};
const std::vector<bool> kTeacherRight = {false, false, false, false, false};

const std::vector<std::size_t> kAccountWidths = {14, 12, 16, 14, 16, 10};
const std::vector<bool> kAccountRight = {false, false, false, false, false, false};

const std::vector<std::size_t> kScoreWidths = {24, 12};
const std::vector<bool> kScoreRight = {false, true};

std::size_t rowWidth(const std::vector<std::size_t>& widths) {
    std::size_t total = 1;
    for (std::size_t i = 0; i < widths.size(); ++i) {
        total += widths[i];
        if (i + 1 < widths.size()) total += 3;
    }
    return total;
}

void printStudentLine(const Student& student, int index) {
    util::writeRow(std::cout,
                   {std::to_string(index), student.id(), student.name(),
                    util::genderText(student.gender()), student.className(),
                    util::formatNumber(student.total(), 1),
                    util::formatNumber(student.average(), 1)},
                   kStudentWidths, kStudentRight);
}

void printStudentTable(const std::vector<Student>& list) {
    util::writeRow(std::cout, {"序号", "学号", "姓名", "性别", "班级", "总分", "平均分"},
                   kStudentWidths, kStudentRight);
    util::printLine(rowWidth(kStudentWidths));
    util::Counter counter(1);
    for (const auto& s : list) {
        printStudentLine(s, counter++.value());  // 后缀 ++：先取当前序号再自增
    }
    std::cout << "共 " << counter.value() - 1 << " 人\n";
}

void printTeacherTable(const std::vector<Teacher>& list) {
    util::writeRow(std::cout, {"工号", "姓名", "性别", "所辖班级", "职称"},
                   kTeacherWidths, kTeacherRight);
    util::printLine(rowWidth(kTeacherWidths));
    util::Counter counter(1);
    for (const auto& t : list) {
        util::writeRow(std::cout,
                       {t.id(), t.name(), util::genderText(t.gender()),
                        t.className(), t.title()},
                       kTeacherWidths, kTeacherRight);
        ++counter;  // 前缀 ++：直接自增
    }
    if (list.empty()) std::cout << "暂无教师档案。\n";
}

void printAccountTable(const std::vector<Account>& list) {
    auto roleText = [](Role role) -> std::string {
        switch (role) {
            case Role::Admin: return "超级管理员";
            case Role::Teacher: return "教师";
            default: return "学生";
        }
    };
    util::writeRow(std::cout, {"用户名", "密码", "姓名", "绑定ID", "角色", "状态"},
                   kAccountWidths, kAccountRight);
    util::printLine(rowWidth(kAccountWidths));
    for (const auto& a : list) {
        util::writeRow(std::cout,
                       {a.username, a.password, a.realName,
                        a.bindId.empty() ? "-" : a.bindId,
                        roleText(a.role), a.enabled ? "启用" : "禁用"},
                       kAccountWidths, kAccountRight);
    }
}

void printScoreTable(const Student& student, const std::vector<std::string>& subjects) {
    util::writeRow(std::cout, {"科目", "分数"}, kScoreWidths, kScoreRight);
    util::printLine(rowWidth(kScoreWidths));
    for (const auto& subject : subjects) {
        int score = 0;
        util::writeRow(std::cout,
                       {subject, student.getScore(subject, score) ? std::to_string(score)
                                                                 : "未录入"},
                       kScoreWidths, kScoreRight);
    }
    util::writeFieldPair(std::cout, "总分:", util::formatNumber(student.total(), 2),
                         "平均分:", util::formatNumber(student.average(), 2));
}

void printRanking(GradeSystem& sys, const std::string& className,
                  const std::string& subject, bool byAverage, bool ascending) {
    std::vector<const Student*> list;
    for (const auto& s : sys.students()) {
        if (s.className() != className) continue;
        if (!subject.empty()) {
            int score = 0;
            if (!s.getScore(subject, score)) continue;
        }
        list.push_back(&s);
    }

    auto valueOf = [&](const Student* s) -> double {
        if (!subject.empty()) {
            int score = 0;
            s->getScore(subject, score);
            return score;
        }
        return byAverage ? s->average() : s->total();
    };

    util::sortBy(list, [&](const Student* a, const Student* b) {
        return ascending ? valueOf(a) < valueOf(b) : valueOf(a) > valueOf(b);
    });

    if (list.empty()) {
        std::cout << "该班级暂无可排名的成绩数据。\n";
        return;
    }

    const std::string metric = !subject.empty() ? subject : (byAverage ? "平均分" : "总分");
    std::cout << "排序方式: " << metric << "  " << (ascending ? "升序" : "降序") << '\n';
    util::writeRow(std::cout, {"排名", "学号", "姓名", metric}, kRankWidths, kRankRight);
    util::printLine(rowWidth(kRankWidths));
    for (std::size_t i = 0; i < list.size(); ++i) {
        const std::string value = subject.empty()
                                      ? util::formatNumber(valueOf(list[i]), 1)
                                      : std::to_string(static_cast<int>(valueOf(list[i])));
        util::writeRow(std::cout,
                       {std::to_string(i + 1), list[i]->id(), list[i]->name(), value},
                       kRankWidths, kRankRight);
    }
}

void printStatistics(GradeSystem& sys, const std::string& className) {
    const auto stats = sys.classStatistics(className);
    util::printLine();
    util::writeRow(std::cout, {"科目", "平均分", "最高", "最低", "及格", "不及格", "及格率"},
                   kStatWidths, kStatRight);
    util::printLine(rowWidth(kStatWidths));
    for (const auto& st : stats) {
        util::writeRow(std::cout,
                       {st.subject, util::formatNumber(st.average, 2),
                        std::to_string(st.highest), std::to_string(st.lowest),
                        std::to_string(st.passCount), std::to_string(st.failCount),
                        util::formatNumber(st.passRate, 2) + "%"},
                       kStatWidths, kStatRight);
    }
    if (stats.empty()) std::cout << "暂无统计数据。\n";
}

bool requireAction(Role role, Action action, GradeSystem& sys,
                   const std::string& username, const std::string& roleName) {
    if (PermissionGuard::can(role, action)) return true;
    std::cout << "越权操作已被拦截：" << PermissionGuard::actionName(action) << '\n';
    sys.appendLog(username, roleName, "越权拦截: " + PermissionGuard::actionName(action));
    return false;
}

// 0=取消，1=全部科目，2..n=具体科目；"@cancel@" 表示取消，"" 表示全部科目
std::string chooseSubject(const GradeSystem& sys) {
    std::vector<std::string> items = {"全部科目"};
    for (const auto& subject : sys.subjects()) items.push_back(subject);

    std::cout << "  1. 全部科目\n";
    for (std::size_t i = 1; i < items.size(); ++i) {
        std::cout << "  " << (i + 1) << ". " << items[i] << '\n';
    }
    std::cout << "  0. 取消\n";
    util::printLine();

    const int choice = ui::choose("请选择统计范围", 0, static_cast<int>(items.size()));
    if (choice == 0) return "@cancel@";
    if (choice == 1) return "";
    return items[static_cast<std::size_t>(choice - 1)];
}

// 只选择具体科目，不允许“全部科目”
std::string chooseSingleSubject(const GradeSystem& sys) {
    if (sys.subjects().empty()) {
        std::cout << "暂无科目，请联系管理员添加。\n";
        return "@cancel@";
    }
    const int choice = ui::choose("请选择科目(0取消)", 0, static_cast<int>(sys.subjects().size()));
    if (choice == 0) return "@cancel@";
    return sys.subjects()[static_cast<std::size_t>(choice - 1)];
}

int chooseFromList(const std::vector<std::string>& items, const std::string& prompt) {
    if (items.empty()) {
        std::cout << "暂无可选数据。\n";
        return 0;
    }
    ui::menu(items);
    return ui::choose(prompt, 0, static_cast<int>(items.size()));
}

Role roleFromChoice(int choice) {
    if (choice == 3) return Role::Admin;
    if (choice == 2) return Role::Teacher;
    return Role::Student;
}

bool validBind(Role role, const std::string& bindId) {
    if (role == Role::Admin) return bindId.empty();
    return util::isNumericId(bindId, role == Role::Student ? 8 : 4);
}

bool readScore(int& outScore) {
    const std::string text = ui::input("成绩(0-100，输入 q 取消): ");
    if (text == "q" || text == "Q") return false;
    try {
        outScore = std::stoi(text);
        return true;
    } catch (...) {
        std::cout << "成绩必须是数字。\n";
        return false;
    }
}

// 成绩非法时捕获 InvalidScoreException 对象，而不是让异常逸出界面层
bool saveScore(GradeSystem& sys, const std::string& studentId, const std::string& subject) {
    int score = 0;
    if (!readScore(score)) return false;
    try {
        if (sys.setScore(studentId, subject, score)) {
            std::cout << "成绩已保存。\n";
            return true;
        }
        std::cout << "保存失败：学生或科目不存在。\n";
    } catch (const InvalidScoreException& ex) {
        std::cout << "成绩必须在 0-100 之间，当前输入: " << ex.score() << '\n';
    }
    return false;
}

// 通过重载的 operator>> 读取学生基础信息，演示输入运算符重载
bool inputStudentByOperator(Student& outStudent) {
    std::cout << "格式: 学号 姓名 性别(男/女) 年级 班级 联系方式\n";
    const std::string line = ui::input("学生信息: ");
    std::istringstream is(line);
    Student parsed;
    if (!(is >> parsed)) {
        std::cout << "输入格式不正确，添加取消。\n";
        return false;
    }
    if (!util::isNumericId(parsed.id(), 8)) {
        std::cout << "学号必须为 8 位纯数字，添加取消。\n";
        return false;
    }
    outStudent = parsed;
    return true;
}

void printAllData(GradeSystem& sys) {
    ui::title("全部基础数据");
    std::cout << "班级: ";
    for (std::size_t i = 0; i < sys.classes().size(); ++i) {
        std::cout << (i == 0 ? "" : "、") << sys.classes()[i];
    }
    std::cout << "\n科目: ";
    for (std::size_t i = 0; i < sys.subjects().size(); ++i) {
        std::cout << (i == 0 ? "" : "、") << sys.subjects()[i];
    }
    std::cout << "\n\n";
    printTeacherTable(sys.teachers());
    std::cout << '\n';
    printStudentTable(sys.students());
}

// ---------------- 管理员：账号管理 ----------------

void manageAccounts(GradeSystem& sys, const std::string& username,
                    const std::string& roleName) {
    ui::title("账号管理");
    printAccountTable(sys.accounts());
    ui::menu({"新增账号", "删除账号", "修改账号"});
    const int op = ui::choose("请选择", 0, 3);
    if (op == 0) return;

    if (op == 1) {
        Account acc;
        acc.username = ui::input("用户名: ");
        if (acc.username.empty()) {
            std::cout << "用户名不能为空。\n";
        } else if (sys.findAccount(acc.username)) {
            std::cout << "该用户名已存在。\n";
        } else {
            acc.password = ui::input("初始密码: ");
            acc.realName = ui::input("真实姓名: ");
            const int choice = ui::choose("角色(1-学生 2-教师 3-管理员)", 1, 3);
            acc.role = roleFromChoice(choice);
            acc.bindId = ui::input("绑定ID(学生8位/教师4位，管理员留空): ");
            acc.enabled = true;
            if (!validBind(acc.role, acc.bindId)) {
                std::cout << "绑定ID格式不正确，账号未创建。\n";
            } else if (acc.role == Role::Student && !sys.findStudent(acc.bindId)) {
                std::cout << "绑定的学生不存在，账号未创建。\n";
            } else if (acc.role == Role::Teacher && !sys.findTeacher(acc.bindId)) {
                std::cout << "绑定的教师不存在，账号未创建。\n";
            } else if (sys.addAccount(acc)) {
                std::cout << "账号创建成功。\n";
                sys.appendLog(username, roleName, "新增账号 " + acc.username);
            } else {
                std::cout << "账号创建失败。\n";
            }
        }
    } else if (op == 2) {
        const std::string name = ui::input("输入要删除的用户名: ");
        if (!sys.findAccount(name)) {
            std::cout << "账号不存在。\n";
        } else if (name == username) {
            std::cout << "不能删除当前登录的账号。\n";
        } else if (sys.removeAccount(name)) {
            std::cout << "账号已删除。\n";
            sys.appendLog(username, roleName, "删除账号 " + name);
        }
    } else if (op == 3) {
        const std::string name = ui::input("输入要修改的用户名: ");
        Account* acc = sys.findAccount(name);
        if (!acc) {
            std::cout << "账号不存在。\n";
            return;
        }
        const std::string password = ui::input("新密码(回车保持原值): ");
        const std::string realName = ui::input("新姓名(回车保持原值): ");
        const int roleChoice = ui::choose("角色(0保持 1学生 2教师 3管理员)", 0, 3);
        const Role role = roleChoice == 0 ? acc->role : roleFromChoice(roleChoice);
        std::string bindId = ui::input("绑定ID(回车保持原值，管理员留空): ");
        if (bindId.empty()) bindId = acc->bindId;
        const int enabledChoice = ui::choose("状态(0保持 1启用 2禁用)", 0, 2);
        const bool enabled = enabledChoice == 0 ? acc->enabled : enabledChoice == 1;

        if (!validBind(role, bindId)) {
            std::cout << "绑定ID格式不正确，修改取消。\n";
        } else if (role == Role::Student && !sys.findStudent(bindId)) {
            std::cout << "绑定的学生不存在，修改取消。\n";
        } else if (role == Role::Teacher && !sys.findTeacher(bindId)) {
            std::cout << "绑定的教师不存在，修改取消。\n";
        } else if (sys.updateAccount(name, password.empty() ? acc->password : password,
                                     realName.empty() ? acc->realName : realName,
                                     bindId, role, enabled)) {
            std::cout << "账号信息已更新。\n";
            sys.appendLog(username, roleName, "修改账号 " + name);
        } else {
            std::cout << "账号修改失败。\n";
        }
    }
}

// ---------------- 管理员：全量数据管理 ----------------

void manageClasses(GradeSystem& sys, const std::string& username,
                   const std::string& roleName) {
    ui::title("班级管理");
    util::Counter index;
    for (const auto& item : sys.classes()) std::cout << "  " << ++index << ". " << item << '\n';
    ui::menu({"新增班级", "删除班级", "修改班级名称"});
    const int op = ui::choose("请选择", 0, 3);
    if (op == 0) return;

    if (op == 1) {
        const std::string name = ui::input("新班级名称: ");
        std::cout << (sys.addClass(name) ? "班级已新增。\n" : "班级名为空或已存在，新增失败。\n");
        sys.appendLog(username, roleName, "新增班级 " + name);
    } else if (op == 2) {
        const int selected = chooseFromList(sys.classes(), "选择要删除的班级(0返回)");
        if (selected > 0) {
            const std::string name = sys.classes()[static_cast<std::size_t>(selected - 1)];
            if (sys.removeClass(name)) {
                std::cout << "班级已删除，原成员转入“未分配班级”。\n";
                sys.appendLog(username, roleName, "删除班级 " + name);
            }
        }
    } else if (op == 3) {
        const int selected = chooseFromList(sys.classes(), "选择要修改的班级(0返回)");
        if (selected > 0) {
            const std::string oldName = sys.classes()[static_cast<std::size_t>(selected - 1)];
            const std::string newName = ui::input("修改后的班级名称: ");
            if (sys.updateClassName(oldName, newName)) {
                std::cout << "班级名称已更新，师生档案同步修改。\n";
                sys.appendLog(username, roleName, "修改班级 " + oldName + " -> " + newName);
            } else {
                std::cout << "修改失败：名称为空、未变化或已存在。\n";
            }
        }
    }
}

void manageSubjects(GradeSystem& sys, const std::string& username,
                    const std::string& roleName) {
    ui::title("科目管理");
    std::cout << "当前科目: ";
    for (std::size_t i = 0; i < sys.subjects().size(); ++i) {
        std::cout << (i == 0 ? "" : "、") << sys.subjects()[i];
    }
    std::cout << '\n';
    ui::menu({"新增科目", "删除科目", "修改科目名称"});
    const int op = ui::choose("请选择", 0, 3);
    if (op == 0) return;

    if (op == 1) {
        const std::string name = ui::input("新科目名称: ");
        std::cout << (sys.addSubject(name) ? "科目已新增。\n" : "科目为空或已存在，新增失败。\n");
        sys.appendLog(username, roleName, "新增科目 " + name);
    } else if (op == 2) {
        std::cout << "当前科目:\n";
        const int selected = chooseFromList(sys.subjects(), "选择要删除的科目(0返回)");
        if (selected > 0) {
            const std::string name = sys.subjects()[static_cast<std::size_t>(selected - 1)];
            if (sys.removeSubject(name)) {
                std::cout << "科目已删除，相关成绩已清除。\n";
                sys.appendLog(username, roleName, "删除科目 " + name);
            } else {
                std::cout << "删除失败：科目不存在或仅剩一个科目。\n";
            }
        }
    } else if (op == 3) {
        std::cout << "当前科目:\n";
        const int selected = chooseFromList(sys.subjects(), "选择要修改的科目(0返回)");
        if (selected > 0) {
            const std::string oldName = sys.subjects()[static_cast<std::size_t>(selected - 1)];
            const std::string newName = ui::input("修改后的科目名称: ");
            if (sys.updateSubject(oldName, newName)) {
                std::cout << "科目名称已更新，成绩记录同步迁移。\n";
                sys.appendLog(username, roleName, "修改科目 " + oldName + " -> " + newName);
            } else {
                std::cout << "修改失败：名称为空、未变化或已存在。\n";
            }
        }
    }
}

void manageTeachers(GradeSystem& sys, const std::string& username,
                    const std::string& roleName) {
    ui::title("教师管理");
    printTeacherTable(sys.teachers());
    ui::menu({"新增教师", "删除教师", "修改教师信息"});
    const int op = ui::choose("请选择", 0, 3);
    if (op == 0) return;

    if (op == 1) {
        const std::string id = ui::input("工号(4位纯数字): ");
        if (!util::isNumericId(id, 4)) {
            std::cout << "工号必须为 4 位纯数字，新增取消。\n";
        } else if (sys.findTeacher(id)) {
            std::cout << "该工号已存在。\n";
        } else {
            const std::string name = ui::input("姓名: ");
            const std::string genderInput = ui::input("性别(男/女): ");
            const std::string className = ui::input("所辖班级: ");
            const std::string title = ui::input("职称(回车默认班主任): ");
            Teacher teacher(id, name, util::genderFromText(genderInput), className,
                            title.empty() ? "班主任" : title);
            if (sys.addTeacher(teacher)) {
                // 函数重载：string 版本的 genderText 与 char 版本构成重载
                std::cout << "教师已新增: " << name << "（"
                          << util::genderText(genderInput) << "）\n";
                sys.appendLog(username, roleName, "新增教师 " + id);
            }
        }
    } else if (op == 2) {
        const std::string id = ui::input("输入要删除的教师工号: ");
        if (sys.removeTeacher(id)) {
            std::cout << "教师档案已删除，绑定账号同步移除。\n";
            sys.appendLog(username, roleName, "删除教师 " + id);
        } else {
            std::cout << "教师不存在。\n";
        }
    } else if (op == 3) {
        const std::string id = ui::input("输入要修改的教师工号: ");
        Teacher* teacher = sys.findTeacher(id);
        if (!teacher) {
            std::cout << "教师不存在。\n";
            return;
        }
        const std::string name = ui::input("新姓名(回车保持原值): ");
        const std::string gender = ui::input("新性别(男/女，回车保持原值): ");
        const std::string className = ui::input("新所辖班级(回车保持原值): ");
        const std::string title = ui::input("新职称(回车保持原值): ");
        if (sys.updateTeacher(id, name.empty() ? teacher->name() : name,
                              gender.empty() ? teacher->gender() : util::genderFromText(gender),
                              className.empty() ? teacher->className() : className,
                              title.empty() ? teacher->title() : title)) {
            std::cout << "教师信息已更新。\n";
            sys.appendLog(username, roleName, "修改教师 " + id);
        }
    }
}

void manageStudents(GradeSystem& sys, const std::string& username,
                    const std::string& roleName) {
    ui::title("学生管理");
    printStudentTable(sys.students());
    ui::menu({"新增学生", "删除学生", "修改学生信息"});
    const int op = ui::choose("请选择", 0, 3);
    if (op == 0) return;

    if (op == 1) {
        Student student;
        if (!inputStudentByOperator(student)) return;
        if (sys.findStudent(student.id())) {
            std::cout << "该学号已存在。\n";
        } else if (sys.addStudent(student)) {
            std::cout << "学生已新增。\n";
            sys.appendLog(username, roleName, "新增学生 " + student.id());
        }
    } else if (op == 2) {
        const std::string id = ui::input("输入要删除的学生学号: ");
        if (sys.removeStudent(id)) {
            std::cout << "学生档案已删除，绑定账号同步移除。\n";
            sys.appendLog(username, roleName, "删除学生 " + id);
        } else {
            std::cout << "学生不存在。\n";
        }
    } else if (op == 3) {
        const std::string id = ui::input("输入要修改的学生学号: ");
        Student* student = sys.findStudent(id);
        if (!student) {
            std::cout << "学生不存在。\n";
            return;
        }
        const std::string name = ui::input("新姓名(回车保持原值): ");
        const std::string gender = ui::input("新性别(男/女，回车保持原值): ");
        const std::string grade = ui::input("新年级(回车保持原值): ");
        const std::string className = ui::input("新班级(回车保持原值): ");
        const std::string phone = ui::input("新联系方式(回车保持原值): ");
        if (sys.updateStudent(id, name.empty() ? student->name() : name,
                              gender.empty() ? student->gender() : util::genderFromText(gender),
                              grade.empty() ? student->grade() : grade,
                              className.empty() ? student->className() : className,
                              phone.empty() ? student->phone() : phone)) {
            std::cout << "学生信息已更新。\n";
            sys.appendLog(username, roleName, "修改学生 " + id);
        }
    }
}

void manageScores(GradeSystem& sys, const std::string& username,
                  const std::string& roleName) {
    ui::title("成绩管理");
    printStudentTable(sys.students());
    ui::menu({"新增/修改成绩", "删除成绩"});
    const int op = ui::choose("请选择", 0, 2);
    if (op == 0) return;

    const std::string id = ui::input("输入学生学号: ");
    Student* student = sys.findStudent(id);
    if (!student) {
        std::cout << "学生不存在。\n";
        return;
    }
    printScoreTable(*student, sys.subjects());
    const std::string subject = ui::input("输入科目名称: ");
    if (subject.empty()) {
        std::cout << "科目不能为空。\n";
        return;
    }
    if (!util::findIf(sys.subjects(), [&](const std::string& item) { return item == subject; })) {
        std::cout << "科目不存在。\n";
        return;
    }

    if (op == 1) {
        if (saveScore(sys, id, subject)) {
            sys.appendLog(username, roleName, "新增/修改成绩 " + id + " " + subject);
        }
    } else if (sys.removeScore(id, subject)) {
        std::cout << "该科成绩已删除。\n";
        sys.appendLog(username, roleName, "删除成绩 " + id + " " + subject);
    } else {
        std::cout << "该学生未录入此科目成绩。\n";
    }
}

void runFullDataManagement(GradeSystem& sys, const std::string& username,
                           const std::string& roleName) {
    if (!requireAction(Role::Admin, Action::ManageAllData, sys, username, roleName)) return;
    ui::title("全量数据管理");
    ui::menu({"班级管理（新增/删除/修改）", "科目管理（新增/删除/修改）",
              "教师管理（新增/删除/修改）", "学生管理（新增/删除/修改）",
              "成绩管理（新增/删除/修改）", "查看全部数据"});
    const int op = ui::choose("请选择", 0, 6);
    switch (op) {
        case 1: manageClasses(sys, username, roleName); break;
        case 2: manageSubjects(sys, username, roleName); break;
        case 3: manageTeachers(sys, username, roleName); break;
        case 4: manageStudents(sys, username, roleName); break;
        case 5: manageScores(sys, username, roleName); break;
        case 6: printAllData(sys); break;
        default: break;
    }
}

}  // namespace

// ============================================================
// User 基类
// ============================================================

User::User(const std::string& username, const std::string& password,
           const std::string& realName, const std::string& bindId)
    : username_(username), password_(password), realName_(realName), bindId_(bindId) {}

bool User::verify(const std::string& inputPassword) const {
    return inputPassword == password_;
}

bool User::changePassword(const std::string& oldPassword, const std::string& newPassword,
                          GradeSystem& sys) {
    Account* account = sys.findAccount(username_);
    if (!account || account->password != oldPassword || newPassword.empty()) return false;
    account->password = newPassword;
    password_ = newPassword;
    sys.save();
    return true;
}

// ============================================================
// StudentUser —— 学生基础功能
// ============================================================

std::string StudentUser::roleName() const {
    return "学生";
}

void StudentUser::run(GradeSystem& sys) {
    while (true) {
        ui::clear();
        ui::title("学生用户 - " + realName_);
        ui::menu({"查看个人信息", "查询个人成绩", "查看学业排名",
                  "导出个人成绩报表", "修改登录密码", "查看个人登录记录"});
        const int choice = ui::choose("请选择操作", 0, 6);
        std::cout << '\n';

        Student* me = sys.findStudent(bindId_);
        if (!me && choice != 0) {
            std::cout << "未找到您的学籍信息，请联系管理员。\n";
            ui::pause();
            continue;
        }

        switch (choice) {
            case 1:
                if (requireAction(Role::Student, Action::ViewOwnData, sys, username_, roleName())) {
                    std::cout << *me << '\n';
                    sys.appendLog(username_, roleName(), "查看个人信息");
                }
                break;
            case 2:
                printScoreTable(*me, sys.subjects());
                sys.appendLog(username_, roleName(), "查询个人成绩");
                break;
            case 3: {
                util::writeFieldPair(std::cout, "平均绩点:",
                                     util::formatNumber(me->gradePointAverage(), 2));
                util::writeFieldPair(std::cout, "班级总分排名:",
                                     "第 " + std::to_string(sys.classRank(bindId_)) + " 名",
                                     "班级平均分排名:",
                                     "第 " + std::to_string(sys.classAverageRank(bindId_)) + " 名");
                for (const auto& subject : sys.subjects()) {
                    const int rank = sys.classRank(bindId_, subject);
                    util::writeFieldPair(std::cout, subject + " 排名:",
                                         rank > 0 ? "第 " + std::to_string(rank) + " 名" : "未录入");
                }
                sys.appendLog(username_, roleName(), "查看学业排名");
                break;
            }
            case 4: {
                const std::string subject = chooseSubject(sys);
                if (subject == "@cancel@") break;
                sys.exportStudent(bindId_, subject);
                sys.appendLog(username_, roleName(),
                              "导出个人成绩报表: " + (subject.empty() ? "全部科目" : subject));
                break;
            }
            case 5: {
                const std::string oldPwd = ui::input("请输入原密码: ");
                const std::string newPwd = ui::input("请输入新密码: ");
                const bool ok = changePassword(oldPwd, newPwd, sys);
                std::cout << (ok ? "密码修改成功！" : "修改失败：原密码错误或新密码为空。") << '\n';
                sys.appendLog(username_, roleName(), ok ? "修改密码成功" : "修改密码失败");
                break;
            }
            case 6: {
                const auto records = sys.readLogs(username_);
                std::cout << "个人登录与操作记录:\n";
                for (const auto& record : records) std::cout << record << '\n';
                if (records.empty()) std::cout << "暂无记录。\n";
                break;
            }
            case 0:
                sys.save();
                std::cout << "已退出登录，数据已保存。\n";
                return;
            default:
                break;
        }
        ui::pause();
    }
}

// ============================================================
// TeacherUser —— 教师基础功能
// ============================================================

std::string TeacherUser::roleName() const {
    return "教师";
}

void TeacherUser::run(GradeSystem& sys) {
    Teacher* teacher = sys.findTeacher(bindId_);
    if (!teacher) {
        std::cout << "未找到教师档案，请联系管理员。\n";
        ui::pause();
        return;
    }
    const std::string className = teacher->className();

    while (true) {
        ui::clear();
        ui::title("教师用户 - " + realName_ + "  所辖班级: " + className);
        ui::menu({"查看/检索班级学生", "录入或修改成绩", "班级成绩排名",
                  "班级数据统计", "导出班级成绩报表", "修改登录密码"});
        const int choice = ui::choose("请选择操作", 0, 6);
        std::cout << '\n';

        switch (choice) {
            case 1: {
                const std::string keyword = ui::input("输入学号或姓名关键字（直接回车查看全部）: ");
                std::vector<Student> result;
                for (const auto& s : sys.students()) {
                    if (s.className() != className) continue;
                    if (keyword.empty() || s.id().find(keyword) != std::string::npos ||
                        s.name().find(keyword) != std::string::npos) {
                        result.push_back(s);  // 按值拷贝，演示对象拷贝语义
                    }
                }
                printStudentTable(result);
                sys.appendLog(username_, roleName(), "检索班级学生");
                break;
            }
            case 2: {
                if (!requireAction(Role::Teacher, Action::EditScore, sys,
                                   username_, roleName())) break;
                const std::string id = ui::input("请输入学生学号: ");
                std::string reason;
                if (!PermissionGuard::canManageStudent(Role::Teacher, bindId_, sys, id, reason)) {
                    std::cout << reason << "，修改被拒绝。\n";
                    sys.appendLog(username_, roleName(), "越权拦截: 修改成绩 " + id);
                    break;
                }
                Student* s = sys.findStudent(id);
                printScoreTable(*s, sys.subjects());
                const std::string subject = chooseSingleSubject(sys);
                if (subject == "@cancel@") break;
                if (saveScore(sys, id, subject)) {
                    sys.appendLog(username_, roleName(), "录入或修改成绩: " + id + " " + subject);
                }
                break;
            }
            case 3: {
                if (!requireAction(Role::Teacher, Action::ViewRanking, sys,
                                   username_, roleName())) break;
                ui::title("班级排名");
                ui::menu({"总分排名", "平均分排名", "单科排名"});
                const int metric = ui::choose("请选择排名指标", 0, 3);
                if (metric == 0) break;

                std::string subject;
                const bool byAverage = (metric == 2);
                if (metric == 3) subject = chooseSingleSubject(sys);
                if (metric == 3 && subject == "@cancel@") break;

                ui::menu({"降序", "升序"});
                const int order = ui::choose("请选择排序方向", 0, 2);
                if (order == 0) break;
                printRanking(sys, className, subject, byAverage, order == 2);
                sys.appendLog(username_, roleName(), "查看班级排名");
                break;
            }
            case 4:
                if (requireAction(Role::Teacher, Action::ViewStatistics, sys,
                                  username_, roleName())) {
                    printStatistics(sys, className);
                    sys.appendLog(username_, roleName(), "查看班级统计");
                }
                break;
            case 5:
                if (requireAction(Role::Teacher, Action::ExportReport, sys,
                                  username_, roleName())) {
                    sys.exportClass(className);
                    sys.appendLog(username_, roleName(), "导出班级成绩报表");
                }
                break;
            case 6: {
                const std::string oldPwd = ui::input("请输入原密码: ");
                const std::string newPwd = ui::input("请输入新密码: ");
                const bool ok = changePassword(oldPwd, newPwd, sys);
                std::cout << (ok ? "密码修改成功！" : "修改失败：原密码错误。") << '\n';
                sys.appendLog(username_, roleName(), ok ? "修改密码成功" : "修改密码失败");
                break;
            }
            case 0:
                sys.save();
                std::cout << "已退出登录，数据已保存。\n";
                return;
            default:
                break;
        }
        ui::pause();
    }
}

// ============================================================
// AdminUser —— 管理员基础功能
// ============================================================

std::string AdminUser::roleName() const {
    return "超级管理员";
}

void AdminUser::run(GradeSystem& sys) {
    while (true) {
        ui::clear();
        ui::title("超级管理员 - " + realName_);
        ui::menu({"账号管理", "全量数据管理", "查看全部数据", "修改登录密码"});
        const int choice = ui::choose("请选择操作", 0, 4);
        std::cout << '\n';

        switch (choice) {
            case 1:
                if (requireAction(Role::Admin, Action::ManageAccounts, sys,
                                  username_, roleName())) {
                    manageAccounts(sys, username_, roleName());
                }
                break;
            case 2:
                runFullDataManagement(sys, username_, roleName());
                break;
            case 3:
                printAllData(sys);
                break;
            case 4: {
                const std::string oldPwd = ui::input("请输入原密码: ");
                const std::string newPwd = ui::input("请输入新密码: ");
                const bool ok = changePassword(oldPwd, newPwd, sys);
                std::cout << (ok ? "密码修改成功！" : "修改失败：原密码错误。") << '\n';
                sys.appendLog(username_, roleName(), ok ? "修改密码成功" : "修改密码失败");
                break;
            }
            case 0:
                sys.save();
                std::cout << "数据已保存，退出登录。\n";
                return;
            default:
                break;
        }
        ui::pause();
    }
}

// ============================================================
// 工厂函数：多态创建
// ============================================================

std::unique_ptr<User> createUser(const Account& account) {
    switch (account.role) {
        case Role::Admin:
            return std::unique_ptr<User>(new AdminUser(account.username, account.password,
                                                       account.realName, account.bindId));
        case Role::Teacher:
            return std::unique_ptr<User>(new TeacherUser(account.username, account.password,
                                                         account.realName, account.bindId));
        default:
            return std::unique_ptr<User>(new StudentUser(account.username, account.password,
                                                         account.realName, account.bindId));
    }
}
