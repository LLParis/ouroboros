#include "date.hpp"

#include <algorithm>

bool is_leap(int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }

int days_in_month(int year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && is_leap(year)) return 29;
    return days[month - 1];
}

// Eras are 400-year cycles that start on March 1, so leap days fall at the end.
long long to_days(Date d) {
    long long y = d.year - (d.month <= 2);
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long mp = (d.month + 9) % 12;
    long long doy = (153 * mp + 2) / 5 + d.day - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

Date from_days(long long z) {
    z += 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    long long doe = z - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = yoe + era * 400;
    long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long long mp = (5 * doy + 2) / 153;
    int day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    int month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    return {static_cast<int>(y + (month <= 2)), month, day};
}

int weekday(Date d) {
    long long w = (to_days(d) + 3) % 7;
    return static_cast<int>(w < 0 ? w + 7 : w);
}

Date add_months(Date d, int n) {
    long long total = static_cast<long long>(d.year) * 12 + (d.month - 1) + n;
    long long year = total >= 0 ? total / 12 : (total - 11) / 12;
    int month = static_cast<int>(total - year * 12) + 1;
    int y = static_cast<int>(year);
    return {y, month, std::min(d.day, days_in_month(y, month))};
}

long long days_between(Date a, Date b) { return to_days(b) - to_days(a); }

