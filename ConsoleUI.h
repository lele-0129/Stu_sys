#pragma once

// ============================================================
// ConsoleUI.h —— 视图层：控制台交互工具
// ============================================================

#include <string>
#include <vector>

namespace ui {

void clear();
void pause();
void banner();
void title(const std::string& text);
void menu(const std::vector<std::string>& items);

// 读取整数，超出 [low, high] 则提示重输
int choose(const std::string& prompt, int low, int high);

std::string input(const std::string& prompt);

}  // namespace ui
