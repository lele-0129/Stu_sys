#include "app.h"
#include "charts.h"

#include <commdlg.h>
#include <algorithm>
#include <stdexcept>

namespace {
HFONT createFont(int height, int weight)
{
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
}
}

Text App::getText(HWND control)
{
    std::wstring text(GetWindowTextLengthW(control) + 1, L'\0');
    const auto length = GetWindowTextW(control, text.data(), static_cast<int>(text.size()));
    text.resize(length);
    return text;
}

App::App(GradeBook book, std::filesystem::path path)
    : book_(std::move(book)), path_(std::move(path)),
      titleFont_(createFont(31, FW_SEMIBOLD)), bodyFont_(createFont(16, FW_NORMAL))
{
}

App::~App()
{
    DeleteObject(titleFont_);
    DeleteObject(bodyFont_);
}

void App::attach(HWND window)
{
    window_ = window;
    showPage();
}

INT_PTR App::defaultButton() const
{
    return signedIn_.empty() ? MAKELONG(100, DC_HASDEFID) : 0;
}

void App::command(HWND source, int notification)
{
    if (building_) return;
    auto it = actions_.find(source);
    if (it == actions_.end() || notification != it->second.first || !IsWindowEnabled(source)) return;
    // 页面切换会销毁旧控件，回调本身需要在切换期间保持有效。
    auto action = it->second.second;
    action();
}

void App::notify(const NMHDR& header)
{
    if (!building_ && header.hwndFrom == list_ && header.code == LVN_ITEMCHANGED && selection_) {
        const auto& change = reinterpret_cast<const NMLISTVIEW&>(header);
        if ((change.uOldState ^ change.uNewState) & LVIS_SELECTED) selection_();
    }
}

void App::draw(const DRAWITEMSTRUCT& item)
{
    if (chart_ && item.hwndItem == chart_) {
        FillRect(item.hDC, &item.rcItem, GetSysColorBrush(COLOR_WINDOW));
        drawDistribution(item.hDC, bodyFont_, stats_.at(subjectIndex_));
    }
}

void App::message(const Text& text)
{
    MessageBoxW(window_, text.c_str(), WindowTitle, MB_OK | MB_ICONINFORMATION);
}

bool App::confirm(const Text& text)
{
    return MessageBoxW(window_, text.c_str(), WindowTitle,
                       MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

void App::audit(const Text& action)
{
    book_.record(me(), action);
    try {
        saveGradeBook(book_, path_);
    } catch (...) {
        book_.events.pop_back();
        throw;
    }
}

void App::commit(GradeBook updated, const Text& action)
{
    updated.record(me(), action);
    saveGradeBook(updated, path_);
    book_ = std::move(updated);
}

fs::path App::pickFile(bool restore)
{
    wchar_t file[32768]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = window_;
    dialog.lpstrFile = file;
    dialog.nMaxFile = 32768;
    dialog.lpstrFilter = restore ? L"系统备份 (*.bak;*.dat)\0*.bak;*.dat\0" : L"UTF-8 文本 (*.txt;*.tsv)\0*.txt;*.tsv\0";
    const auto initial = restore ? path_.parent_path() / L"备份" : path_.parent_path();
    dialog.lpstrInitialDir = initial.c_str();
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&dialog)) return {};
    return file;
}

void App::exportRows(const Table& rows, const Text& category, const Text& title)
{
    const auto file = exportTable(rows, path_.parent_path(), category, title);
    try {
        audit(L"导出" + category + L" " + file.filename().wstring());
    } catch (...) {
        std::error_code ignored;
        fs::remove(file, ignored);
        throw;
    }
    message(L"已保存到\n" + file.wstring());
}

HWND App::addControl(const wchar_t* className, const wchar_t* text, int x, int y, int width, int height,
                DWORD style, int id, DWORD extraStyle)
{
    const HWND control = CreateWindowExW(extraStyle, className, text, WS_CHILD | WS_VISIBLE | style,
                                       x, y, width, height, window_,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(bodyFont_), TRUE);
    controls_.push_back(control);
    return control;
}

HWND App::label(const Text& text, int x, int y, int width)
{
    return addControl(L"STATIC", text.c_str(), x, y, width, 25, SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS);
}

HWND App::edit(int x, int y, int width, int limit, DWORD style)
{
    const HWND control = addControl(L"EDIT", L"", x, y, width, 30,
                                   style | WS_TABSTOP | ES_AUTOHSCROLL, 0, WS_EX_CLIENTEDGE);
    SendMessageW(control, EM_SETLIMITTEXT, limit, 0);
    return control;
}

HWND App::combo(const Row& choices, int x, int y, int width, int selected, Action action)
{
    HWND h = addControl(L"COMBOBOX", L"", x, y, width, 245,
                        WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST);
    for (const auto& item : choices) {
        SendMessageW(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
    }
    SendMessageW(h, CB_SETCURSEL, selected, 0);
    if (action) actions_[h] = {CBN_SELCHANGE, std::move(action)};
    return h;
}

int App::choice(HWND h) const
{
    const int i = static_cast<int>(SendMessageW(h, CB_GETCURSEL, 0, 0));
    require(i >= 0, L"请先选择一个项目。");
    return i;
}

void App::grid(const Table& table, int y, int height, std::vector<int> widths, bool multi)
{
    list_ = addControl(WC_LISTVIEWW, L"", 24, y, 856, height,
                       WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER |
                       (multi ? 0 : LVS_SINGLESEL), 0, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(list_, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    for (std::size_t i = 0; i < table.front().size(); ++i) {
        column(static_cast<int>(i), table.front()[i], i < widths.size() ? widths[i] : 102);
    }
    for (std::size_t i = 1; i < table.size(); ++i) {
        row(static_cast<int>(i - 1), table[i]);
        rowIds_.push_back(table[i].front());
    }
}

void App::column(int index, const std::wstring& title, int width)
{
    LVCOLUMNW column{};
    column.mask = LVCF_TEXT | LVCF_WIDTH;
    column.pszText = const_cast<wchar_t*>(title.c_str());
    column.cx = width;
    ListView_InsertColumn(list_, index, &column);
}

void App::row(int index, const std::vector<std::wstring>& values)
{
    LVITEMW item{};
    item.mask = LVIF_TEXT;
    item.iItem = index;
    item.pszText = const_cast<wchar_t*>(values.front().c_str());
    ListView_InsertItem(list_, &item);
    for (std::size_t part = 1; part < values.size(); ++part) {
        ListView_SetItemText(list_, index, static_cast<int>(part),
                             const_cast<wchar_t*>(values[part].c_str()));
    }
}

Row App::selectedIds() const
{
    Row ids;
    int index = -1;
    while ((index = ListView_GetNextItem(list_, index, LVNI_SELECTED)) >= 0) {
        ids.push_back(rowIds_.at(index));
    }
    return ids;
}

const Account* App::selected() const
{
    auto ids = selectedIds();
    return ids.size() == 1 ? book_.find(ids.front()) : nullptr;
}

void App::open(Page page, const Text& status)
{
    require(!signedIn_.empty() && !me().disabled && policyFor(me().role).allows(page),
            L"当前账号没有访问该页面的权限。");
    page_ = page;
    query_.clear();
    showPage(status);
}

void App::showPage(const Text& status)
{
    building_ = true;
    actions_.clear();
    selection_ = {};
    rowIds_.clear();
    for (auto control : controls_) DestroyWindow(control);
    controls_.clear();
    list_ = chart_ = nullptr;
    if (signedIn_.empty()) {
        showLogin();
    } else {
        navigation();
        switch (page_) {
        case Page::Accounts: accountsPage(true); break;
        case Page::Catalog: catalogPage(); break;
        case Page::Students: accountsPage(false); break;
        case Page::Grades: gradesPage(); break;
        case Page::Rankings: rankingsPage(); break;
        case Page::Stats: statsPage(); break;
        case Page::Personal: personalPage(); break;
        case Page::Security: securityPage(); break;
        case Page::Audit: auditPage(); break;
        }
        label(status, 24, 576, 856);
    }
    building_ = false;
    InvalidateRect(window_, nullptr, TRUE);
}

void App::navigation()
{
    const auto& actor = me();
    label(Text(roleName(actor.role)) + L"   " + actor.name + L"  /  " + actor.id, 24, 19, 340);
    if (admin()) {
        label(L"当前班级", 378, 19, 78);
        auto it = std::find(book_.groups.begin(), book_.groups.end(), group_);
        if (it == book_.groups.end()) {
            group_ = book_.groups.front();
            it = book_.groups.begin();
        }
        groupPicker_ = combo(book_.groups, 460, 14, 260, static_cast<int>(it - book_.groups.begin()), [this] {
            group_ = book_.groups.at(choice(groupPicker_));
            audit(L"切换班级 " + group_);
            open(page_);
        });
    } else {
        group_ = actor.group;
        label(group_, 388, 19, 340);
    }
    button(L"退出登录", 770, 12, 110, [this] {
        audit(L"退出登录");
        signedIn_.clear();
        showPage();
    });

    int x = 24;
    for (Page target : policyFor(actor.role).pages()) {
        const Text title = pageTitle(target);
        HWND h = button(title, x, 57, 101, [this, target, title] {
            audit(L"查看" + title + L" " + group_);
            open(target);
        });
        EnableWindow(h, target != page_);
        x += 107;
    }
}

void App::showLogin()
{
    auto title = addControl(L"STATIC", WindowTitle, 220, 103, 464, 48, SS_CENTER);
    SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(titleFont_), TRUE);
    label(L"账号", 248, 211, 80);
    id_ = edit(328, 205, 305, 64);
    label(L"密码", 248, 263, 80);
    password_ = edit(328, 257, 305, 128, ES_PASSWORD);
    button(L"登录", 328, 313, 305, [this] { logIn(); }, 100);
    loginStatus_ = label(L"", 328, 366, 540);
    SetFocus(id_);
}

void App::logIn()
{
    const Text id = trim(getText(id_));
    const auto* actor = book_.find(id);
    if (!actor || actor->disabled || !checkPassword(*actor, getText(password_))) {
        SetWindowTextW(loginStatus_, L"账号或密码错误，或账号已禁用。");
        SetWindowTextW(password_, L"");
        SetFocus(password_);
        GradeBook updated = book_;
        updated.record(id, L"登录失败");
        saveGradeBook(updated, path_);
        book_ = std::move(updated);
        return;
    }
    const Page home = policyFor(actor->role).pages().front();
    signedIn_ = id;
    group_ = admin() ? book_.groups.front() : actor->group;
    metric_ = -2;
    subjectIndex_ = 0;
    filter_ = -1;
    ascending_ = false;
    try {
        GradeBook updated = book_;
        updated.record(*actor, L"登录成功");
        commit(std::move(updated), Text(L"查看") + pageTitle(home) + L" " + group_);
    } catch (...) {
        signedIn_.clear();
        throw;
    }
    open(home);
}

void App::searchBar(const Text& hint)
{
    label(hint, 24, 112, 172);
    search_ = edit(198, 106, 308, 64);
    SetWindowTextW(search_, query_.c_str());
    button(L"检索", 516, 105, 82, [this] {
        query_ = trim(getText(search_));
        if (page_ == Page::Audit) audit(L"检索操作日志");
        else audit(L"检索 " + group_ + L" " + query_);
        showPage();
    });
    button(L"重置", 606, 105, 74, [this] {
        audit(L"重置检索 " + group_);
        open(page_);
    });
}

Table App::logs(bool personal) const
{
    if (!personal) adminOnly();
    Table data{{L"时间", L"账号", L"身份", L"操作内容"}};
    for (auto it = book_.events.rbegin(); it != book_.events.rend(); ++it) {
        if (personal && (it->id != signedIn_ || it->owner != me().created ||
            (it->action != L"登录成功" && it->action != L"登录失败"))) continue;
        const Text line = it->time + L" " + it->id + L" " + it->identity + L" " + it->action;
        if (!personal && line.find(query_) == Text::npos) continue;
        data.push_back({it->time, it->id, it->identity, it->action});
    }
    return data;
}

void App::securityPage()
{
    label(L"原密码", 24, 117, 76);
    HWND old = edit(102, 111, 153, 128, ES_PASSWORD);
    label(L"新密码", 268, 117, 76);
    HWND next = edit(344, 111, 153, 128, ES_PASSWORD);
    label(L"确认密码", 510, 117, 82);
    HWND repeat = edit(594, 111, 154, 128, ES_PASSWORD);
    button(L"修改密码", 763, 110, 117, [=] {
        require(checkPassword(me(), getText(old)), L"原密码不正确。");
        const Text value = getText(next);
        require(!trim(value).empty() && value == getText(repeat), L"新密码不能为空，两次输入需一致。");
        GradeBook updated = book_;
        updated.find(signedIn_)->passwordHash = hashPassword(value);
        commit(std::move(updated), L"修改个人密码");
        showPage(L"密码已修改，下次登录请使用新密码。");
    });
    label(L"个人登录记录", 24, 177, 450);
    grid(logs(true), 210, 337, {224, 190, 138, 275});
}

void App::auditPage()
{
    adminOnly();
    searchBar(L"时间、账号、身份或操作");
    button(L"导出检索结果", 706, 105, 174, [this] {
        exportRows(logs(false), L"操作日志", L"系统操作日志");
    });
    grid(logs(false), 151, 312, {180, 130, 86, 570});
    button(L"备份全部数据", 24, 480, 166, [this] {
        auto file = backup(book_, path_.parent_path());
        audit(L"备份数据 " + file.filename().wstring());
        showPage();
        message(L"备份已保存到\n" + file.wstring());
    });
    button(L"从备份恢复", 205, 480, 166, [this] { restore(); });
    button(L"清空操作日志", 704, 480, 176, [this] {
        adminOnly();
        if (!confirm(L"确定清空所有用户的操作日志和登录记录？")) return;
        GradeBook updated = book_;
        updated.events.clear();
        commit(std::move(updated), L"清空操作日志");
        open(Page::Audit);
    });
    label(L"恢复前会校验备份并自动保存当前数据。恢复后须使用备份中的账号和密码重新登录。", 24, 533, 850);
}

void App::restore()
{
    adminOnly();
    auto file = pickFile(true);
    if (file.empty()) return;
    GradeBook restored;
    try {
        restored = readBackup(file);
    } catch (...) {
        throw InputError{L"备份文件无效或不完整，请选择其他文件。"};
    }
    if (!confirm(L"确定恢复以下备份中的账号、成绩及日志并退出登录？\n" + file.wstring())) return;
    const auto saved = backup(book_, path_.parent_path());
    commit(std::move(restored), L"恢复备份 " + file.filename().wstring());
    signedIn_.clear();
    showPage();
    message(L"已恢复。恢复前的副本保存在\n" + saved.wstring());
}
