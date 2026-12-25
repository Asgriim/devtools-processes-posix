#pragma once

#include <cstdint>
#include <vector>

struct Circle {
    int radius_;
    int x_;
    int y_;
};

struct Rectangle {
    std::int64_t left_;
    std::int64_t bottom_;
    std::int64_t right_;
    std::int64_t top_;
};

Rectangle boundingBox(const Circle& circle);
Rectangle boundingBox(const std::vector<Circle>& circles);
bool containsPoint(const Circle& circle, double x, double y);
