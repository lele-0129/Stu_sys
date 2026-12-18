#include "system.h"
#include "permissions.h"

#include <algorithm>
#include <codecvt>
#include <locale>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fstream>
#include <set>

namespace {
fs::path newPath(const fs::path& directory, Text label, const Text& extension)
{
    fs::create_directories(directory);
    for (auto& ch : label) {
        if (ch < 32 || Text(L"\\/:*?\"<>|").find(ch) != Text::npos) ch = L'_';
    }
    const Text base = timestamp(true) + L"_" + label;
    fs::path path = directory / (base + extension);
    for (int n = 1; fs::exists(path); ++n) {
        path = directory / (base + L"_" + std::to_wstring(n) + extension);
    }
    return path;
}

Text lineError(std::size_t i)
{
    return L"第 " + std::to_wstring(i + 1) + L" 行，";
}
}

fs::path backup(const GradeBook& book, const fs::path& directory)
{
    auto dest = newPath(directory / L"备份", L"成绩系统", L".bak");
    saveGradeBook(book, dest);
    return dest;
}

fs::path exportTable(const Table& rows, const fs::path& directory, const Text& category, Text label)
{
    auto dest = newPath(directory / L"报表" / category, label, L".txt");
    auto temp = dest;
    temp += L".tmp";
    try {
        std::wofstream out(temp, std::ios::binary);
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out.imbue(std::locale(std::locale::classic(), new std::codecvt_utf8_utf16<wchar_t>));
        out << L'\ufeff';
        for (const auto& row : rows) {
            bool first = true;
            for (const auto& field : row) {
                if (!first) out << '\t';
                first = false;
                out << field;
            }
            out << "\r\n";
        }
        out.close();
        fs::rename(temp, dest);
    } catch (...) {
        std::error_code ignored;
        fs::remove(temp, ignored);
        throw;
    }
    return dest;
}

Table readTable(const fs::path& path)
{
    std::ifstream input(path, std::ios::binary);
    require(input.good(), L"无法打开导入文件。");
    Table table;
    std::string bytes;
    while (std::getline(input, bytes)) {
        if (bytes.empty()) continue;
        require(bytes.size() <= 1024 * 1024, L"导入文件单行过长。");
        const int size = static_cast<int>(bytes.size());
        Text line(size, L'\0');
        int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size, line.data(), size);
        require(length > 0, L"请使用 UTF-8 编码的 TXT 文件。");
        line.resize(length);
        if (table.empty() && !line.empty() && line.front() == 0xfeff) line.erase(0, 1);
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty()) continue;
        require(line.find(L'\0') == Text::npos, L"请使用 UTF-8 编码的 TXT 文件。");
        Row fields;
        std::size_t start = 0;
        while (true) {
            const auto end = line.find(L'\t', start);
            fields.push_back(line.substr(start, end - start));
            if (end == Text::npos) break;
            start = end + 1;
        }
        table.push_back(std::move(fields));
    }
    require(input.eof() && !input.bad() && table.size() > 1, L"请检查文本文件及表头，至少需要一条数据。");
    return table;
}

int importAccounts(GradeBook& book, const Account& actor, const Table& rows)
{
    require(!actor.disabled && policyFor(actor.role).allows(Page::Accounts), L"仅管理员可创建账号。");
    const Row header{L"账号", L"姓名", L"身份", L"班级", L"密码", L"性别", L"年级", L"联系方式"};
    require(rows.size() > 1 && rows[0] == header, L"账号文件表头不符，请参照账号模板。");
    std::set<Text> ids;
    for (const auto& a : book.accounts) ids.insert(a.id);
    std::vector<Account> added;
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const Row& row = rows[i];
        const Text prefix = lineError(i);
        require(row.size() == header.size(), prefix + L"应有 8 列，请保留空列。");
        Account a{};
        a.id = trim(row[0]);
        a.name = trim(row[1]);
        a.group = trim(row[3]);
        a.gender = trim(row[5]);
        a.year = trim(row[6]);
        a.contact = trim(row[7]);
        require(!a.id.empty() && ids.insert(a.id).second, prefix + L"账号为空或重复。");
        require(!a.name.empty() && !trim(row[4]).empty() && row[4].size() <= 128, prefix + L"姓名或密码无效。");
        require(row[2] == L"学生" || row[2] == L"班主任" || row[2] == L"教师", prefix + L"身份应为学生或班主任。");
        require(std::find(book.groups.begin(), book.groups.end(), a.group) != book.groups.end(),
                prefix + L"请先创建对应班级。");
        a.role = row[2] == L"学生" ? Role::Student : Role::Teacher;
        if (a.role == Role::Student) a.scores.assign(book.subjects.size(), MissingScore);
        a.created = timestamp(true) + L"_" + std::to_wstring(i);
        added.push_back(std::move(a));
    }
    for (std::size_t i = 0; i < added.size(); ++i) added[i].passwordHash = hashPassword(rows[i + 1][4]);
    book.accounts.insert(book.accounts.end(), added.begin(), added.end());
    return static_cast<int>(added.size());
}

int importScores(GradeBook& book, const Account& actor, const Text& group, const Table& rows)
{
    checkGroup(actor, group);
    require(rows.size() > 1 && rows[0].size() > 1 && rows[0][0] == L"学号", L"首列应为学号，请参照成绩模板。");
    const auto& header = rows[0];
    const std::size_t first = header[1] == L"姓名" ? 2 : 1;
    require(header.size() > first, L"请至少填写一门科目。");
    std::vector<std::size_t> columns;
    for (std::size_t i = first; i < header.size(); ++i) {
        auto it = std::find(book.subjects.begin(), book.subjects.end(), header[i]);
        require(it != book.subjects.end(), L"找不到科目“" + header[i] + L"”。");
        const std::size_t index = it - book.subjects.begin();
        require(std::find(columns.begin(), columns.end(), index) == columns.end(), L"科目重复。");
        columns.push_back(index);
    }
    struct Change { Account* account; std::size_t subject; int value; };
    std::vector<Change> changes;
    std::set<Text> seen;
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const Row& row = rows[i];
        const Text prefix = lineError(i);
        require(row.size() == header.size(), prefix + L"列数与表头不符。");
        auto* a = book.find(trim(row[0]));
        require(a && a->role == Role::Student && a->group == group, prefix + L"学号不属于当前班级。");
        require(seen.insert(a->id).second, prefix + L"学号重复。");
        require(first == 1 || trim(row[1]) == a->name, prefix + L"姓名与学号不符。");
        for (std::size_t j = first; j < row.size(); ++j) {
            const Text value = trim(row[j]);
            if (value.empty() || value == L"未录入") continue;
            auto score = parseScore(value);
            require(score.has_value(), prefix + header[j] + L"成绩无效。");
            changes.push_back({a, columns[j - first], *score});
        }
    }
    require(!changes.empty(), L"文件中没有可录入的成绩。");
    for (const auto& change : changes) change.account->scores[change.subject] = change.value;
    return static_cast<int>(changes.size());
}

void changeCatalog(GradeBook& book, bool subjects, int index, const Text& name, bool remove)
{
    auto& items = subjects ? book.subjects : book.groups;
    const bool adding = index < 0;
    require(index < static_cast<int>(items.size()) && !(remove && adding), L"请先选择项目。");
    if (remove) {
        require(items.size() > 1, L"请至少保留一个班级和一门科目。");
        if (!subjects) {
            for (const auto& a : book.accounts) {
                require(a.group != items[index], L"请先将班内学生和班主任转到其他班级。");
            }
        }
        items.erase(items.begin() + index);
    } else {
        require(!name.empty() && std::find(items.begin(), items.end(), name) == items.end(),
                L"请输入新的名称，不能留空或重复。");
        if (adding) items.push_back(name);
        else {
            if (!subjects) {
                for (auto& a : book.accounts) if (a.group == items[index]) a.group = name;
            }
            items[index] = name;
        }
    }
    if (subjects) {
        for (auto& a : book.accounts) {
            if (a.role != Role::Student) continue;
            if (adding) a.scores.push_back(MissingScore);
            if (remove) a.scores.erase(a.scores.begin() + index);
        }
    }
}
