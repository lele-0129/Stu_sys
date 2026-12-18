#pragma once

#include <array>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

enum class Role { Admin, Student, Teacher };

constexpr int MissingScore = -1;
constexpr int MaxScore = 10000; // 成绩按百分之一分存储，排名比较时避免浮点误差。

struct Account {
    std::wstring id;
    std::wstring name;
    Role role = Role::Student;
    std::wstring passwordHash;
    std::vector<int> scores;
    std::wstring group, gender, year, contact;
    bool disabled = false;
    std::wstring created;
};

struct Event {
    std::wstring time, id, identity, action, owner;
};

std::wostream& operator<<(std::wostream& out, const Event& event);
std::wistream& operator>>(std::wistream& in, Event& event);

struct GradeBook {
    std::vector<std::wstring> subjects;
    std::vector<Account> accounts;
    std::vector<std::wstring> groups{L"默认班"};
    std::vector<Event> events;

    const Account* find(const std::wstring& id) const;
    Account* find(const std::wstring& id);
    void validate() const;
    void record(const Account& actor, const std::wstring& action);
    void record(const std::wstring& accountId, const std::wstring& action);
};

using Text = std::wstring;
using Row = std::vector<Text>;
using Table = std::vector<Row>;
namespace fs = std::filesystem;

struct InputError {
    Text message;
};

void require(bool condition, const Text& message);
Text timestamp(bool filename = false);
GradeBook readBackup(const fs::path& path);
fs::path backup(const GradeBook& book, const fs::path& directory);
Table readTable(const fs::path& path);
fs::path exportTable(const Table& rows, const fs::path& directory, const Text& category, Text label);
int importAccounts(GradeBook& book, const Account& actor, const Table& rows);
int importScores(GradeBook& book, const Account& actor, const Text& group, const Table& rows);
void changeCatalog(GradeBook& book, bool subjects, int index, const Text& name, bool remove);

// 排名从 1 开始，每遇到一位成绩更高的同班学生就后移一名。
class Rank {
public:
    int value() const { return place_; }

    Rank& operator++()
    {
        ++place_;
        return *this;
    }

    Rank operator++(int)
    {
        Rank previous = *this;
        ++(*this);
        return previous;
    }

private:
    int place_ = 1;
};

struct Statistics {
    int count = 0, passed = 0, maximum = 0, minimum = MaxScore;
    long long sum = 0;
    std::array<int, 5> bins{};
    Statistics& operator+=(int score);
    Row summary(const Text& subject) const;
};

struct ClassReport {
    Table profiles, scores, rankings, statistics;
    std::vector<Statistics> stats;
    ClassReport(const GradeBook& book, const Account& actor, const Text& group,
                int metric = -2, bool ascending = false, const Text& query = {});
};

Table personalReport(const GradeBook& book, const Account& student, int subject = -1);
Text decimal(double number);

std::wstring trim(const std::wstring& text);
const wchar_t* roleName(Role role);
std::wstring hashPassword(const std::wstring& password);
bool checkPassword(const Account& account, const std::wstring& password);
GradeBook loadGradeBook(const std::filesystem::path& path);
void saveGradeBook(const GradeBook& book, const std::filesystem::path& path);

std::optional<int> parseScore(const std::wstring& text);
std::wstring formatScore(long long score);
std::optional<long long> totalScore(const Account& student);
std::optional<int> subjectRank(const GradeBook& book, const Account& student, std::size_t subject);
std::optional<int> totalRank(const GradeBook& book, const Account& student);
