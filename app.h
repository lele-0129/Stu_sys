#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>

#include "permissions.h"

#include <functional>
#include <map>
#include <utility>

inline constexpr wchar_t WindowTitle[] = L"学生成绩管理系统";

class App {
public:
    App(GradeBook book, fs::path path);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;
    void attach(HWND window);
    INT_PTR defaultButton() const;
    void command(HWND source, int notification);
    void notify(const NMHDR& header);
    void draw(const DRAWITEMSTRUCT& item);

private:
    using Action = std::function<void()>;
    const Account& me() const { return *book_.find(signedIn_); }
    bool admin() const { return policyFor(me().role).allows(Page::Accounts); }
    void adminOnly() const { require(admin(), L"仅管理员可执行此操作。"); }
    static Text getText(HWND control);
    void message(const Text& text);
    bool confirm(const Text& text);
    void audit(const Text& action);
    void commit(GradeBook updated, const Text& action);
    fs::path pickFile(bool restore);
    void exportRows(const Table& rows, const Text& category, const Text& title);

    HWND addControl(const wchar_t* className, const wchar_t* text, int x, int y, int width, int height,
                    DWORD style, int id = 0, DWORD extraStyle = 0);
    HWND label(const Text& text, int x, int y, int width);
    HWND edit(int x, int y, int width, int limit, DWORD style = 0);

    // Callback 由实参推导。转发时保留左值或右值属性，再把回调存入当前窗口。
    template <typename Callback>
    HWND button(const Text& title, int x, int y, int width, Callback&& action, int id = 0)
    {
        HWND h = addControl(L"BUTTON", title.c_str(), x, y, width, 31,
                            WS_TABSTOP | (id == 100 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), id);
        actions_[h] = {BN_CLICKED, std::forward<Callback>(action)};
        return h;
    }

    HWND combo(const Row& choices, int x, int y, int width, int selected = 0, Action action = {});
    int choice(HWND h) const;
    void grid(const Table& table, int y, int height, std::vector<int> widths, bool multi = false);
    void column(int index, const std::wstring& title, int width);
    void row(int index, const std::vector<std::wstring>& values);
    Row selectedIds() const;
    const Account* selected() const;

    void open(Page page, const Text& status = L"");
    void showPage(const Text& status = L"");
    void navigation();
    void showLogin();
    void logIn();
    void searchBar(const Text& hint);

    void accountsPage(bool manage);
    void fillAccount(bool manage);
    void saveAccount(bool manage);
    void batchAccounts(const Text& operation);
    void catalogPage();
    void importFile(bool accounts);

    void gradesPage();
    void fillScore();
    void saveScore(bool clear);
    void exportClass();
    void rankingsPage();
    void refreshRanking();
    void statsPage();
    void personalPage();

    Table logs(bool personal) const;
    void securityPage();
    void auditPage();
    void restore();

    GradeBook book_;
    fs::path path_;
    Text signedIn_, group_, query_;
    Page page_ = Page::Accounts;
    int subjectIndex_ = 0, metric_ = -2, filter_ = -1;
    bool ascending_ = false, building_ = false;
    Row rowIds_;
    std::vector<Statistics> stats_;
    std::vector<HWND> controls_;
    std::map<HWND, std::pair<int, Action>> actions_;
    Action selection_;
    HFONT titleFont_{};
    HFONT bodyFont_{};
    HWND window_{}, list_{}, id_{}, name_{}, role_{}, password_{}, loginStatus_{};
    HWND saveButton_{}, clearButton_{}, search_{}, selectedStudent_{}, subject_{}, score_{};
    HWND gender_{}, year_{}, contact_{}, accountGroup_{}, groupPicker_{}, metricPicker_{}, chart_{};
};
