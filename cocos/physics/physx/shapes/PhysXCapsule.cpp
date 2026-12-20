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

#include "physics/physx/shapes/PhysXCapsule.h"
#include "physics/host/NodeTransform.h"
#include "physics/physx/PhysXUtils.h"
#include "physics/physx/PhysXWorld.h"
#include "physics/physx/shapes/PhysXShape.h"

namespace cc {
namespace physics {

PhysXCapsule::PhysXCapsule() : _mRadius(0.5F),
                               _mCylinderHeight(1.0F),
                               _mDirection(EAxisDirection::Y_AXIS){};

void PhysXCapsule::setRadius(float r) {
    _mRadius = r;
    if (_mShape) getShape().setGeometry(makeGeometry());
}

void PhysXCapsule::setCylinderHeight(float v) {
    _mCylinderHeight = v;
    if (_mShape) getShape().setGeometry(makeGeometry());
}

void PhysXCapsule::setDirection(EAxisDirection v) {
    _mDirection = v;
    if (_mShape) getShape().setGeometry(makeGeometry());
    updateCenter();
}

void PhysXCapsule::onComponentSet() {
    _mShape = PxGetPhysics().createShape(makeGeometry(), getDefaultMaterial(), true);
    updateCenter();
}

void PhysXCapsule::updateScale() {
    if (_mShape) getShape().setGeometry(makeGeometry());
    updateCenter();
}

physx::PxCapsuleGeometry PhysXCapsule::makeGeometry() {
    const auto scale = host::nodeWorldScale(*getSharedBody().getNode());
    float rs;
    float hs;
    switch (_mDirection) {
        case EAxisDirection::X_AXIS:
            hs = physx::PxAbs(scale.x);
            rs = pxAbsMax(scale.y, scale.z);
            _mRotation = physx::PxQuat{physx::PxIdentity};
            break;
        case EAxisDirection::Z_AXIS:
            hs = physx::PxAbs(scale.z);
            rs = pxAbsMax(scale.x, scale.y);
            _mRotation = physx::PxQuat(physx::PxPiDivTwo, physx::PxVec3{0.F, 1.F, 0.F});
            break;
        case EAxisDirection::Y_AXIS:
        default:
            hs = physx::PxAbs(scale.y);
            rs = pxAbsMax(scale.x, scale.z);
            _mRotation = physx::PxQuat(physx::PxPiDivTwo, physx::PxVec3{0.F, 0.F, 1.F});
            break;
    }
    return physx::PxCapsuleGeometry{
        physx::PxMax(physx::PxAbs(_mRadius * rs), PX_NORMALIZATION_EPSILON),
        physx::PxMax(physx::PxAbs(_mCylinderHeight / 2 * hs), PX_NORMALIZATION_EPSILON)};
}

} // namespace physics
} // namespace cc
