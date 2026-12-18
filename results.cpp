#include "app.h"

#include <algorithm>

void App::gradesPage()
{
    searchBar(L"学号或姓名");
    ClassReport report(book_, me(), group_, -2, false, query_);
    grid(report.scores, 148, 256, {145, 130});
    label(L"匹配 " + std::to_wstring(rowIds_.size()) + L" 人", 706, 111, 160);
    selectedStudent_ = label(L"请先选择一名学生。", 24, 421, 295);
    subject_ = combo(book_.subjects, 320, 415, 160, subjectIndex_, [this] {
        subjectIndex_ = choice(subject_);
        fillScore();
    });
    score_ = edit(492, 415, 114, 16);
    saveButton_ = button(L"保存成绩", 618, 414, 120, [this] { saveScore(false); });
    clearButton_ = button(L"清除成绩", 750, 414, 130, [this] { saveScore(true); });
    selection_ = [this] { fillScore(); };
    fillScore();
    label(L"成绩为 0 到 100，最多两位小数。按模板导入，空白单元格会跳过。", 24, 465, 850);
    button(L"导出成绩模板", 24, 516, 165, [this] {
        auto blank = ClassReport(book_, me(), group_).scores;
        for (std::size_t i = 1; i < blank.size(); ++i) {
            std::fill(blank[i].begin() + 2, blank[i].end(), L"");
        }
        exportRows(blank, L"模板", group_ + L"_成绩模板");
    });
    button(L"批量导入成绩", 202, 516, 165, [this] { importFile(false); });
    button(L"导出全科成绩单", 380, 516, 179, [this] {
        exportRows(ClassReport(book_, me(), group_).scores, L"全科成绩单", group_);
    });
    button(L"导出本班全部报表", 660, 516, 220, [this] { exportClass(); });
}

void App::fillScore()
{
    const auto* a = selected();
    Text text = a ? a->name + L"（" + a->id + L"）" : L"请先选择一名学生。";
    SetWindowTextW(selectedStudent_, text.c_str());
    int score = a ? a->scores.at(subjectIndex_) : MissingScore;
    SetWindowTextW(score_, score == MissingScore ? L"" : formatScore(score).c_str());
    EnableWindow(score_, a != nullptr);
    EnableWindow(saveButton_, a != nullptr);
    EnableWindow(clearButton_, a && score != MissingScore);
}

void App::saveScore(bool clear)
{
    const auto* a = selected();
    require(a && a->role == Role::Student && a->group == group_, L"请选择本班学生。");
    checkGroup(me(), a->group);
    auto value = clear ? std::optional<int>(MissingScore) : parseScore(getText(score_));
    require(value.has_value(), L"成绩应为 0 到 100，最多两位小数。");
    const auto id = a->id;
    const Text target = a->name + L"（" + id + L"） " + book_.subjects.at(subjectIndex_);
    if (clear && !confirm(L"确定清除 " + target + L" 的成绩？")) return;
    GradeBook updated = book_;
    updated.find(id)->scores.at(subjectIndex_) = *value;
    commit(std::move(updated), L"更新成绩 " + target + L" " + formatScore(*value));
    showPage(L"已保存 " + target + L"   " + formatScore(*value));
    auto it = std::find(rowIds_.begin(), rowIds_.end(), id);
    if (it != rowIds_.end()) {
        int index = static_cast<int>(it - rowIds_.begin());
        ListView_SetItemState(list_, index, LVIS_SELECTED, LVIS_SELECTED);
        ListView_EnsureVisible(list_, index, FALSE);
    }
}

void App::exportClass()
{
    ClassReport report(book_, me(), group_, metric_, ascending_);
    const auto root = path_.parent_path();
    std::vector<fs::path> files;
    try {
        files.push_back(exportTable(report.profiles, root, L"学生档案", group_));
        files.push_back(exportTable(report.scores, root, L"全科成绩单", group_));
        files.push_back(exportTable(report.rankings, root, L"排名表", group_));
        files.push_back(exportTable(report.statistics, root, L"统计报表", group_));
        audit(L"批量导出班级档案、成绩、排名和统计 " + group_);
    } catch (...) {
        std::error_code ignored;
        for (const auto& file : files) fs::remove(file, ignored);
        throw;
    }
    message(L"已按类别导出四份报表到\n" + (root / L"报表").wstring());
}

void App::rankingsPage()
{
    Row choices{L"总分", L"平均分"};
    choices.insert(choices.end(), book_.subjects.begin(), book_.subjects.end());
    label(L"排序项目", 24, 113, 83);
    metricPicker_ = combo(choices, 110, 106, 203, metric_ + 2, [this] {
        metric_ = choice(metricPicker_) - 2;
        refreshRanking();
    });
    button(ascending_ ? L"升序 ↑" : L"降序 ↓", 330, 105, 105, [this] {
        ascending_ = !ascending_;
        refreshRanking();
    });
    button(L"刷新排名", 447, 105, 122, [this] { refreshRanking(); });
    button(L"导出排名表", 710, 105, 170, [this] {
        exportRows(ClassReport(book_, me(), group_, metric_, ascending_).rankings, L"排名表", group_);
    });
    auto ranks = ClassReport(book_, me(), group_, metric_, ascending_).rankings;
    if (metric_ >= 0) {
        for (auto& row : ranks) {
            auto start = row.begin() + 7 + metric_ * 2;
            std::rotate(row.begin() + 2, start, start + 2);
        }
    }
    grid(ranks, 153, 354, {120, 120});
    label(L"同分并列。总分、均分和绩点按已录科目计算，录齐后参与综合排名。缺成绩的学生排在最后。", 24, 529, 850);
}

void App::refreshRanking()
{
    audit(L"刷新排名 " + group_ + L" " + getText(metricPicker_) + (ascending_ ? L" 升序" : L" 降序"));
    showPage();
}

void App::statsPage()
{
    ClassReport report(book_, me(), group_);
    grid(report.statistics, 109, 146, {150, 76, 95, 95, 95, 78, 95, 112});
    ListView_SetItemState(list_, subjectIndex_, LVIS_SELECTED, LVIS_SELECTED);
    ListView_EnsureVisible(list_, subjectIndex_, FALSE);
    selection_ = [this] {
        int index = ListView_GetNextItem(list_, -1, LVNI_SELECTED);
        if (index < 0 || index == subjectIndex_) return;
        audit(L"查看统计图 " + group_ + L" " + book_.subjects.at(index));
        subjectIndex_ = index;
        SendMessageW(subject_, CB_SETCURSEL, index, 0);
        InvalidateRect(chart_, nullptr, TRUE);
    };
    label(L"图表科目", 24, 277, 84);
    subject_ = combo(book_.subjects, 110, 270, 211, subjectIndex_, [this] {
        const int index = choice(subject_);
        ListView_SetItemState(list_, index, LVIS_SELECTED, LVIS_SELECTED);
        ListView_EnsureVisible(list_, index, FALSE);
    });
    label(L"及格线为 60 分，未录入成绩不计入统计。", 341, 276, 360);
    button(L"导出统计报表", 725, 269, 155, [this] {
        exportRows(ClassReport(book_, me(), group_).statistics, L"统计报表", group_);
    });
    stats_ = std::move(report.stats);
    chart_ = addControl(L"STATIC", L"", 24, 319, 856, 240, SS_OWNERDRAW);
}

void App::personalPage()
{
    const auto& a = me();
    label(L"姓名   " + a.name + L"       学号   " + a.id + L"       性别   " + a.gender, 24, 109, 850);
    label(L"年级   " + a.year + L"       班级   " + a.group + L"       联系方式   " + a.contact, 24, 143, 850);
    Row subjects{L"全部成绩"};
    subjects.insert(subjects.end(), book_.subjects.begin(), book_.subjects.end());
    subject_ = combo(subjects, 24, 184, 240, filter_ + 1, [this] {
        filter_ = choice(subject_) - 1;
        audit(L"筛选个人成绩 " + getText(subject_));
        showPage();
    });
    button(L"导出当前成绩", 700, 182, 180, [this] {
        const auto& student = me();
        Table data = personalReport(book_, student, filter_);
        for (std::size_t i = 0; i < data.size(); ++i) {
            Row info = i == 0 ? Row{L"学号", L"姓名", L"班级"} : Row{student.id, student.name, student.group};
            data[i].insert(data[i].begin(), info.begin(), info.end());
        }
        exportRows(data, L"个人成绩", student.id + L"_" + getText(subject_));
    });
    grid(personalReport(book_, a, filter_), 229, 254, {294, 180, 190, 160});
    label(L"同分并列。总分、平均分、平均绩点按已录科目计算，所有科目录齐后参与综合排名。", 24, 502, 850);
    label(L"各科等权。低于 60 分为 0 绩点，60 分为 1.0，每增加 10 分加 1.0，90 分及以上为 4.0。", 24, 536, 850);
}
