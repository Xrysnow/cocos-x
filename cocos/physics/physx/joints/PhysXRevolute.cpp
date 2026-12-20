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

#include "physics/physx/joints/PhysXRevolute.h"
#include "physics/host/NodeTransform.h"
#include "math/Quaternion.h"
#include "math/Vec3.h"
#include "physics/physx/PhysXSharedBody.h"
#include "physics/physx/PhysXUtils.h"
#include "physics/physx/PhysXWorld.h"

namespace cc {
namespace physics {

void PhysXRevolute::onComponentSet() {
    _mJoint = PxRevoluteJointCreate(PxGetPhysics(), &getTempRigidActor(), physx::PxTransform{physx::PxIdentity}, nullptr, physx::PxTransform{physx::PxIdentity});
    _mlimit.stiffness = 0;
    _mlimit.damping = 0;
    _mlimit.restitution = 0.4;

    auto *joint = static_cast<physx::PxRevoluteJoint *>(_mJoint);
    joint->setConstraintFlag(physx::PxConstraintFlag::eDRIVE_LIMITS_ARE_FORCES, true);

    setEnableDebugVisualization(true);
}

void PhysXRevolute::setPivotA(float x, float y, float z) {
    _mPivotA = physx::PxVec3{x, y, z};
    updatePose();
}

void PhysXRevolute::setPivotB(float x, float y, float z) {
    _mPivotB = physx::PxVec3{x, y, z};
    updatePose();
}

void PhysXRevolute::setAxis(float x, float y, float z) {
    const physx::PxVec3 axis{x, y, z};
    if (!axis.isFinite() || axis.isZero()) return;
    _mAxis = axis;
    updatePose();
}

void PhysXRevolute::setLimitEnabled(bool v) {
    _limitEnabled = v;
    auto *joint = static_cast<physx::PxRevoluteJoint *>(_mJoint);
    joint->setRevoluteJointFlag(physx::PxRevoluteJointFlag::eLIMIT_ENABLED, _limitEnabled);
    if (v) {
        joint->setLimit(_mlimit);
    }
}

void PhysXRevolute::setLowerLimit(float v) {
    _lowerLimit = v;
    _mlimit.lower = CC_DEGREES_TO_RADIANS(_lowerLimit);
    if (_limitEnabled) {
        auto *joint = static_cast<physx::PxRevoluteJoint *>(_mJoint);
        joint->setLimit(_mlimit);
    }
}

void PhysXRevolute::setUpperLimit(float v) {
    _upperLimit = v;
    _mlimit.upper = CC_DEGREES_TO_RADIANS(_upperLimit);
    if (_limitEnabled) {
        auto *joint = static_cast<physx::PxRevoluteJoint *>(_mJoint);
        joint->setLimit(_mlimit);
    }
}

void PhysXRevolute::setMotorEnabled(bool v) {
    _motorEnabled = v;
    auto *joint = static_cast<physx::PxRevoluteJoint *>(_mJoint);
    joint->setRevoluteJointFlag(physx::PxRevoluteJointFlag::eDRIVE_ENABLED, _motorEnabled);
    if (v) {
        joint->setDriveVelocity(_motorVelocity / 60.0);
        joint->setDriveForceLimit(_motorForceLimit);
    }
}

void PhysXRevolute::setMotorVelocity(float v) {
    _motorVelocity = v;
    if (_motorEnabled) {
        auto *joint = static_cast<physx::PxRevoluteJoint *>(_mJoint);
        joint->setDriveVelocity(_motorVelocity / 60.0);
    }
}

void PhysXRevolute::setMotorForceLimit(float v) {
    _motorForceLimit = v;
    if (_motorEnabled) {
        auto *joint = static_cast<physx::PxRevoluteJoint *>(_mJoint);
        joint->setDriveForceLimit(_motorForceLimit);
    }
}

void PhysXRevolute::updateScale0() {
    updatePose();
}

void PhysXRevolute::updateScale1() {
    updatePose();
}

void PhysXRevolute::updatePose() {
    physx::PxTransform pose0{physx::PxIdentity};
    physx::PxTransform pose1{physx::PxIdentity};
    const auto transform0 = host::readNodeTransform(*_mSharedBody->getNode());
    const auto &r0 = transform0.rotation;
    const physx::PxQuat worldRotation0{r0.x, r0.y, r0.z, r0.w};
    pose0.p = _mPivotA * transform0.scale;
    pose0.q = makeJointRotation(_mAxis, physx::PxVec3{0, 1, 0});
    if (_mConnectedBody) {
        const auto transform1 = host::readNodeTransform(*_mConnectedBody->getNode());
        const auto &r1 = transform1.rotation;
        const physx::PxQuat worldRotation1{r1.x, r1.y, r1.z, r1.w};
        pose1.p = _mPivotB * transform1.scale;
        pose1.q = worldRotation1.getConjugate() * worldRotation0 * pose0.q;
    } else {
        pose1.p = worldRotation0.rotate(pose0.p) + transform0.position;
        pose1.q = worldRotation0 * pose0.q;
    }
    _mJoint->setLocalPose(physx::PxJointActorIndex::eACTOR0, pose0);
    _mJoint->setLocalPose(physx::PxJointActorIndex::eACTOR1, pose1);
}

} // namespace physics
} // namespace cc
