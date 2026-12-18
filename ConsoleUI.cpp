// ============================================================
// ConsoleUI.cpp —— 视图层实现
// ============================================================

#include "ConsoleUI.h"

#include <cstdlib>
#include <iostream>
#include <limits>

#include "Utils.h"

namespace ui {

void clear() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void pause() {
    std::cout << "\n按回车键继续...";
    std::cin.clear();
    std::cin.get();  // 缓冲区已由 choose()/input() 清空，一次回车即可继续
}

void banner() {
    // 标题按显示宽度居中，与上下分隔线同宽
    const std::string text = "学生成绩管理系统";
    const std::size_t width = 60;
    const std::size_t left = (width - util::displayWidth(text)) / 2;
    util::printLine('=', width);
    std::cout << std::string(left, ' ') << text << '\n';
    util::printLine('=', width);
}

void title(const std::string& text) {
    std::cout << "\n";
    util::printLine('=', 60);
    std::cout << "  " << text << '\n';
    util::printLine('=', 60);
}

void menu(const std::vector<std::string>& items) {
    // 前缀 ++ 与万能引用模板：++ 自增 Counter，printValue 自动推导实参类型
    util::Counter index;
    for (const auto& item : items) {
        util::printValue("  ");
        util::printValue(++index);
        util::printValue(". " + item);
        util::printValue('\n');
    }
    std::cout << "  0. " << "返回/退出\n";
    util::printLine();
}

int choose(const std::string& prompt, int low, int high) {
    int value = low - 1;
    while (true) {
        std::cout << prompt << ": ";
        if (!(std::cin >> value)) {
            // 输入流已关闭（如重定向输入结束）时直接退出，避免死循环刷屏
            if (std::cin.eof()) return 0;
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cout << "输入无效，请输入 " << low << " ~ " << high << " 之间的数字: ";
            continue;
        }
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        if (value >= low && value <= high) return value;
        std::cout << "输入无效，请输入 " << low << " ~ " << high << " 之间的数字: ";
    }
}

std::string input(const std::string& prompt) {
    std::cout << prompt;
    std::string value;
    std::getline(std::cin, value);
    return util::trim(value);
}

}  // namespace ui
