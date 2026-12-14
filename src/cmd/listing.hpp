/**
 * @file cmd/listing.hpp
 * @brief Options and paging shared by `list` and `find`.
 */
#pragma once
#include "common.hpp"

namespace hal {

// shared by 'list' and 'find': [N] [-a] [-new|-old|-az] [-page:N]
struct ListOpts {
    size_t count = 0, page = 1;
    bool all = false, paged = false, sorted = false;
    enum Sort { NEW, OLD, AZ } sort = NEW;
    size_t size(size_t fallback) const {  // never more than 100 on a page
        size_t n = count ? count : (all || paged) ? 100 : fallback;
        return std::min<size_t>(n, 100);
    }
};

// true when x is a listing option (a bare number only counts when numbers is set)
inline bool takeListOpt(const std::string& x, ListOpts& o, bool numbers) {
    auto digits = [](const std::string& s) { return !s.empty() && s.size() < 7 && s.find_first_not_of("0123456789") == std::string::npos; };
    if (x == "-a" || x == "--all" || (numbers && x == "all")) o.all = true;
    else if (x == "-new") { o.sort = ListOpts::NEW; o.sorted = true; }
    else if (x == "-old") { o.sort = ListOpts::OLD; o.sorted = true; }
    else if (x == "-az") { o.sort = ListOpts::AZ; o.sorted = true; }
    else if (x.rfind("-page:", 0) == 0 && digits(x.substr(6))) { o.page = std::max(1, std::stoi(x.substr(6))); o.paged = true; }
    else if (x.rfind("page:", 0) == 0 && digits(x.substr(5))) { o.page = std::max(1, std::stoi(x.substr(5))); o.paged = true; }
    else if (numbers && digits(x) && std::stoi(x) > 0) o.count = std::stoi(x);
    else return false;
    return true;
}

// by name, ignoring case; things without a title go last
inline bool nameBefore(const std::string& x, const std::string& y) {
    if (x.empty() || y.empty()) return !x.empty();
    return std::lexicographical_compare(x.begin(), x.end(), y.begin(), y.end(),
                                        [](unsigned char a, unsigned char b) { return std::tolower(a) < std::tolower(b); });
}

// the slice of v that is on the asked page
template <class T>
std::vector<T> pageOf(const std::vector<T>& v, const ListOpts& o, size_t size) {
    size_t from = (o.page - 1) * size;
    if (from >= v.size()) return {};
    return std::vector<T>(v.begin() + from, v.begin() + std::min(v.size(), from + size));
}

inline void pageFooter(size_t total, const ListOpts& o, size_t size) {
    size_t pages = (total + size - 1) / size;
    if (pages < 2 || !(o.paged || o.all || size == 100)) return;
    std::cout << "page " << o.page << " of " << pages << " (" << total << " total)";
    if (o.page < pages) std::cout << ", next: -page:" << o.page + 1;
    std::cout << "\n";
}

}  // namespace hal
