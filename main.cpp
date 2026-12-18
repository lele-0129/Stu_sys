// ============================================================
// main.cpp —— 程序入口
// 演示：多态调用、智能指针、RAII
// ============================================================

#include <cstdlib>
#include <iostream>
#include <memory>

#include "ConsoleUI.h"
#include "GradeSystem.h"
#include "User.h"
#include "Utils.h"

int main() {
#ifdef _WIN32
    // 将 Windows 控制台切换为 UTF-8，保证中文正常显示
    system("chcp 65001 > nul");
#endif

    GradeSystem sys;  // RAII：构造时载入数据

    while (true) {
        ui::clear();
        ui::banner();
        std::cout << "  演示账号: admin / teacher / student，密码均为 123456\n";
        util::printLine();

        std::string username = ui::input("用户名(输入 quit 退出系统): ");
        if (std::cin.eof()) break;  // 输入流结束，安全退出
        if (username == "quit" || username == "0") break;

        std::string password = ui::input("密码: ");

        Account* account = sys.findAccount(username);
        if (!account) {
            std::cout << "账号不存在，请重试。\n";
            ui::pause();
            continue;
        }
        if (!account->enabled) {
            std::cout << "该账号已被禁用，请联系管理员。\n";
            ui::pause();
            continue;
        }

        // 多态创建具体用户对象，由智能指针自动管理生命周期
        std::unique_ptr<User> user = createUser(*account);
        if (!user->verify(password)) {
            std::cout << "密码错误，请重试。\n";
            sys.appendLog(username, user->roleName(), "登录失败");
            ui::pause();
            continue;
        }

        sys.appendLog(username, user->roleName(), "登录成功");

        // 基类指针调用虚函数，运行时绑定到具体角色的 run()
        user->run(sys);

        sys.appendLog(username, user->roleName(), "退出登录");
    }

    sys.save();  // 退出前统一持久化
    std::cout << "\n系统已关闭，数据已保存。\n";
    return 0;
}
