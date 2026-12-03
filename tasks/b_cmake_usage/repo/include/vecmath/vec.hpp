#pragma once

struct Vec2 {
    double x = 0.0;
    double y = 0.0;
};

Vec2 add_scaled(Vec2 a, Vec2 b, double k);
double length(Vec2 v);
