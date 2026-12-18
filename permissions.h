#pragma once

#include "system.h"

enum class Page { Accounts, Catalog, Students, Grades, Rankings, Stats, Personal, Security, Audit };

// 每种身份的第一个可见页面就是登录首页。
class AccessPolicy {
public:
    virtual ~AccessPolicy() = default;
    virtual const std::vector<Page>& pages() const = 0;
    virtual bool manages(const Account& actor, const Text& group) const = 0;
    bool allows(Page page) const;
};

const AccessPolicy& policyFor(Role role);
const wchar_t* pageTitle(Page page);
void checkGroup(const Account& actor, const Text& group);
