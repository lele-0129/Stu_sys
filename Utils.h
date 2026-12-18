#pragma once

// ============================================================
// Utils.h  —— 公共工具层（模板 / 重载 / 通用算法）
// 本文件为头文件实现，保证模板在编译期实例化。
// ============================================================

#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace util {

// ---------- 模板函数 ----------

// 模板：把任意可比较类型的值限制在 [low, high] 区间内
template <typename T>
inline T clampValue(const T& value, const T& low, const T& high) {
    return value < low ? low : (value > high ? high : value);
}

// 模板：按谓词查找容器元素，找到返回元素指针，否则返回 nullptr
// 用尾置返回类型 + decltype 自动推导指针的 const 属性，避免重载二义性
template <typename Container, typename Predicate>
inline auto findIf(Container& c, Predicate pred) -> decltype(std::addressof(*c.begin())) {
    auto it = std::find_if(c.begin(), c.end(), pred);
    return it == c.end() ? nullptr : std::addressof(*it);
}

// 模板：通用排序，比较器由调用者传入（便于成绩升降序切换）
template <typename Container, typename Compare>
inline void sortBy(Container& c, Compare comp) {
    std::sort(c.begin(), c.end(), comp);
}

// 模板：求数值容器的平均值
template <typename T>
inline double mean(const std::vector<T>& values) {
    if (values.empty()) return 0.0;
    double sum = 0.0;
    for (const auto& v : values) {
        sum += static_cast<double>(v);
    }
    return sum / static_cast<double>(values.size());
}

// 万能引用（转发引用）：T&& 配合 std::forward 保留实参的左/右值属性
// 函数模板实参推导：调用时无需写出 T
template <typename T>
inline void printValue(T&& value) {
    std::cout << std::forward<T>(value);
}

// 计数器：演示前缀/后缀 ++ 运算符重载与输出运算符重载
class Counter {
public:
    explicit Counter(int start = 0) : value_(start) {}

    Counter& operator++() {          // 前缀 ++
        ++value_;
        return *this;
    }

    Counter operator++(int) {        // 后缀 ++
        Counter temp(*this);
        ++value_;
        return temp;
    }

    int value() const { return value_; }

    friend std::ostream& operator<<(std::ostream& os, const Counter& counter) {
        os << counter.value_;
        return os;
    }

private:
    int value_;
};

// ---------- 终端显示宽度与表格对齐 ----------

// 判断 Unicode 码点是否为全角字符（中文、全角标点、Emoji 在终端占 2 列）
// 说明：std::setw 按“字符数”计算，中文按 1 个字符算，但终端渲染占 2 列，
// 因此表格必须按“显示宽度”补空格才能真正对齐。
inline bool isWideCodePoint(unsigned int cp) {
    return (cp >= 0x1100 && cp <= 0x115F) ||   // 韩文字母
           cp == 0x2329 || cp == 0x232A ||
           (cp >= 0x2E80 && cp <= 0x303E) ||   // CJK 部首、康熙字典
           (cp >= 0x3040 && cp <= 0xA4CF) ||   // 日文假名、CJK 统一汉字
           (cp >= 0xAC00 && cp <= 0xD7A3) ||   // 韩文音节
           (cp >= 0xF900 && cp <= 0xFAFF) ||   // CJK 兼容汉字
           (cp >= 0xFE10 && cp <= 0xFE19) ||
           (cp >= 0xFE30 && cp <= 0xFE6F) ||
           (cp >= 0xFF00 && cp <= 0xFF60) ||   // 全角字符
           (cp >= 0xFFE0 && cp <= 0xFFE6) ||
           (cp >= 0x1F300 && cp <= 0x1FAFF) || // Emoji
           (cp >= 0x20000 && cp <= 0x3FFFD);   // 扩展汉字
}

// 解码 UTF-8 字符串中 index 位置的一个字符
struct Utf8Char {
    unsigned int codePoint = 0xFFFD;
    std::size_t length = 1;
};

inline Utf8Char decodeUtf8(const std::string& text, std::size_t index) {
    Utf8Char result;
    unsigned char lead = static_cast<unsigned char>(text[index]);
    if (lead < 0x80) {
        result.codePoint = lead;
    } else if ((lead & 0xE0) == 0xC0) {
        result.codePoint = lead & 0x1F;
        result.length = 2;
    } else if ((lead & 0xF0) == 0xE0) {
        result.codePoint = lead & 0x0F;
        result.length = 3;
    } else if ((lead & 0xF8) == 0xF0) {
        result.codePoint = lead & 0x07;
        result.length = 4;
    }

    bool valid = (index + result.length <= text.size());
    for (std::size_t j = 1; valid && j < result.length; ++j) {
        unsigned char next = static_cast<unsigned char>(text[index + j]);
        if ((next & 0xC0) != 0x80) {
            valid = false;
            break;
        }
        result.codePoint = (result.codePoint << 6) | (next & 0x3F);
    }
    if (!valid) {
        result.codePoint = 0xFFFD;  // 非法字节按替换字符处理
        result.length = 1;
    }
    return result;
}

inline std::size_t charDisplayWidth(unsigned int codePoint) {
    return isWideCodePoint(codePoint) ? 2 : 1;
}

// 计算字符串在等宽终端中占用的列数
inline std::size_t displayWidth(const std::string& text) {
    std::size_t width = 0;
    for (std::size_t i = 0; i < text.size();) {
        Utf8Char ch = decodeUtf8(text, i);
        width += charDisplayWidth(ch.codePoint);
        i += ch.length;
    }
    return width;
}

// 左对齐：在右侧补空格，直到占满 width 列
inline std::string padRight(const std::string& text, std::size_t width) {
    std::size_t current = displayWidth(text);
    return current >= width ? text : text + std::string(width - current, ' ');
}

// 右对齐：在左侧补空格（数值列使用，便于比较大小）
inline std::string padLeft(const std::string& text, std::size_t width) {
    std::size_t current = displayWidth(text);
    return current >= width ? text : std::string(width - current, ' ') + text;
}

// 严格占位：单元格固定占 width 列；超长数据截断并加 "..."，绝不挤歪后面的列
inline std::string fitCell(const std::string& text, std::size_t width, bool right = false) {
    std::string value = text;
    if (displayWidth(value) > width) {
        const std::size_t reserve = width >= 3 ? 3 : width;
        const std::size_t limit = width - reserve;
        std::string clipped;
        std::size_t used = 0;
        for (std::size_t i = 0; i < value.size() && used < limit;) {
            Utf8Char ch = decodeUtf8(value, i);
            std::size_t w = charDisplayWidth(ch.codePoint);
            if (used + w > limit) break;
            clipped.append(value, i, ch.length);
            used += w;
            i += ch.length;
        }
        value = clipped + std::string(reserve, '.');
    }
    return right ? padLeft(value, width) : padRight(value, width);
}

// 数值格式化：统一保留固定小数位后再交给右对齐
inline std::string formatNumber(double value, int precision = 1) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(precision) << value;
    return os.str();
}

// 绩点换算（四分制）：用于“个人绩点”统计
inline double gradePoint(int score) {
    if (score >= 90) return 4.0;
    if (score >= 80) return 3.0;
    if (score >= 70) return 2.0;
    if (score >= 60) return 1.0;
    return 0.0;
}

// 编号校验：学号 8 位纯数字，工号 4 位纯数字
inline bool isNumericId(const std::string& text, std::size_t length) {
    if (text.size() != length) return false;
    for (char c : text) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

// 性别显示：统一使用“男 / 女”
inline std::string genderText(char gender) {
    if (gender == 'M' || gender == 'm') return "男";
    if (gender == 'F' || gender == 'f') return "女";
    return "未知";
}

// 性别输入：接受“男/女”或 M/F，存储仍用 M/F 保持数据文件兼容
inline char genderFromText(const std::string& text) {
    if (text == "男" || text == "M" || text == "m") return 'M';
    if (text == "女" || text == "F" || text == "f") return 'F';
    return '?';
}

// 函数重载：与 genderText(char) 构成重载，参数使用 const 引用
inline std::string genderText(const std::string& text) {
    return genderText(genderFromText(text));
}

// ---------------- 详情信息统一网格 ----------------
// 所有“标签: 值”共用同一组列宽：无论哪个字段多长，后面的列始终从固定位置开始
constexpr std::size_t kLabelWidth1 = 16;  // 第一组标签（可容纳“班级总分排名:”）
constexpr std::size_t kValueWidth1 = 24;  // 第一组值（手机号 11 位、班级名 12 列均可容纳）
constexpr std::size_t kLabelWidth2 = 16;  // 第二组标签（可容纳“班级平均分排名:”）
constexpr std::size_t kValueWidth2 = 20;  // 第二组值

// 一行输出两组字段；第二组标签为空时只输出第一组
template <typename Stream>
inline void writeFieldPair(Stream& os,
                           const std::string& label1, const std::string& value1,
                           const std::string& label2 = "", const std::string& value2 = "") {
    os << "  " << fitCell(label1, kLabelWidth1) << fitCell(value1, kValueWidth1);
    if (!label2.empty()) {
        os << "   " << fitCell(label2, kLabelWidth2) << fitCell(value2, kValueWidth2);
    }
    os << '\n';
}

// 通用表格行输出（模板：可写往 cout 或文件流）
// rightFlags 指定哪些列右对齐，未指定的列左对齐；列间固定留 3 列间距
template <typename Stream>
inline void writeRow(Stream& os, const std::vector<std::string>& cells,
                     const std::vector<std::size_t>& widths,
                     const std::vector<bool>& rightFlags = {}) {
    os << ' ';
    for (std::size_t i = 0; i < cells.size(); ++i) {
        bool right = i < rightFlags.size() && rightFlags[i];
        os << fitCell(cells[i], widths[i], right);
        if (i + 1 < cells.size()) os << "   ";
    }
    os << '\n';
}

// 重载：输出到控制台
inline void printRow(const std::vector<std::string>& cells,
                     const std::vector<std::size_t>& widths,
                     const std::vector<bool>& rightFlags = {}) {
    writeRow(std::cout, cells, widths, rightFlags);
}

// ---------- 普通工具函数（含函数重载） ----------

inline std::string trim(const std::string& s) {
    std::size_t begin = 0;
    std::size_t end = s.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(s[begin]))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(begin, end - begin);
}

inline std::vector<std::string> split(const std::string& s, char delimiter) {
    std::vector<std::string> result;
    std::istringstream stream(s);
    std::string item;
    while (std::getline(stream, item, delimiter)) {
        result.push_back(trim(item));
    }
    return result;
}

inline std::string nowString() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#if defined(_MSC_VER)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    std::ostringstream os;
    os << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return os.str();
}

// 用于文件名的时间戳，不含 Windows 文件名非法字符
inline std::string fileStamp() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#if defined(_MSC_VER)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    std::ostringstream os;
    os << std::put_time(&tm, "%Y%m%d_%H%M%S");
    return os.str();
}

// 清理文件名中的非法字符，保证班级名等中文内容可安全用于路径
inline std::string safeFileName(const std::string& name) {
    std::string result = name;
    const std::string forbidden = "\\/:*?\"<>|";
    for (char& c : result) {
        if (forbidden.find(c) != std::string::npos) c = '_';
    }
    return util::trim(result);
}

// 函数重载：分隔线
inline void printLine(char ch, std::size_t count) {
    std::cout << std::string(count, ch) << '\n';
}

inline void printLine(std::size_t count) {
    printLine('-', count);
}

inline void printLine() {
    printLine('-', 60);
}

}  // namespace util
