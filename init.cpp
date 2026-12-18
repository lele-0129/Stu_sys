#include "system.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <codecvt>
#include <cwctype>
#include <fstream>
#include <iomanip>
#include <locale>
#include <set>
#include <stdexcept>

namespace {
constexpr wchar_t FileVersion[] = L"STU-SYS-2";
constexpr wchar_t HexDigits[] = L"0123456789abcdef";
using Salt = std::array<UCHAR, 16>;
using Key = std::array<UCHAR, 32>;

template <std::size_t Size>
std::wstring toHex(const std::array<UCHAR, Size>& bytes)
{
    std::wstring result;
    for (UCHAR byte : bytes) {
        result += HexDigits[byte >> 4];
        result += HexDigits[byte & 15];
    }
    return result;
}

Key deriveKey(const std::wstring& password, Salt& salt)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr,
                                    BCRYPT_ALG_HANDLE_HMAC_FLAG) < 0) {
        throw std::runtime_error("Cannot open the password algorithm");
    }

    Key key{};
    const auto status = BCryptDeriveKeyPBKDF2(
        algorithm, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(password.data())),
        static_cast<ULONG>(password.size() * sizeof(wchar_t)), salt.data(),
        static_cast<ULONG>(salt.size()), 100000, key.data(), static_cast<ULONG>(key.size()), 0);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (status < 0) {
        throw std::runtime_error("Cannot derive the password key");
    }
    return key;
}

bool validHash(const std::wstring& hash)
{
    return hash.size() == 96 && hash.find_first_not_of(HexDigits) == std::wstring::npos;
}

void requireRecord(bool valid)
{
    if (!valid) {
        throw std::runtime_error("Invalid grade book");
    }
}
}

const Account* GradeBook::find(const std::wstring& id) const
{
    const auto found = std::find_if(accounts.begin(), accounts.end(),
                                    [&](const Account& account) { return account.id == id; });
    return found == accounts.end() ? nullptr : &*found;
}

Account* GradeBook::find(const std::wstring& id)
{
    return const_cast<Account*>(static_cast<const GradeBook&>(*this).find(id));
}

std::wstring trim(const std::wstring& text)
{
    const auto first = std::find_if_not(text.begin(), text.end(), [](wchar_t c) { return std::iswspace(c); });
    if (first == text.end()) {
        return {};
    }
    const auto last = std::find_if_not(text.rbegin(), text.rend(), [](wchar_t c) { return std::iswspace(c); });
    return {first, last.base()};
}

const wchar_t* roleName(Role role)
{
    switch (role) {
    case Role::Admin: return L"管理员";
    case Role::Student: return L"学生";
    case Role::Teacher: return L"班主任";
    }
    return L"";
}

std::wstring hashPassword(const std::wstring& password)
{
    Salt salt{};
    if (BCryptGenRandom(nullptr, salt.data(), static_cast<ULONG>(salt.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) {
        throw std::runtime_error("Cannot generate a password salt");
    }
    return toHex(salt) + toHex(deriveKey(password, salt));
}

bool checkPassword(const Account& account, const std::wstring& password)
{
    if (!validHash(account.passwordHash)) {
        return false;
    }
    Salt salt{};
    const std::wstring digits = HexDigits;
    for (std::size_t i = 0; i < salt.size(); ++i) {
        salt[i] = static_cast<UCHAR>(digits.find(account.passwordHash[2 * i]) * 16
                                    + digits.find(account.passwordHash[2 * i + 1]));
    }
    const std::wstring hash = toHex(deriveKey(password, salt));
    unsigned int difference = 0;
    for (std::size_t i = 0; i < hash.size(); ++i) {
        difference |= hash[i] ^ account.passwordHash[i + 2 * salt.size()];
    }
    return difference == 0;
}

void require(bool condition, const Text& message)
{
    if (!condition) {
        throw InputError{message};
    }
}

Text timestamp(bool filename)
{
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t text[40];
    swprintf(text, 40, filename ? L"%04d%02d%02d_%02d%02d%02d_%03d" : L"%04d-%02d-%02d %02d:%02d:%02d",
             now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    return text;
}

void GradeBook::record(const Account& actor, const Text& action)
{
    events.push_back({timestamp(), actor.id, roleName(actor.role), action, actor.created});
}

void GradeBook::record(const Text& accountId, const Text& action)
{
    if (const auto* actor = find(accountId)) {
        record(*actor, action);
    } else {
        events.push_back({timestamp(), accountId, L"未知", action, L""});
    }
}

// 保持 STU-SYS-2 的字段顺序，带空格、引号的日志也能正确读回。
std::wostream& operator<<(std::wostream& out, const Event& event)
{
    return out << std::quoted(event.time) << L' ' << std::quoted(event.id) << L' '
               << std::quoted(event.identity) << L' ' << std::quoted(event.action)
               << L' ' << std::quoted(event.owner);
}

std::wistream& operator>>(std::wistream& in, Event& event)
{
    Event parsed;
    if (in >> std::quoted(parsed.time) >> std::quoted(parsed.id) >> std::quoted(parsed.identity)
           >> std::quoted(parsed.action) >> std::quoted(parsed.owner)) {
        event = std::move(parsed);
    }
    return in;
}

void GradeBook::validate() const
{
    auto field = [](const Text& value) {
        return value.size() <= 64 && value.find_first_of(L"\t\r\n") == Text::npos;
    };
    for (const auto* items : {&groups, &subjects}) {
        std::set<Text> names;
        require(!items->empty(), L"请至少保留一个班级和一门科目。");
        for (const auto& name : *items) {
            require(field(name) && !trim(name).empty() && names.insert(name).second,
                    L"班级和科目名称必须有效且不能重复。");
        }
    }
    std::set<Text> ids;
    for (const auto& a : accounts) {
        require(field(a.id) && !trim(a.id).empty() && ids.insert(a.id).second, L"账号为空、重复或格式错误。");
        require(field(a.name) && !trim(a.name).empty() && field(a.gender) && field(a.year) && field(a.contact),
                L"请检查姓名和档案字段，单项最多 64 个字符，不能包含制表符或换行。");
        require(validHash(a.passwordHash) && (a.id == L"admin") == (a.role == Role::Admin),
                L"账号身份或密码数据无效。");
        if (a.role == Role::Admin) {
            require(!a.disabled, L"管理员账号必须启用。");
        } else {
            require(std::find(groups.begin(), groups.end(), a.group) != groups.end(), L"账号所属班级不存在。");
        }
        require(a.scores.size() == (a.role == Role::Student ? subjects.size() : 0), L"成绩数量与科目不符。");
        for (int value : a.scores) {
            require(value >= MissingScore && value <= MaxScore, L"成绩超出有效范围。");
        }
    }
    require(find(L"admin"), L"缺少管理员账号。");
}

GradeBook readBackup(const fs::path& path)
{
    std::wifstream input(path, std::ios::binary);
    input.imbue(std::locale(std::locale::classic(), new std::codecvt_utf8_utf16<wchar_t>));
    std::wstring version;
    std::size_t subjectCount = 0;
    std::size_t accountCount = 0;
    requireRecord(static_cast<bool>(input >> version >> subjectCount >> accountCount)
                  && (version == FileVersion || version == L"STU-SYS-1") && subjectCount > 0 && accountCount > 0);

    GradeBook book;
    std::size_t eventCount = 0;
    if (version == FileVersion) {
        std::size_t groupCount = 0;
        requireRecord(static_cast<bool>(input >> groupCount >> eventCount));
        book.groups.clear();
        for (std::size_t i = 0; i < groupCount; ++i) {
            Text group;
            requireRecord(static_cast<bool>(input >> std::quoted(group)));
            book.groups.push_back(group);
        }
    }
    for (std::size_t i = 0; i < subjectCount; ++i) {
        std::wstring subject;
        requireRecord(static_cast<bool>(input >> std::quoted(subject)));
        book.subjects.push_back(subject);
    }

    for (std::size_t i = 0; i < accountCount; ++i) {
        Account account{};
        int role = 0;
        requireRecord(static_cast<bool>(input >> role >> std::quoted(account.id)
                           >> std::quoted(account.name) >> account.passwordHash)
                      && role >= 0 && role <= 2);
        account.role = static_cast<Role>(role);
        if (version == FileVersion) {
            requireRecord(static_cast<bool>(input >> std::quoted(account.group) >> std::quoted(account.gender)
                          >> std::quoted(account.year) >> std::quoted(account.contact) >> account.disabled
                          >> std::quoted(account.created)));
        } else if (account.role != Role::Admin) {
            account.group = book.groups.front();
        }
        if (account.role == Role::Student) {
            for (std::size_t subject = 0; subject < subjectCount; ++subject) {
                int score = MissingScore;
                requireRecord(static_cast<bool>(input >> score) && score >= MissingScore && score <= MaxScore);
                account.scores.push_back(score);
            }
        }
        book.accounts.push_back(std::move(account));
    }
    for (std::size_t i = 0; i < eventCount; ++i) {
        Event e;
        requireRecord(static_cast<bool>(input >> e));
        book.events.push_back(std::move(e));
    }
    input >> std::ws;
    requireRecord(input.eof() && !input.bad());
    book.validate();
    return book;
}

GradeBook loadGradeBook(const fs::path& path)
{
    if (fs::exists(path)) {
        auto book = readBackup(path);
        std::ifstream source(path);
        std::string version;
        source >> version;
        if (version == "STU-SYS-1") {
            auto original = path.parent_path() / L"grades-v1.bak";
            if (!fs::exists(original)) {
                fs::copy_file(path, original);
            }
        }
        return book;
    }
    GradeBook book;
    book.subjects = {L"语文", L"数学", L"英语"};
    Account admin{};
    admin.id = L"admin";
    admin.name = L"系统管理员";
    admin.role = Role::Admin;
    admin.passwordHash = hashPassword(L"123456");
    book.accounts.push_back(admin);
    saveGradeBook(book, path);
    return book;
}

void saveGradeBook(const GradeBook& book, const std::filesystem::path& path)
{
    book.validate();
    auto temporary = path;
    temporary += L".tmp";
    try {
        std::wofstream output(temporary, std::ios::binary | std::ios::trunc);
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.imbue(std::locale(std::locale::classic(), new std::codecvt_utf8_utf16<wchar_t>));
        output << FileVersion << L'\n' << book.subjects.size() << L' ' << book.accounts.size()
               << L' ' << book.groups.size() << L' ' << book.events.size() << L'\n';
        for (const auto& group : book.groups) {
            output << std::quoted(group) << L'\n';
        }
        for (const auto& subject : book.subjects) {
            output << std::quoted(subject) << L'\n';
        }
        for (const auto& account : book.accounts) {
            output << static_cast<int>(account.role) << L' ' << std::quoted(account.id) << L' '
                   << std::quoted(account.name) << L' ' << account.passwordHash << L' '
                   << std::quoted(account.group) << L' ' << std::quoted(account.gender) << L' '
                   << std::quoted(account.year) << L' ' << std::quoted(account.contact) << L' '
                   << account.disabled << L' ' << std::quoted(account.created);
            for (int score : account.scores) {
                output << L' ' << score;
            }
            output << L'\n';
        }
        for (const auto& e : book.events) {
            output << e << L'\n';
        }
        output.close();
        if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            throw std::runtime_error("Cannot replace the grade book");
        }
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
}
