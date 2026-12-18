#include "app.h"

#include <algorithm>

void App::accountsPage(bool manage)
{
    if (manage) adminOnly();
    else checkGroup(me(), group_);
    searchBar(L"账号、姓名、年级或电话");
    Table rows{{L"账号", L"姓名", L"身份", L"班级", L"性别", L"年级", L"联系方式", L"状态"}};
    for (const auto& a : book_.accounts) {
        if (a.role == Role::Admin) continue;
        if (!manage && (a.role != Role::Student || a.group != group_)) continue;
        if (a.id.find(query_) == Text::npos && a.name.find(query_) == Text::npos &&
            a.year.find(query_) == Text::npos && a.contact.find(query_) == Text::npos) continue;
        rows.push_back({a.id, a.name, roleName(a.role), a.group, a.gender, a.year,
                        a.contact, a.disabled ? L"禁用" : L"启用"});
    }
    grid(rows, 148, manage ? 194 : 260, {118, 110, 76, 111, 58, 89, 185, 83}, manage);
    label((manage ? L"全校   " : L"本班   ") + std::to_wstring(rowIds_.size()) + L" 人", 715, 112, 160);
    int y = manage ? 358 : 424;
    label(L"账号", 24, y + 4, 50);
    id_ = edit(80, y, 150, 64);
    label(L"姓名", 245, y + 4, 50);
    name_ = edit(300, y, 140, 64);
    label(L"性别", 454, y + 4, 50);
    gender_ = edit(505, y, 90, 64);
    label(L"年级", 610, y + 4, 50);
    year_ = edit(660, y, 220, 64);
    label(L"联系", 24, y + 45, 50);
    contact_ = edit(80, y + 41, 210, 64);
    if (manage) {
        role_ = combo({L"学生", L"班主任"}, 306, y + 41, 110);
        accountGroup_ = combo(book_.groups, 428, y + 41, 170);
        label(L"密码", 612, y + 45, 50);
        password_ = edit(662, y + 41, 218, 128, ES_PASSWORD);
        button(L"清空新建", 24, 445, 100, [this] {
            ListView_SetItemState(list_, -1, 0, LVIS_SELECTED);
            fillAccount(true);
            SetFocus(id_);
        });
        button(L"禁用", 253, 445, 82, [this] { batchAccounts(L"禁用"); });
        button(L"启用", 345, 445, 82, [this] { batchAccounts(L"启用"); });
        button(L"删除", 437, 445, 82, [this] { batchAccounts(L"删除"); });
        button(L"批量导入账号", 540, 445, 156, [this] { importFile(true); });
        button(L"导出账号模板", 710, 445, 170, [this] {
            exportRows({{L"账号", L"姓名", L"身份", L"班级", L"密码", L"性别", L"年级", L"联系方式"}},
                       L"模板", L"账号模板");
        });
        button(L"批量重置密码", 710, 489, 170, [this] { batchAccounts(L"重置密码"); });
        label(L"按 Ctrl 或 Shift 多选账号。批量重置时，请先选择账号，再填写新密码。", 24, 496, 675);
        label(L"账号列表显示全校师生。选中一人可编辑，密码留空则保留原密码。", 24, 531, 854);
    } else {
        button(L"导出本班档案", 694, 515, 186, [this] {
            exportRows(ClassReport(book_, me(), group_).profiles, L"学生档案", group_);
        });
        label(L"选中学生后可修改档案。", 24, 521, 310);
    }
    saveButton_ = button(L"保存修改", manage ? 134 : 492, manage ? 445 : 515,
                         manage ? 109 : 185, [this, manage] { saveAccount(manage); });
    selection_ = [this, manage] { fillAccount(manage); };
    fillAccount(manage);
}

void App::fillAccount(bool manage)
{
    const auto* a = selected();
    bool adding = manage && ListView_GetSelectedCount(list_) == 0;
    SetWindowTextW(id_, a ? a->id.c_str() : L"");
    SendMessageW(id_, EM_SETREADONLY, !adding, 0);
    SetWindowTextW(name_, a ? a->name.c_str() : L"");
    SetWindowTextW(gender_, a ? a->gender.c_str() : L"");
    SetWindowTextW(year_, a ? a->year.c_str() : L"");
    SetWindowTextW(contact_, a ? a->contact.c_str() : L"");
    SetWindowTextW(saveButton_, adding ? L"新增账号" : L"保存修改");
    EnableWindow(saveButton_, adding || a);
    if (manage) {
        SetWindowTextW(password_, L"");
        EnableWindow(role_, adding);
        SendMessageW(role_, CB_SETCURSEL, a && a->role == Role::Teacher ? 1 : 0, 0);
        auto it = std::find(book_.groups.begin(), book_.groups.end(), a ? a->group : group_);
        SendMessageW(accountGroup_, CB_SETCURSEL, it - book_.groups.begin(), 0);
    }
}

void App::saveAccount(bool manage)
{
    const Account* old = selected();
    GradeBook updated = book_;
    if (manage) adminOnly();
    else {
        require(old && old->role == Role::Student && old->group == group_, L"请选择本班学生。");
        checkGroup(me(), old->group);
    }
    Account a{};
    if (old) a = *old;
    else {
        adminOnly();
        a.id = trim(getText(id_));
        require(!a.id.empty() && !book_.find(a.id), L"账号不能为空或重复。");
        a.role = choice(role_) == 0 ? Role::Student : Role::Teacher;
        if (a.role == Role::Student) a.scores.assign(book_.subjects.size(), MissingScore);
        a.created = timestamp(true);
    }
    a.name = trim(getText(name_));
    a.gender = trim(getText(gender_));
    a.year = trim(getText(year_));
    a.contact = trim(getText(contact_));
    require(!a.name.empty(), L"请填写姓名。");
    Text action = old ? L"修改档案 " : L"新增账号 ";
    if (manage) {
        a.group = book_.groups.at(choice(accountGroup_));
        const Text password = getText(password_);
        if (!old || !password.empty()) {
            require(!trim(password).empty(), L"请填写有效密码。");
            a.passwordHash = hashPassword(password);
            if (old) action += L"并重置密码 ";
        }
    }
    if (old) *updated.find(a.id) = a;
    else updated.accounts.push_back(a);
    commit(std::move(updated), action + a.id + L" " + a.group);
    showPage(L"已保存 " + a.name + L"（" + a.id + L"）");
}

void App::batchAccounts(const Text& operation)
{
    adminOnly();
    Row ids = selectedIds();
    require(!ids.empty(), L"请先选择账号。");
    const bool reset = operation == L"重置密码";
    Text password;
    if (reset) {
        password = getText(password_);
        require(!trim(password).empty(), L"请在密码框输入要设置的新密码。");
    }
    Text description = operation + L" " + std::to_wstring(ids.size()) + L" 个账号";
    Text question = L"确定" + description + L"？";
    if (operation == L"删除") question += L"\n学生的成绩也会一并删除。";
    if (reset) question = L"确定为选中的 " + std::to_wstring(ids.size()) + L" 个账号设置相同的新密码？";
    if (!confirm(question)) return;
    GradeBook updated = book_;
    for (const auto& id : ids) description += L" " + id;
    std::sort(ids.begin(), ids.end());
    auto chosen = [&](const Account& account) {
        return account.role != Role::Admin && std::binary_search(ids.begin(), ids.end(), account.id);
    };
    auto& accounts = updated.accounts;
    if (operation == L"删除") {
        accounts.erase(std::remove_if(accounts.begin(), accounts.end(), chosen), accounts.end());
    } else {
        for (auto& a : accounts) {
            if (!chosen(a)) continue;
            if (reset) a.passwordHash = hashPassword(password);
            else a.disabled = operation == L"禁用";
        }
    }
    commit(std::move(updated), description);
    showPage(L"已完成批量" + operation);
}

void App::catalogPage()
{
    adminOnly();
    auto section = [&](bool subjects, int y) {
        const auto& names = subjects ? book_.subjects : book_.groups;
        const Text kind = subjects ? L"科目" : L"班级";
        label(kind + L"管理", 24, y, 200);
        HWND picker = combo(names, 24, y + 42, 212);
        label(L"新名称", 252, y + 48, 68);
        HWND field = edit(325, y + 42, 210, 64);
        int x = 551;
        for (Text verb : {L"新增", L"改名", L"删除"}) {
            button(verb, x, y + 41, 100, [=] {
                adminOnly();
                const int index = verb == L"新增" ? -1 : choice(picker);
                const Text oldName = index < 0 ? L"" : getText(picker);
                const bool remove = verb == L"删除";
                const Text name = remove ? L"" : trim(getText(field));
                if (remove && !confirm(L"确定删除" + kind + L"“" + oldName +
                    (subjects ? L"”及全校该科成绩？" : L"”？"))) return;
                GradeBook updated = book_;
                changeCatalog(updated, subjects, index, name, remove);
                commit(std::move(updated), verb + kind + L" " + oldName + L" " + name);
                if (!subjects && group_ == oldName && !remove) group_ = name;
                metric_ = -2;
                subjectIndex_ = 0;
                showPage(kind + L"已更新。");
            });
            x += 110;
        }
    };
    section(false, 140);
    label(L"班级改名会同步更新师生档案。删除班级前，请先在师生账号页转移班内成员。", 24, 235, 850);
    section(true, 320);
    label(L"所有班级共用相同科目。科目改名会保留原成绩，新增科目的初始状态为未录入。", 24, 415, 850);
}

void App::importFile(bool accounts)
{
    if (accounts) adminOnly();
    else checkGroup(me(), group_);
    auto path = pickFile(false);
    if (path.empty()) return;
    auto data = readTable(path);
    Text question = accounts ? L"确认批量新增师生账号？" : L"确认向“" + group_ + L"”导入成绩？已填写的分数将覆盖原成绩。";
    if (!confirm(question + L"\n文件共 " + std::to_wstring(data.size() - 1) + L" 行数据。")) return;
    GradeBook updated = book_;
    int count = accounts ? importAccounts(updated, me(), data) : importScores(updated, me(), group_, data);
    Text description = (accounts ? L"批量新增账号 " : L"批量导入成绩 " + group_ + L" ") +
                       std::to_wstring(count) + L" 条";
    commit(std::move(updated), description + L" " + path.filename().wstring());
    open(page_, description);
}
