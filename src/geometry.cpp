#include "geometry.hpp"

#include <algorithm>

Rectangle boundingBox(const Circle& circle)
{
    const std::int64_t radius = circle.radius_;
    return {circle.x_ - radius, circle.y_ - radius, circle.x_ + radius, circle.y_ + radius};
}

Rectangle boundingBox(const std::vector<Circle>& circles)
{
    auto bounds = boundingBox(circles.front());

    for (const auto& circle : circles) {
        const auto box = boundingBox(circle);
        bounds.left_   = std::min(bounds.left_, box.left_);
        bounds.bottom_ = std::min(bounds.bottom_, box.bottom_);
        bounds.right_  = std::max(bounds.right_, box.right_);
        bounds.top_    = std::max(bounds.top_, box.top_);
    }

    return bounds;
}

bool containsPoint(const Circle& circle, double x, double y)
{
    const double dx     = x - circle.x_;
    const double dy     = y - circle.y_;
    const double radius = circle.radius_;
    return dx * dx + dy * dy <= radius * radius;
}
