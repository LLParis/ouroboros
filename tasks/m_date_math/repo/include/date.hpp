#pragma once

// Proleptic Gregorian calendar with astronomical year numbering: year 0 is 1 BC,
// year -1 is 2 BC. Every function must work for any year from -1000000 to
// 1000000. A Date passed in is assumed to be valid (month 1..12, day within the
// month).
struct Date {
    int year;
    int month;
    int day;
    bool operator==(const Date&) const = default;
};

bool is_leap(int year);
int days_in_month(int year, int month);

// Days since 1970-01-01; negative before it.
long long to_days(Date d);
// The inverse of to_days.
Date from_days(long long days);

// 0 is Monday through 6 is Sunday. 1970-01-01 was a Thursday.
int weekday(Date d);

// Moves n months forward (n may be negative). If the day does not exist in the
// target month, the result is that month's last day: 2024-01-31 plus 1 month is
// 2024-02-29.
Date add_months(Date d, int n);

// to_days(b) - to_days(a).
long long days_between(Date a, Date b);

