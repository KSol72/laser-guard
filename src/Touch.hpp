#pragma once

// Finds out what touches the player. Only needs the engine and nothing from the game, so it can
// be checked outside of Geometry Dash. The engine's headers have to be included before this one.

#include <algorithm>
#include <cmath>

#include "LaserShow.hpp"

namespace guard {

// The grid of the editor.
inline constexpr float GRID = 30.f;

// Whether a circle and a shape with four corners touch or overlap.
inline bool touches(Vec const (&corners)[4], Vec center, float radius) {
    bool left = false;
    bool right = false;
    for (int i = 0; i < 4; i++) {
        Vec const from = corners[i];
        Vec const to = corners[(i + 1) % 4];
        Vec const edge { to.x - from.x, to.y - from.y };
        Vec const toCenter { center.x - from.x, center.y - from.y };

        // The point of this edge that is closest to the circle.
        float const length = edge.x * edge.x + edge.y * edge.y;
        float const t = length > 0.f
            ? std::clamp((toCenter.x * edge.x + toCenter.y * edge.y) / length, 0.f, 1.f)
            : 0.f;
        if (std::hypot(toCenter.x - edge.x * t, toCenter.y - edge.y * t) <= radius) return true;

        float const side = edge.x * toCenter.y - edge.y * toCenter.x;
        left |= side > 0.f;
        right |= side < 0.f;
    }
    // Inside of the shape the center is on the same side of all edges.
    return left != right;
}

// The same for a rectangle that is turned clockwise around its middle.
inline bool touchesBox(Vec middle, float width, float height, float degrees, Vec center, float radius) {
    float const angle = degrees * 0.01745329252f;
    float const cos = std::cos(angle);
    float const sin = std::sin(angle);
    auto const corner = [&](float x, float y) {
        return Vec { middle.x + x * cos + y * sin, middle.y - x * sin + y * cos };
    };
    float const x = width / 2.f;
    float const y = height / 2.f;
    Vec const corners[4] = { corner(-x, -y), corner(x, -y), corner(x, y), corner(-x, y) };
    return touches(corners, center, radius);
}

// Moves a point towards the center until it is not further away than `reach`.
inline Vec within(Vec pos, Vec center, float reach) {
    float const distance = std::hypot(pos.x - center.x, pos.y - center.y);
    if (distance <= reach) return pos;
    float const factor = reach / distance;
    return { center.x + (pos.x - center.x) * factor, center.y + (pos.y - center.y) * factor };
}

// Whether what a node shows on the screen touches the circle, no matter how it is moved, rotated
// or scaled. `asSprite` returns the node as a sprite or nothing.
template <class F>
bool touches(cocos2d::CCNode* node, Vec center, float radius, F const& asSprite) {
    if (!node->isVisible()) return false;

    if (cocos2d::CCSprite* sprite = asSprite(node)) {
        // Without the empty border that many textures have.
        auto const offset = sprite->getOffsetPosition();
        auto const size = sprite->getTextureRect().size;
        if (size.width > 0.f && size.height > 0.f) {
            auto const transform = sprite->nodeToWorldTransform();
            auto const corner = [&](float x, float y) {
                auto const pos = cocos2d::CCPointApplyAffineTransform({ offset.x + x, offset.y + y }, transform);
                return Vec { pos.x, pos.y };
            };
            Vec const corners[4] = {
                corner(0.f, 0.f), corner(size.width, 0.f), corner(size.width, size.height), corner(0.f, size.height),
            };
            if (touches(corners, center, radius)) return true;
        }
    }
    // Many objects consist of several pieces.
    for (unsigned i = 0; i < node->getChildrenCount(); i++) {
        auto const child = static_cast<cocos2d::CCNode*>(node->getChildren()->objectAtIndex(i));
        if (child && touches(child, center, radius, asSprite)) return true;
    }
    return false;
}

}
