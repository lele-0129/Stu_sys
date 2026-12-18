#include "system.h"

#include <algorithm>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace {
bool isDigit(wchar_t character)
{
    return character >= L'0' && character <= L'9';
}

template <typename ScoreFor>
std::optional<int> rankBy(const GradeBook& book, const Account& student, ScoreFor scoreFor)
{
    const auto ownScore = scoreFor(student);
    if (!ownScore) {
        return std::nullopt;
    }
    int rank = 1;
    for (const auto& account : book.accounts) {
        if (account.role != Role::Student || account.group != student.group) {
            continue;
        }
        const auto score = scoreFor(account);
        if (score && *score > *ownScore) {
            ++rank;
        }
    }
    return rank;
}
}

std::optional<int> parseScore(const std::wstring& text)
{
    const auto value = trim(text);
    std::size_t position = 0;
    int whole = 0;
    while (position < value.size() && isDigit(value[position])) {
        whole = whole * 10 + (value[position++] - L'0');
        if (whole > 100) {
            return std::nullopt;
        }
    }
    if (position == 0) {
        return std::nullopt;
    }

    int score = whole * 100;
    if (position < value.size() && value[position] == L'.') {
        ++position;
        if (position == value.size() || !isDigit(value[position])) {
            return std::nullopt;
        }
        score += (value[position++] - L'0') * 10;
        if (position < value.size() && isDigit(value[position])) {
            score += value[position++] - L'0';
        }
    }
    if (position != value.size() || score > MaxScore) {
        return std::nullopt;
    }
    return score;
}

std::wstring formatScore(long long score)
{
    if (score == MissingScore) {
        return L"未录入";
    }
    auto text = std::to_wstring(score / 100);
    const int fraction = score % 100;
    if (fraction != 0) {
        text += L"." + std::to_wstring(fraction / 10);
        if (fraction % 10 != 0) {
            text += std::to_wstring(fraction % 10);
        }
    }
    return text;
}

std::optional<long long> totalScore(const Account& student)
{
    for (int score : student.scores) {
        if (score == MissingScore) {
            return std::nullopt;
        }
    }
    return std::accumulate(student.scores.begin(), student.scores.end(), 0LL);
}

std::optional<int> subjectRank(const GradeBook& book, const Account& student, std::size_t subject)
{
    return rankBy(book, student, [subject](const Account& account) -> std::optional<int> {
        const int score = account.scores[subject];
        return score == MissingScore ? std::nullopt : std::optional<int>{score};
    });
}

std::optional<int> totalRank(const GradeBook& book, const Account& student)
{
    return rankBy(book, student, totalScore);
}

Text decimal(double number)
{
    std::wostringstream out;
    out << std::fixed << std::setprecision(2) << number;
    return out.str();
}

namespace {
Text rankText(std::optional<int> rank)
{
    return rank ? std::to_wstring(*rank) : L"—";
}

double points(int score)
{
    if (score < 6000) return 0;
    return std::min(4.0, (score - 5000) / 1000.0);
}

struct Summary {
    int count = 0;
    long long sum = 0;
    double gpa = 0;

    explicit Summary(const Account& student)
    {
        for (int score : student.scores) {
            if (score == MissingScore) continue;
            ++count;
            sum += score;
            gpa += points(score);
        }
    }

    Text total() const { return count ? formatScore(sum) : L"—"; }
    Text average() const { return count ? decimal(sum / (100.0 * count)) : L"—"; }
    Text credit() const { return count ? decimal(gpa / count) : L"—"; }
};
}

Table personalReport(const GradeBook& book, const Account& student, int subject)
{
    require(student.role == Role::Student, L"仅学生可查看个人成绩。");
    Table result{{L"科目", L"成绩", L"班级排名", L"绩点"}};
    for (int i = 0; i < static_cast<int>(book.subjects.size()); ++i) {
        if (subject != -1 && subject != i) continue;
        int score = student.scores[i];
        result.push_back({book.subjects[i], formatScore(score), rankText(subjectRank(book, student, i)),
                          score == MissingScore ? L"—" : decimal(points(score))});
    }
    if (subject == -1) {
        Summary summary(student);
        Text rank = rankText(totalRank(book, student));
        result.push_back({L"总分", summary.total(), rank, L""});
        result.push_back({L"平均分", summary.average(), rank, summary.credit()});
    }
    return result;
}

void Statistics::add(int score)
{
    if (score == MissingScore) return;
    ++count;
    sum += score;
    maximum = std::max(maximum, score);
    minimum = std::min(minimum, score);
    if (score >= 6000) ++passed;
    const int bin = std::clamp(score / 1000 - 5, 0, 4);
    ++bins[bin];
}

Row Statistics::summary(const Text& subject) const
{
    Row result{subject, std::to_wstring(count), count ? decimal(sum / (100.0 * count)) : L"—",
               count ? formatScore(maximum) : L"—", count ? formatScore(minimum) : L"—",
               std::to_wstring(passed), std::to_wstring(count - passed),
               count ? decimal(passed * 100.0 / count) + L"%" : L"—"};
    for (int n : bins) result.push_back(std::to_wstring(n));
    return result;
}

void checkGroup(const Account& actor, const Text& group)
{
    require(!actor.disabled && (actor.role == Role::Admin ||
            (actor.role == Role::Teacher && actor.group == group)), L"没有该班级的操作权限。");
}

ClassReport::ClassReport(const GradeBook& book, const Account& actor, const Text& group,
                         int metric, bool ascending, const Text& query)
{
    checkGroup(actor, group);
    const int n = static_cast<int>(book.subjects.size());
    require(metric >= -2 && metric < n, L"请选择有效的排名项目。");
    profiles = {{L"学号", L"姓名", L"性别", L"年级", L"班级", L"联系方式"}};
    scores = {{L"学号", L"姓名"}};
    rankings = {{L"学号", L"姓名", L"总分", L"总分排名", L"平均分", L"均分排名", L"绩点"}};
    statistics = {{L"科目", L"已录", L"平均分", L"最高分", L"最低分", L"及格", L"不及格",
                   L"及格率", L"<60", L"60–69", L"70–79", L"80–89", L"90–100"}};
    stats.resize(n);
    for (const auto& subject : book.subjects) {
        scores.front().push_back(subject);
        rankings.front().push_back(subject);
        rankings.front().push_back(subject + L"排名");
    }

    // 每科和总分各排序一次。排名以全班为准，检索只筛选最后显示的行。
    std::vector<std::vector<long long>> ordered(n + 1);
    std::vector<const Account*> students;
    for (const auto& a : book.accounts) {
        if (a.role != Role::Student || a.group != group) continue;
        for (int i = 0; i < n; ++i) {
            stats[i].add(a.scores[i]);
            if (a.scores[i] != MissingScore) ordered[i].push_back(a.scores[i]);
        }
        if (auto total = totalScore(a)) ordered[n].push_back(*total);
        if (a.id.find(query) != Text::npos || a.name.find(query) != Text::npos ||
            a.contact.find(query) != Text::npos || a.year.find(query) != Text::npos) {
            students.push_back(&a);
        }
    }
    for (auto& values : ordered) std::sort(values.begin(), values.end(), std::greater<>());
    auto rank = [&](int column, long long score) -> Text {
        if (score == MissingScore) return L"—";
        const auto& values = ordered[column];
        auto pos = std::lower_bound(values.begin(), values.end(), score, std::greater<>());
        return std::to_wstring(pos - values.begin() + 1);
    };
    // 全科录齐时，科目数相同，平均分与总分的排序一致。
    auto key = [&](const Account* a) -> long long {
        return metric < 0 ? totalScore(*a).value_or(MissingScore) : a->scores[metric];
    };
    std::stable_sort(students.begin(), students.end(), [&](const Account* a, const Account* b) {
        const auto x = key(a), y = key(b);
        if (x == MissingScore || y == MissingScore) return x > y;
        return ascending ? x < y : x > y;
    });
    for (const auto* a : students) {
        profiles.push_back({a->id, a->name, a->gender, a->year, a->group, a->contact});
        Row marks{a->id, a->name};
        const Summary summary(*a);
        const Text place = rank(n, totalScore(*a).value_or(MissingScore));
        Row places{a->id, a->name, summary.total(), place, summary.average(), place, summary.credit()};
        for (int i = 0; i < n; ++i) {
            marks.push_back(formatScore(a->scores[i]));
            places.push_back(marks.back());
            places.push_back(rank(i, a->scores[i]));
        }
        scores.push_back(std::move(marks));
        rankings.push_back(std::move(places));
    }
    for (int i = 0; i < n; ++i) statistics.push_back(stats[i].summary(book.subjects[i]));
}
