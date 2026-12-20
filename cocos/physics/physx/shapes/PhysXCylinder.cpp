/****************************************************************************
 Copyright (c) 2020-2023 Xiamen Yaji Software Co., Ltd.

 http://www.cocos.com

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do so,
 subject to the following conditions:

 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
****************************************************************************/

#include "physics/physx/shapes/PhysXCylinder.h"
#include "physics/host/NodeTransform.h"
#include <algorithm>
#include "math/Quaternion.h"
#include "physics/physx/PhysXUtils.h"
#include "physics/physx/PhysXWorld.h"
#include "physics/physx/shapes/PhysXShape.h"

namespace cc {
namespace physics {

PhysXCylinder::PhysXCylinder() : _mMesh(nullptr){};

void PhysXCylinder::setConvex(uint32_t objectID) {
    auto *mesh = PhysXWorld::getInstance().cookedResource<physx::PxConvexMesh>(objectID);
    if (!mesh || _mMesh == mesh) return;
    _mMesh = mesh;
    if (!_mSharedBody) return;
    if (_mShape) {
        updateScale();
    } else {
        onComponentSet();
        insertToShapeMap();
        if (_mEnabled && _mShape) getSharedBody().addShape(*this);
        updateCenter();
    }
}

void PhysXCylinder::onComponentSet() {
    if (_mMesh) {
        physx::PxConvexMeshGeometry geom;
        geom.convexMesh = _mMesh;
        // geom.meshFlags = PxConvexMeshGeometryFlags::eTIGHT_BOUNDS;
        _mShape = PxGetPhysics().createShape(geom, getDefaultMaterial(), true);
        updateGeometry();
    }
}

void PhysXCylinder::setCylinder(float r, float h, EAxisDirection d) {
    _mData.radius = r;
    _mData.height = h;
    _mData.direction = d;
    updateScale();
}

void PhysXCylinder::updateGeometry() {
    if (!_mShape) return;
    const auto &current = getShape().getGeometry();
    if (current.getType() != physx::PxGeometryType::eCONVEXMESH) return;

    const auto scale = host::nodeWorldScale(*getSharedBody().getNode());
    float axial;
    float radial;
    switch (_mData.direction) {
        case EAxisDirection::X_AXIS:
            axial = physx::PxAbs(scale.x);
            radial = physx::PxAbs(pxAbsMax(scale.y, scale.z));
            _mRotation = physx::PxQuat(-physx::PxPiDivTwo, physx::PxVec3{0.F, 0.F, 1.F});
            break;
        case EAxisDirection::Z_AXIS:
            axial = physx::PxAbs(scale.z);
            radial = physx::PxAbs(pxAbsMax(scale.x, scale.y));
            _mRotation = physx::PxQuat(physx::PxPiDivTwo, physx::PxVec3{1.F, 0.F, 0.F});
            break;
        case EAxisDirection::Y_AXIS:
        default:
            axial = physx::PxAbs(scale.y);
            radial = physx::PxAbs(pxAbsMax(scale.x, scale.z));
            _mRotation = physx::PxQuat{physx::PxIdentity};
            break;
    }
    const float radius = std::max(0.0001F, _mData.radius * 2 * radial);
    const float halfHeight = std::max(0.0001F, _mData.height / 2 * axial);
    auto geometry = static_cast<const physx::PxConvexMeshGeometry &>(current);
    geometry.convexMesh = _mMesh;
    geometry.scale = physx::PxMeshScale{physx::PxVec3{radius, halfHeight, radius}};
    if (geometry.isValid()) getShape().setGeometry(geometry);
}

void PhysXCylinder::updateScale() {
    updateGeometry();
    updateCenter();
}

} // namespace physics
} // namespace cc
