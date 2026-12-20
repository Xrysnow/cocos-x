#include "physics/host/NodeTransform.h"

#include "2d/Node.h"

#include <cmath>

namespace cc::physics::host {
namespace {

bool isFinite(const Vec3 &v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

Vec3 worldAnchor(const Node &node, const Mat4 &world) {
    const auto &anchor = node.getAnchorPointInPoints();
    Vec3 result;
    world.transformPoint(Vec3{anchor.x, anchor.y, 0.0F}, &result);
    return result;
}

bool toNodePosition(const Node &node, const Vec3 &worldPosition, Vec3 &position) {
    position = worldPosition;
    if (const auto *parent = node.getParent()) {
        auto inverse = parent->getNodeToWorldTransform();
        if (!inverse.inverse()) return false;
        inverse.transformPoint(worldPosition, &position);
    }
    if (node.isIgnoreAnchorPointForPosition()) {
        const auto &anchor = node.getAnchorPointInPoints();
        position -= Vec3{anchor.x, anchor.y, 0.0F};
    }
    return isFinite(position);
}

} // namespace

NodeTransform readNodeTransform(const Node &node) {
    const auto world = node.getNodeToWorldTransform();
    NodeTransform transform;
    transform.position = worldAnchor(node, world);
    transform.rotation = nodeWorldRotation(node);
    world.getScale(&transform.scale);
    return transform;
}

Vec3 nodeWorldPosition(const Node &node) {
    return worldAnchor(node, node.getNodeToWorldTransform());
}

Quaternion nodeWorldRotation(const Node &node) {
    auto rotation = node.getRotationQuat();
    // Hierarchy scale belongs to the shapes. Compose rotation independently so
    // non-uniform parent scale does not change a child's physics orientation.
    for (const auto *ancestor = node.getParent(); ancestor; ancestor = ancestor->getParent()) {
        rotation = ancestor->getRotationQuat() * rotation;
    }
    rotation.normalize();
    return rotation;
}

Vec3 nodeWorldScale(const Node &node) {
    Vec3 scale;
    node.getNodeToWorldTransform().getScale(&scale);
    return scale;
}

Vec3 multiplyComponents(const Vec3 &a, const Vec3 &b) {
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

bool samePosition(const Vec3 &a, const Vec3 &b) {
    return a.distanceSquared(b) <= 1e-10F;
}

bool sameRotation(const Quaternion &a, const Quaternion &b) {
    const float sign = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0.0F ? -1.0F : 1.0F;
    return std::abs(a.x - sign * b.x) <= 1e-6F &&
           std::abs(a.y - sign * b.y) <= 1e-6F &&
           std::abs(a.z - sign * b.z) <= 1e-6F &&
           std::abs(a.w - sign * b.w) <= 1e-6F;
}

bool writeNodeWorldPosition(Node &node, const Vec3 &position) {
    Vec3 localPosition;
    if (!toNodePosition(node, position, localPosition)) return false;
    if (!samePosition(localPosition, node.getPosition3D())) node.setPosition3D(localPosition);
    return true;
}

bool writeNodeWorldPose(Node &node, const Vec3 &position, const Quaternion &rotation) {
    if (!writeNodeWorldPosition(node, position)) return false;
    auto localRotation = rotation;
    if (const auto *parent = node.getParent()) {
        localRotation = nodeWorldRotation(*parent).getInversed() * rotation;
    }
    localRotation.normalize();
    if (!sameRotation(localRotation, node.getRotationQuat())) node.setRotationQuat(localRotation);
    return true;
}

} // namespace cc::physics::host
