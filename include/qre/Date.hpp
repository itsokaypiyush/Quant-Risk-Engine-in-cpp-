#pragma once

#include <bits/stdc++.h>

using namespace std;

namespace qre {

struct Date {
    int year{0};
    int month{0};
    int day{0};

    // Parses strict ISO-8601 "YYYY-MM-DD"; throws std::invalid_argument.
    static Date parse(const string& text);
    string toString() const;
};

bool operator<(const Date& a, const Date& b);
bool operator==(const Date& a, const Date& b);

}  // namespace qre
