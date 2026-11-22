#pragma once

#include <array>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>

namespace friendicon {
struct Account {
    int id, type;
    std::optional<int> displayedIcon = {};
};

struct Profile {
    int icon, type, primary, secondary;
    std::optional<int> glow;
};

inline std::string_view trimmed(std::string_view s) {
    auto start = s.find_first_not_of(" \r\n\t");
    if (start == s.npos) return {};
    return s.substr(start, s.find_last_not_of(" \r\n\t") - start + 1);
}

inline bool sameName(std::string_view a, std::string_view b) {
    if (a.size() != b.size() || a.empty()) return false;
    auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : int(c); };
    for (size_t i = 0; i < a.size(); ++i)
        if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

// GD replies use alternating numeric keys and values, including empty values.
inline std::string_view field(std::string_view record, std::string_view key) {
    while (!record.empty()) {
        auto mid = record.find(':');
        if (mid == record.npos) break;
        auto k = record.substr(0, mid);
        record.remove_prefix(mid + 1);
        auto end = record.find(':');
        if (k == key) return record.substr(0, end);
        if (end == record.npos) break;
        record.remove_prefix(end + 1);
    }
    return {};
}

inline int number(std::string_view value) {
    if (value.empty()) return -1;
    int n = 0;
    auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), n);
    return ec == std::errc() && end == value.data() + value.size() ? n : -1;
}

inline std::optional<Account> findAccount(std::string_view response, std::string_view name) {
    auto users = response.substr(0, response.find('#'));
    while (!users.empty()) {
        auto end = users.find('|');
        auto record = users.substr(0, end);
        int id = number(field(record, "16"));
        if (id > 0 && sameName(field(record, "1"), name)) {
            auto type = field(record, "14");
            int value = type.empty() ? 0 : number(type);
            if (value >= 0 && value <= 8) {
                auto rawIcon = field(record, "9");
                if (rawIcon.empty()) return Account{id, value};
                int icon = number(rawIcon);
                if (icon > 0) return Account{id, value, icon};
            }
        }
        if (end == users.npos) break;
        users.remove_prefix(end + 1);
    }
    return {};
}

inline std::optional<Profile> readProfile(std::string_view data, Account account, std::string_view name) {
    if (account.id <= 0 || number(field(data, "16")) != account.id || !sameName(field(data, "1"), name)) return {};
    constexpr std::array keys{"21", "22", "23", "24", "25", "26", "43", "53", "54"};
    if (account.type < 0 || size_t(account.type) >= keys.size()) return {};
    Profile profile{account.displayedIcon.value_or(number(field(data, keys[account.type]))), account.type, number(field(data, "10")), number(field(data, "11")), {}};
    auto color = [](int n){ return n >= 0 && n <= 106; };
    if (profile.icon < 1 || !color(profile.primary) || !color(profile.secondary)) return {};
    if (field(data, "28") == "1") {
        auto raw = field(data, "51");
        int glow = number(raw);
        if (raw.empty() || raw == "-1") glow = profile.secondary;
        if (!color(glow)) return {};
        profile.glow = glow;
    }
    return profile;
}
}
