#pragma once

#include "math/Quaternion.h"
#include "math/Vec3.h"

namespace cc {
class Node;
}

namespace cc::physics::host {

struct NodeTransform {
    Vec3 position;
    Quaternion rotation;
    Vec3 scale;
};

NodeTransform readNodeTransform(const Node &node);
Vec3 nodeWorldPosition(const Node &node);
Quaternion nodeWorldRotation(const Node &node);
Vec3 nodeWorldScale(const Node &node);
Vec3 multiplyComponents(const Vec3 &a, const Vec3 &b);
bool samePosition(const Vec3 &a, const Vec3 &b);
bool sameRotation(const Quaternion &a, const Quaternion &b);
bool writeNodeWorldPosition(Node &node, const Vec3 &position);
bool writeNodeWorldPose(Node &node, const Vec3 &position, const Quaternion &rotation);

} // namespace cc::physics::host
