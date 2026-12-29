#include "qre/Date.hpp"

#include <cctype>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <tuple>

using namespace std;

namespace qre {

Date Date::parse(const string& s) {
    const auto fail = [&] { throw invalid_argument("invalid date: '" + s + "'"); };
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') fail();
    for (size_t i = 0; i < s.size(); ++i) {
        if (i != 4 && i != 7 && !isdigit(static_cast<unsigned char>(s[i]))) fail();
    }
    const Date d{stoi(s.substr(0, 4)), stoi(s.substr(5, 2)), stoi(s.substr(8, 2))};
    if (d.month < 1 || d.month > 12) fail();
    const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (d.year % 4 == 0 && d.year % 100 != 0) || d.year % 400 == 0;
    const int limit = days[d.month - 1] + (d.month == 2 && leap ? 1 : 0);
    if (d.day < 1 || d.day > limit) fail();
    return d;
}

string Date::toString() const {
    char buf[40];
    snprintf(buf, sizeof buf, "%04d-%02d-%02d", year, month, day);
    return buf;
}

bool operator<(const Date& a, const Date& b) {
    return tie(a.year, a.month, a.day) < tie(b.year, b.month, b.day);
}

bool operator==(const Date& a, const Date& b) {
    return tie(a.year, a.month, a.day) == tie(b.year, b.month, b.day);
}

}  // namespace qre
